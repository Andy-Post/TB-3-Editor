#include "ConnectionPolicy.h"
#include "DeviceChip.h"
#include "ExtendedLayerPanel.h"
#include "MidiMonitorFeed.h"
#include "MidiPortSelection.h"
#include "ParameterEdit.h"
#include "ReadAllFeedback.h"
#include "PresetWorkflow.h"
#include "ReceiveFlow.h"
#include "SaveFlow.h"
#include "SendFeedback.h"

#include "studio/diagnostics/Diagnostics.h"
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/protocol/RolandCodec.h"

#include <juce_events/juce_events.h>

#include <algorithm>
#include <filesystem>
#include <set>
#include <iterator>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename Component>
Component* child(juce::Component& parent, const char* id) {
    return dynamic_cast<Component*>(parent.findChildWithID(id));
}

void sendFeedbackNamesVerifiedBlocksAndUnreadableValuesSeparately() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto& registry = engine.registry();
    tb3::library::Patch snapshot;
    snapshot.deviceData.performanceSnapshot["cutoff"] = 10;
    snapshot.deviceData.performanceSnapshot["resonance"] = 20;
    snapshot.deviceData.officialValues["distortion-drive"] = 5;
    const auto unreadable = tb3::ui::unreadableSendValues(registry, snapshot);
    require(unreadable == std::vector<std::string>({"cutoff", "resonance"}),
            "AC06: controller values not classified as not readable back (or a block value was)");
    state.markWriteSent("cutoff", 10, studio::core::ValueSource::Preset, studio::core::ValueProvenance::EditorCc);
    tb3::engine::SendProgress progress;
    progress.totalMessages = 3;
    progress.sentMessages = 3;
    progress.complete = true;
    progress.sentBlocks = {tb3::protocol::BlockId::Distortion, tb3::protocol::BlockId::Efx1};
    progress.verifiedBlocks = {tb3::protocol::BlockId::Distortion};
    auto feedback = tb3::ui::sendFeedback(progress, registry, state, unreadable);
    require(feedback.status.find("1/2 blocks verified") != std::string::npos
                && feedback.status.find("(1 verifying)") != std::string::npos
                && feedback.status.find("1 values not readable back") != std::string::npos && !feedback.finished,
            "AC06: running send status does not separate verified blocks and unreadable values");
    require(feedback.detail.find("Verified blocks (read back identical to the bytes sent): Distortion") != std::string::npos
                && feedback.detail.find("Verify pending: EFX 1") != std::string::npos
                && feedback.detail.find("stay WRITTEN (1): " + registry.byId("cutoff").technicalName) != std::string::npos,
            "AC06: detail does not name verified blocks and unreadable values");
    // resonance was not sent (still UNKNOWN): never named as sent-but-unreadable.
    require(feedback.detail.find(registry.byId("resonance").technicalName) == std::string::npos,
            "AC06: unsent value listed as written");
    progress.verifyFailedBlocks = {tb3::protocol::BlockId::Efx1};
    feedback = tb3::ui::sendFeedback(progress, registry, state, unreadable);
    require(feedback.finished && feedback.status.find("1 unconfirmed (verify failed)") != std::string::npos
                && feedback.detail.find("Verify failed (unconfirmed): EFX 1") != std::string::npos,
            "AC06: failed verify not reported as unconfirmed");
    // H4 review: a disconnect while a sent block still waits for its read-back makes it
    // unconfirmed (red), never "verifying" for ever and never verified.
    {
        auto cut = progress;
        cut.verifyFailedBlocks.clear(); // Distortion verified, EFX 1 still waiting
        auto open = tb3::ui::sendFeedback(cut, registry, state, unreadable, false);
        require(open.status.find("(1 verifying)") != std::string::npos && !open.unconfirmed,
                "H4: precondition, EFX 1 waits for its read-back");
        auto aborted = tb3::ui::sendFeedback(cut, registry, state, unreadable, true);
        require(aborted.status.find("1 unconfirmed (verify aborted: disconnected)") != std::string::npos
                    && aborted.status.find("verifying") == std::string::npos
                    && aborted.status.find("1/2 blocks verified") != std::string::npos
                    && aborted.unconfirmed && aborted.finished
                    && aborted.detail.find("Verify aborted by disconnect (unconfirmed): EFX 1") != std::string::npos,
                "H4: verify cut off by a disconnect is not reported as unconfirmed");
        cut.verifiedBlocks = cut.sentBlocks;
        const auto all = tb3::ui::sendFeedback(cut, registry, state, unreadable, true);
        require(!all.unconfirmed && all.status.find("aborted") == std::string::npos
                    && all.status.find("2/2 blocks verified identical") != std::string::npos
                    && all.status.find("not readable back (not compared)") != std::string::npos,
                "H4: blocks verified before the disconnect are reported as unconfirmed");
        // S1 content verification: a read-back that differs from the bytes sent is named as such.
        auto differs = cut;
        differs.verifiedBlocks = {tb3::protocol::BlockId::Distortion};
        differs.verifyFailedBlocks = {tb3::protocol::BlockId::Efx1};
        differs.verifyMismatchBlocks = {tb3::protocol::BlockId::Efx1};
        const auto mismatch = tb3::ui::sendFeedback(differs, registry, state, unreadable);
        require(mismatch.unconfirmed && mismatch.status.find("1/2 blocks verified identical") != std::string::npos
                    && mismatch.status.find("1 DIFFERENT on device") != std::string::npos
                    && mismatch.status.find("unconfirmed (verify failed)") == std::string::npos
                    && mismatch.detail.find("Read back DIFFERENT from the bytes sent: EFX 1") != std::string::npos,
                "S1: content difference not reported as DIFFERENT");
    }
    require(feedback.unconfirmed, "AC06: failed verify not marked unconfirmed");
    progress.incomplete = true;
    progress.sentMessages = 1;
    feedback = tb3::ui::sendFeedback(progress, registry, state, unreadable);
    require(feedback.status.rfind("Transfer incomplete", 0) == 0 && !feedback.finished && feedback.unconfirmed,
            "AC06: incomplete transfer not reported as such");
    std::cout << "PASS AC06 send feedback names verified blocks and values not readable back separately\n";
}

void readAllFeedbackReportsBlocksAndNonRq1Unknowns() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto& registry = engine.registry();

    int expectedNotRq1 = 0;
    for (const auto& parameter : registry.all())
        if (registry.presentation(parameter, false) != studio::core::CapabilityPresentation::Hidden
            && !tb3::ui::readableViaRq1(registry, parameter))
            ++expectedNotRq1;
    require(expectedNotRq1 > 0, "registry has no non-RQ1 parameters to report");
    require(tb3::ui::officialBlockCount(registry) == 4, "Read all readable no longer covers four official blocks");
    require(tb3::ui::readAllRunningText(4) == "Lese 4 Ger\xC3\xA4tebl\xC3\xB6" "cke\xE2\x80\xA6",
            "Read all readable running status is missing");

    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    const auto startedAt = studio::core::Clock::now();
    engine.startInitialRead();
    const auto before = tb3::ui::summarizeReadAll(registry, state, false, startedAt);
    require(before.blocksRead == 0 && before.blocksTotal == 4, "blocks counted as read before any DT1 answer");

    int guard = 0;
    while (auto pending = engine.pendingRequest()) {
        require(++guard < 30, "read queue did not drain");
        std::vector<std::uint8_t> data(pending->size, 0);
        transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
    }
    engine.tick();
    require(engine.connectionState() != studio::core::ConnectionState::Reading, "read did not finish");

    const auto summary = tb3::ui::summarizeReadAll(registry, state, false, startedAt);
    require(summary.blocksRead == 4 && summary.blocksTotal == 4, "completed read not reported as 4/4 blocks");
    require(summary.unknownRq1Readable == 0, "readable parameters reported unknown after a complete read");
    require(summary.unknownNotRq1Readable == expectedNotRq1,
            "non-RQ1 parameters were not reported as not readable (or were marked known)");
    const auto text = tb3::ui::readAllResultText(summary);
    require(text.rfind("4/4 Bl\xC3\xB6" "cke gelesen", 0) == 0
                && text.find(std::to_string(expectedNotRq1) + " nur per CC / nicht per RQ1 lesbar") != std::string::npos
                && text.find("unvollst") == std::string::npos,
            "Read all readable result status is not understandable");

    tb3::ui::ReadAllSummary partial {4, 3, 13, 2};
    const auto partialText = tb3::ui::readAllResultText(partial);
    require(partialText.find("3/4") != std::string::npos && partialText.find("unvollst") != std::string::npos
                && partialText.find("2 lesbare Werte ohne Antwort") != std::string::npos,
            "incomplete read is not distinguishable from a complete read");
    std::cout << "PASS Read all readable feedback\n";
}


void receiveRunsReadAllOnceWithoutFile() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto& registry = engine.registry();
    const auto libraryRoot = std::filesystem::temp_directory_path()
        / ("tb3_ui_receive_" + std::to_string(studio::core::Clock::now().time_since_epoch().count()));
    std::filesystem::remove_all(libraryRoot);
    tb3::library::PatchLibrary library {libraryRoot};
    tb3::ui::ReceiveFlow flow;

    // Answers every pending official-block RQ1 with a zeroed DT1 and records the expected RQ1 frames.
    std::vector<std::vector<std::uint8_t>> expectedRq1;
    const auto answer = [&](int maxAnswers) {
        int answered = 0;
        while (answered < maxAnswers) {
            const auto pending = engine.pendingRequest();
            if (!pending) break;
            expectedRq1.push_back(tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, pending->address, pending->size));
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
            ++answered;
        }
        engine.tick();
    };
    const auto patchCount = [&] { return library.search("").size(); };

    require(!flow.start(engine, false) && !flow.active(), "Receive started without a connection");
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    require(engine.connectionState() == studio::core::ConnectionState::Reading, "connect did not start the initial read");
    require(!flow.start(engine, true) && !flow.active(), "Receive started while the connect read was running");
    answer(100);
    require(engine.connectionState() == studio::core::ConnectionState::Connected, "connect read did not finish");
    // Without a confirmed TB-3 identity the EFFECT target is not read (checked at the end of this test).
    transport.inject(std::vector<std::uint8_t>{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.tick();
    require(engine.writesAllowed(), "identity was not confirmed");

    // Successful receive: exactly one Read-all run; the result is the working state, never a file.
    const auto sentBefore = transport.sent().size();
    expectedRq1.clear();
    require(flow.start(engine, true) && flow.active(), "Receive did not start the read-all path");
    require(engine.connectionState() == studio::core::ConnectionState::Reading, "Receive did not use startInitialRead");
    require(!flow.start(engine, true), "Receive restarted while its own read was running");
    require(!flow.poll(engine, state, library, true, "Untitled") && patchCount() == 0,
            "Receive wrote a patch before the read finished");
    answer(100);
    const auto allSent = transport.sent();
    const auto sent = std::vector(allSent.begin() + static_cast<std::ptrdiff_t>(sentBefore), allSent.end());
    require(static_cast<int>(sent.size()) == tb3::ui::officialBlockCount(registry) && sent == expectedRq1,
            "Receive did not send exactly the official Read-all RQ1s (or sent a write)");

    // The complete block read is followed by exactly one read-only EFFECT target RQ1.
    require(!flow.poll(engine, state, library, true, "Untitled") && flow.active() && patchCount() == 0,
            "Receive did not wait for the EFFECT target read");
    require(transport.sent().size() == sentBefore + sent.size() + 1
                && transport.sent().back() == tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, {{0x10, 0x00, 0x14, 0x06}}, 2),
            "Receive did not send exactly one EFFECT target RQ1 after the block reads");
    answer(1);
    // UX-001: then Cutoff/Resonance/Env depth (VCF view) and Accent (assign view), read-only.
    require(!flow.poll(engine, state, library, true, "Untitled") && flow.active(),
            "Receive did not wait for the controller reads");
    require(transport.sent().back() == tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, {{0x10, 0x00, 0x0a, 0x00}}, 0x0b),
            "Receive did not read the VCF view");
    answer(1);
    require(transport.sent().back() == tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, {{0x10, 0x00, 0x14, 0x00}}, 0x12),
            "Receive did not read the assign view");
    answer(1);
    const auto outcome = flow.poll(engine, state, library, true, "Untitled");
    require(outcome && outcome->patch && outcome->patch->deviceData.effectAssignment == std::optional<std::uint8_t>(0)
                && engine.workingEffectAssignment() == std::optional<std::uint8_t>(0),
            "Receive did not take the read EFFECT target into the working state");
    require(outcome && outcome->result == tb3::ui::ReceiveResult::Received && !flow.active(), "complete receive not reported");
    require(outcome->summary.blocksRead == 4 && outcome->summary.unknownRq1Readable == 0,
            "Receive summary does not reflect the complete read");
    require(patchCount() == 0 && outcome->patch->completeness == tb3::library::Completeness::Partial
                && outcome->patch->metadata.name == "Untitled",
            "Receive wrote a library file (only Save / Save As may)");
    require(!flow.poll(engine, state, library, true, "Untitled") && patchCount() == 0,
            "Receive reported or stored twice");
    require(tb3::ui::receiveStatusText(*outcome).find("noch nicht gespeichert") != std::string::npos
                && tb3::ui::receiveDetailText(*outcome).find("Save oder Save As") != std::string::npos,
            "Receive feedback does not say that nothing was saved yet");
    require(transport.sent().size() == sentBefore + sent.size() + 3, "Receive sent MIDI after completion");

    // Incomplete read: the last block times out, nothing is stored, no success message.
    require(flow.start(engine, true), "second Receive did not start");
    answer(3);
    for (int guard = 0; auto pending = engine.pendingRequest(); ++guard) {
        require(guard < 10, "timed-out read did not give up");
        engine.tick(pending->deadline + std::chrono::milliseconds(1));
    }
    engine.tick();
    const auto incomplete = flow.poll(engine, state, library, true, "Untitled");
    require(incomplete && incomplete->result == tb3::ui::ReceiveResult::Incomplete && patchCount() == 0,
            "incomplete receive stored a patch");
    require(tb3::ui::receiveStatusText(*incomplete).find("nichts gespeichert") != std::string::npos
                && tb3::ui::receiveDetailText(*incomplete).find("unvollst") != std::string::npos,
            "incomplete receive reported success");

    // Connection loss while reading: aborted, nothing stored.
    require(flow.start(engine, true), "third Receive did not start");
    engine.disconnect();
    const auto aborted = flow.poll(engine, state, library, false, "Untitled");
    require(aborted && aborted->result == tb3::ui::ReceiveResult::Aborted && patchCount() == 0 && !flow.active(),
            "aborted receive stored a patch");
    require(tb3::ui::receiveStatusText(*aborted).find("abgebrochen") != std::string::npos,
            "aborted receive feedback is missing");

    // Read all readable stays usable on its own after Receive.
    require(engine.connect("fake-in", "fake-out"), "reconnect failed");
    answer(100);
    const auto readAllStartedAt = studio::core::Clock::now();
    engine.startInitialRead();
    answer(100);
    require(tb3::ui::summarizeReadAll(registry, state, false, readAllStartedAt).blocksRead == 4 && patchCount() == 0,
            "Read all readable regressed or stored a patch");

    std::filesystem::remove_all(libraryRoot);
    std::cout << "PASS Receive runs Read all once and takes the sound into the editor without a file\n";
}


// UX-002 root cause (docs/state-model.md): Load only set the working state, Receive then read the
// device into it and stored a new file under the loaded preset's name. Now Receive writes no file;
// the received sound gets its own unique proposed name, no saved reference and the device's EFFECT
// target, so Save creates a new preset and the loaded preset's file is never touched.
void ux002ReceiveAfterLocalLoadKeepsPresetsApart() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto libraryRoot = std::filesystem::temp_directory_path()
        / ("tb3_ui_ux002_" + std::to_string(studio::core::Clock::now().time_since_epoch().count()));
    std::filesystem::remove_all(libraryRoot);
    tb3::library::PatchLibrary library {libraryRoot};
    const auto answerAll = [&](std::uint8_t fill) {
        for (int guard = 0; auto pending = engine.pendingRequest(); ++guard) {
            require(guard < 40, "read queue did not drain");
            std::vector<std::uint8_t> data(pending->size, fill);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
        engine.tick();
    };
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    answerAll(0);

    // A saved preset with a value the device does not have (the TB-3 plays drive 0).
    auto preset = engine.captureCurrentPatch({}, "Acid Bass");
    preset.deviceData.officialValues["distortion-drive"] = 101;
    preset.deviceData.rawBlocks.clear();
    preset.deviceData.effectAssignment = 0x36; // the TB-3's target is not read in this test (no identity)
    const auto saved = library.create(preset);
    require(saved.patch.metadata.createdAt.size() == 20 && saved.patch.metadata.createdAt.back() == 'Z',
            "UX-002: a new library file carries no creation time");
    std::string fileBefore;
    {
        std::ifstream in(saved.sourcePath, std::ios::binary);
        fileBefore.assign(std::istreambuf_iterator<char>(in), {});
    }
    engine.loadPreset(saved.patch); // local only: zero MIDI writes
    require(state.get("distortion-drive").workingValue == std::optional(101), "local load did not set the target");

    // Receive: the device value replaces the working value (StateStore::observe) ...
    tb3::ui::ReceiveFlow flow;
    require(flow.start(engine, true), "Receive did not start");
    answerAll(0);
    const auto outcome = flow.poll(engine, state, library, true, "TB-3 Receive 2026-12-12 15:03");
    require(outcome && outcome->result == tb3::ui::ReceiveResult::Received, "Receive after local load failed");
    require(state.get("distortion-drive").workingValue == std::optional(0),
            "UX-002 data path: the read did not put the device value into the working state");
    // ... but nothing is written, and the proposal is a name of its own, never a second "Acid Bass".
    require(library.search("").size() == 1 && outcome->patch->metadata.name == "TB-3 Receive 2026-12-12 15:03"
                && tb3::ui::receivedOrigin(outcome->patch->metadata),
            "UX-002: Receive wrote a file or proposed the loaded preset's name");
    require(state.get("distortion-drive").dirty, "UX-002: the received sound looks saved");
    require(!engine.workingEffectAssignment(), "UX-002: the loaded preset's EFFECT target survived Receive");
    {
        std::ifstream in(saved.sourcePath, std::ios::binary);
        require(std::string(std::istreambuf_iterator<char>(in), {}) == fileBefore, "UX-002: Receive changed the loaded preset file");
    }
    // Save (Save As path, no reference) creates the received preset; then it is the reference.
    const auto stored = tb3::ui::createPatchAndAdoptReference(engine, library,
                                                              engine.captureCurrentPatch({}, outcome->patch->metadata.name));
    require(stored.saved && stored.entry->patch.metadata.id != saved.patch.metadata.id
                && !stored.entry->patch.deviceData.effectAssignment && !state.get("distortion-drive").dirty,
            "UX-002: saving the received sound did not create an independent preset");
    {
        std::ifstream in(saved.sourcePath, std::ios::binary);
        require(std::string(std::istreambuf_iterator<char>(in), {}) == fileBefore, "UX-002: Save changed the loaded preset file");
    }
    // A second Receive in the same minute proposes "(2)".
    require(flow.start(engine, true), "second Receive did not start");
    answerAll(0);
    const auto second = flow.poll(engine, state, library, true, "TB-3 Receive 2026-12-12 15:03");
    require(second && second->patch && second->patch->metadata.name == "TB-3 Receive 2026-12-12 15:03 (2)",
            "UX-002: equally timed Receives are not told apart");

    // Deliberate duplicates stay distinguishable in the list; unique names stay bare.
    const auto copy = library.duplicate(saved, "Acid Bass");
    const auto entries = library.searchReport("").entries;
    const auto names = tb3::ui::libraryDisplayNames(entries);
    std::set<std::string> distinct(names.begin(), names.end());
    require(distinct.size() == entries.size(), "UX-002: two library entries look identical");
    int acid = 0;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].patch.metadata.name != "Acid Bass") {
            require(names[i] == entries[i].patch.metadata.name, "UX-002: a unique name was decorated");
            continue;
        }
        ++acid;
        const auto& id = entries[i].patch.metadata.id;
        require(names[i].rfind("Acid Bass \xC2\xB7 Editor ", 0) == 0 && names[i].ends_with(id.substr(id.size() - 6)),
                ("UX-002: duplicate entry without origin and id: " + names[i]).c_str());
    }
    require(acid == 2 && copy.patch.metadata.id != saved.patch.metadata.id, "duplicate fixture missing");
    require(tb3::ui::patchNameTaken("Acid Bass", entries) && !tb3::ui::patchNameTaken("Acid Bass", {saved}, saved.sourcePath),
            "patchNameTaken ignores the excluded file");
    require(tb3::ui::receiveBaseName(0).rfind("TB-3 Receive 19", 0) == 0, "receive base name format");
    std::filesystem::remove_all(libraryRoot);
    std::cout << "PASS UX-002 Receive after a local Load proposes its own preset, Save keeps the loaded one, duplicates stay apart\n";
}

// UX-001: Load transfers only where the build released it, the TB-3 is confirmed and nothing else runs.
void ux001LoadTransferModes() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    using tb3::ui::LoadTransfer;
    require(tb3::ui::loadTransfer(engine, false) == LoadTransfer::Locked, "Load not locked in the product state");
    engine.setPatchSendReleased(true);
    require(tb3::ui::loadTransfer(engine, false) == LoadTransfer::Offline, "Load would transfer without a device");
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    require(tb3::ui::loadTransfer(engine, true) == LoadTransfer::Offline, "Load would transfer to an unconfirmed device");
    transport.inject(std::vector<std::uint8_t>{0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0xf7});
    engine.tick();
    require(tb3::ui::loadTransfer(engine, true) == LoadTransfer::Busy, "Load would transfer during the connect read");
    for (int guard = 0; auto pending = engine.pendingRequest(); ++guard) {
        require(guard < 40, "read queue did not drain");
        transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address,
                                                  std::vector<std::uint8_t>(pending->size, 0)));
    }
    engine.tick();
    require(tb3::ui::loadTransfer(engine, true) == LoadTransfer::Transfer, "Load does not transfer to a ready TB-3");
    engine.setPatchSendReleased(false);
    require(tb3::ui::loadTransfer(engine, true) == LoadTransfer::Locked, "lock does not win over a ready TB-3");

    tb3::library::Patch older;
    older.metadata.name = "Old";
    require(tb3::ui::loadEffectTargetText(older, engine, true).find("unver\xC3\xA4ndert") != std::string::npos
                && tb3::ui::loadConfirmText(older).find("ohne EFFECT-Ziel") != std::string::npos,
            "older preset without EFFECT target is not reported as leaving the assignment alone");
    auto withTarget = older;
    withTarget.deviceData.effectAssignment = 0x36;
    require(tb3::ui::loadEffectTargetText(withTarget, engine, false) == "EFFECT-Ziel folgt"
                && tb3::ui::loadEffectTargetText(withTarget, engine, true).find("NICHT") != std::string::npos,
            "unconfirmed EFFECT target looks confirmed");
    // Hardware acceptance 12.12.2026: the device already reported 0x36 earlier; a transfer that ends
    // incomplete restores nothing, so that old observation must not read as "bestätigt".
    require(engine.requestEffectAssignment(), "EFFECT assignment read not sent");
    transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, {{0x10, 0x00, 0x14, 0x06}},
                                              std::vector<std::uint8_t>{3, 6}));
    engine.tick();
    require(engine.effectAssignment().status == tb3::engine::EffectAssignmentStatus::Observed, "EFFECT assignment not observed");
    require(tb3::ui::loadEffectTargetText(withTarget, engine, true) == "EFFECT-Ziel best\xC3\xA4tigt",
            "matching observation without a transfer is no longer confirmed");
    require(engine.sendToDevice(withTarget).incomplete, "locked transfer did not end incomplete");
    require(tb3::ui::loadEffectTargetText(withTarget, engine, true).find("NICHT \xC3\xBC" "bertragen") != std::string::npos,
            "incomplete transfer reported the EFFECT target as confirmed");
    require(tb3::ui::loadLocalStatusText(LoadTransfer::Locked, "Old").find("TB-3 unver\xC3\xA4ndert") != std::string::npos
                && tb3::ui::loadLocalStatusText(LoadTransfer::Locked, "Old").find("Hardware-Abnahme") != std::string::npos,
            "locked Load does not say that the TB-3 is unchanged");
    std::cout << "PASS UX-001 Load transfer modes and EFFECT target wording\n";
}

void receiveAndSaveNeverReportSavedOnFileErrors() {
    // R2 F07 / R11: a library write failure after a complete read is not "Saved".
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto libraryRoot = std::filesystem::temp_directory_path()
        / ("tb3_ui_c3_" + std::to_string(studio::core::Clock::now().time_since_epoch().count()));
    std::filesystem::remove_all(libraryRoot);
    tb3::library::PatchLibrary library {libraryRoot};
    const auto answerAll = [&] {
        for (int guard = 0; auto pending = engine.pendingRequest(); ++guard) {
            require(guard < 30, "read queue did not drain");
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
        engine.tick();
    };
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    answerAll();

    tb3::ui::ReceiveFlow flow;
    library.setFaultInjectorForTesting([](tb3::library::SaveStage stage) { return stage != tb3::library::SaveStage::Write; });
    require(flow.start(engine, true), "Receive did not start");
    answerAll();
    const auto outcome = flow.poll(engine, state, library, true, "Untitled");
    // Receive itself never writes, so a failing library cannot make it report a saved file.
    require(outcome && outcome->result == tb3::ui::ReceiveResult::Received && library.search("").empty(),
            "R11: Receive touched the library");
    require(tb3::ui::receiveStatusText(*outcome).find("noch nicht gespeichert") != std::string::npos,
            "Receive claims a saved file");

    // Explicit Save: no "Saved" and no reference change on error; both only after commit.
    state.setIntended("cutoff", 99, studio::core::ValueSource::Application, true);
    const auto referenceBefore = state.get("cutoff").presetReferenceValue;
    const auto patch = engine.captureCurrentPatch("mine", "Mine");
    const auto failed = tb3::ui::savePatchAndAdoptReference(engine, library, patch);
    require(!failed.saved && !failed.error.empty(), "failed Save reported success");
    require(tb3::ui::saveStatusText(failed, "Mine").find("Save failed") != std::string::npos, "failed Save status missing");
    require(state.get("cutoff").presetReferenceValue == referenceBefore && state.get("cutoff").dirty,
            "failed Save moved the reference");
    library.setFaultInjectorForTesting({});
    const auto saved = tb3::ui::savePatchAndAdoptReference(engine, library, patch);
    require(saved.saved && tb3::ui::saveStatusText(saved, "Mine").rfind("Saved", 0) == 0, "committed Save not reported");
    require(!state.get("cutoff").dirty && state.get("cutoff").presetReferenceValue == std::optional(99),
            "committed Save did not become the reference");
    require(library.load("mine").metadata.name == "Mine", "committed Save not loadable");

    std::filesystem::remove_all(libraryRoot);
    std::cout << "PASS Receive and Save never report Saved on file errors\n";
}

void midiMonitorFollowsNewestEventsWithoutBacklog() {
    // Regression: under a CC74 burst the monitor showed the oldest line of its 200-event tail
    // (setText keeps the caret at 0), so stale cutoff values scrolled past for 1-2 s after the knob stopped.
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");

    juce::TextEditor monitor;
    monitor.setMultiLine(true);
    monitor.setReadOnly(true);
    monitor.setScrollbarsShown(true);
    monitor.setBounds(0, 0, 600, 164);
    tb3::ui::MidiMonitorFeed feed;
    const auto inject = [&](std::vector<std::uint8_t> bytes) { transport.inject(bytes); };

    const auto lastLine = [&] {
        const auto lines = juce::StringArray::fromLines(monitor.getText().trimEnd());
        return lines.isEmpty() ? juce::String() : lines[lines.size() - 1];
    };
    const auto newestLineVisible = [&] {
        auto* viewport = dynamic_cast<juce::Viewport*>(monitor.getChildComponent(0));
        require(viewport != nullptr, "TextEditor viewport not found");
        auto* content = viewport->getViewedComponent();
        require(content != nullptr, "TextEditor content not found");
        // Caret at the end, view scrolled to the bottom, caret (editor-local) inside the visible area.
        const auto caret = monitor.getCaretRectangle();
        return monitor.getCaretPosition() == monitor.getTotalNumChars()
            && viewport->getViewPositionY() > 0
            && viewport->getViewPositionY() + viewport->getMaximumVisibleHeight() >= content->getHeight()
            && monitor.getLocalBounds().contains(caret.getCentre());
    };

    std::uint64_t cc = 0;
    int rebuilds = 0;
    // 10 GUI ticks of a fast CC74 sweep interleaved with MIDI Clock, far more events per tick than the tail holds.
    for (int tick = 0; tick < 10; ++tick) {
        for (int i = 0; i < 400; ++i) {
            inject({0xB1, 74, static_cast<std::uint8_t>(cc++ % 128)});
            if (i % 4 == 0) inject({0xF8});
        }
        inject({0xB1, 74, 99});
        if (tb3::ui::refreshMidiMonitor(monitor, log, false, feed)) ++rebuilds;
        require(lastLine().contains("Cutoff = 99"), "monitor does not end with the newest CC74 value");
        require(newestLineVisible(), "monitor view is not scrolled to the newest event");
        const auto lineCount = juce::StringArray::fromLines(monitor.getText().trimEnd()).size();
        require(lineCount == static_cast<int>(tb3::ui::midiMonitorTailEvents),
                "monitor text is not bounded to the tail while the log grows");
    }
    require(rebuilds == 10, "monitor did not rebuild once per changed tick");
    require(log.snapshot().size() > 10 * 400, "burst was not fully logged for diagnostics");

    // Idle ticks after the burst: nothing new arrived, so nothing may be re-rendered or replayed.
    const auto settled = monitor.getText();
    for (int tick = 0; tick < 20; ++tick)
        require(!tb3::ui::refreshMidiMonitor(monitor, log, false, feed), "unchanged log re-rendered the monitor");
    require(monitor.getText() == settled && newestLineVisible(), "monitor kept moving after the burst ended");

    // A single post-burst event appears immediately as the visible last line.
    inject({0xB1, 74, 12});
    require(tb3::ui::refreshMidiMonitor(monitor, log, false, feed), "new event did not refresh the monitor");
    require(lastLine().contains("Cutoff = 12") && newestLineVisible(), "post-burst event not shown immediately");

    // Expert raw toggle re-renders without a new event.
    require(tb3::ui::refreshMidiMonitor(monitor, log, true, feed) && lastLine().contains("raw=[B1 4A 0C]"),
            "expert raw toggle did not refresh the monitor");
    std::cout << "PASS MIDI monitor follows newest events without backlog\n";
}

void portRefreshKeepsChosenPortByIdentifier() {
    // Regression: "Refresh ports" re-selected item 1 in both lists (SG Device I/O / GS Wavetable Synth)
    // although the chosen "3- TB-3" ports were still listed, so the next Connect would open a foreign port.
    using studio::midi::MidiPort;
    const MidiPort sgIn {"\\\\?\\root#media#agmidiin", "SG Device I/O", true, false};
    const MidiPort tb3In {"\\\\?\\usb#vid_0582&pid_017b#midi1-1", "3- TB-3", true, false};
    const MidiPort ctrlIn {"\\\\?\\usb#vid_0582&pid_017b#midi1-2", "3- TB-3 CTRL", true, false};
    const MidiPort gsOut {"Microsoft GS Wavetable Synth", "Microsoft GS Wavetable Synth", false, true};
    const MidiPort sgOut {"\\\\?\\root#media#agmidiin", "SG Device I/O", false, true};
    const MidiPort tb3Out {"\\\\?\\usb#vid_0582&pid_017b#midi1-1", "3- TB-3", false, true};
    const MidiPort ctrlOut {"\\\\?\\usb#vid_0582&pid_017b#midi1-2", "3- TB-3 CTRL", false, true};

    juce::ComboBox inputs;
    juce::ComboBox outputs;
    tb3::ui::MidiPortSelection in {true, "Input: "};
    tb3::ui::MidiPortSelection out {false, "Output: "};
    inputs.onChange = [&] { tb3::ui::rememberPortChoice(in, inputs); };
    outputs.onChange = [&] { tb3::ui::rememberPortChoice(out, outputs); };
    const auto refresh = [&](const std::vector<MidiPort>& ports) {
        tb3::ui::refreshPortSelection(in, inputs, ports);
        tb3::ui::refreshPortSelection(out, outputs, ports);
    };
    const auto pick = [](juce::ComboBox& combo, const juce::String& text) {
        for (int index = 0; index < combo.getNumItems(); ++index)
            if (combo.getItemText(index) == text) { combo.setSelectedItemIndex(index, juce::sendNotificationSync); return; }
        throw std::runtime_error("port to pick is not listed");
    };

    refresh({sgIn, tb3In, ctrlIn, gsOut, sgOut, tb3Out, ctrlOut});
    require(tb3::ui::selectedPortId(in, inputs) == sgIn.identifier && tb3::ui::selectedPortId(out, outputs) == gsOut.identifier,
            "first population no longer offers the first port as initial choice");
    // Input and output are chosen independently of each other.
    pick(inputs, "Input: 3- TB-3");
    pick(outputs, "Output: 3- TB-3 CTRL");

    for (int round = 0; round < 3; ++round) {
        refresh({sgIn, tb3In, ctrlIn, gsOut, sgOut, tb3Out, ctrlOut});
        require(inputs.getText() == "Input: 3- TB-3" && tb3::ui::selectedPortId(in, inputs) == tb3In.identifier,
                "refresh with unchanged ports changed the input selection");
        require(outputs.getText() == "Output: 3- TB-3 CTRL" && tb3::ui::selectedPortId(out, outputs) == ctrlOut.identifier,
                "refresh with unchanged ports changed the output selection");
    }

    // Same ports in another order: the choice follows the identifier, not the list position.
    refresh({ctrlOut, tb3Out, gsOut, sgOut, ctrlIn, tb3In, sgIn});
    require(inputs.getText() == "Input: 3- TB-3" && inputs.getSelectedItemIndex() == 1
                && tb3::ui::selectedPortId(in, inputs) == tb3In.identifier,
            "reordered refresh did not keep the input port");
    require(outputs.getText() == "Output: 3- TB-3 CTRL" && outputs.getSelectedItemIndex() == 0
                && tb3::ui::selectedPortId(out, outputs) == ctrlOut.identifier,
            "reordered refresh did not keep the output port");

    // A second device with the same display name is not mistaken for the chosen one.
    const MidiPort twinIn {"\\\\?\\usb#vid_0582&pid_017b#other#midi1-1", "3- TB-3", true, false};
    refresh({twinIn, sgIn, tb3In, gsOut, ctrlOut});
    require(inputs.getSelectedItemIndex() == 2 && tb3::ui::selectedPortId(in, inputs) == tb3In.identifier,
            "refresh matched a same-named port instead of the chosen identifier");

    // The chosen input vanishes: no fallback to item 1, the box says the port is unavailable.
    for (int round = 0; round < 2; ++round) {
        refresh({sgIn, ctrlIn, gsOut, sgOut, ctrlOut});
        require(inputs.getSelectedItemIndex() == -1 && !tb3::ui::selectedPortId(in, inputs),
                "vanished input fell back to another port");
        require(inputs.getText().isEmpty() && inputs.getTextWhenNothingSelected().contains("3- TB-3")
                    && inputs.getTextWhenNothingSelected().contains("nicht verf"),
                "vanished input is not shown as unavailable");
        require(tb3::ui::selectedPortId(out, outputs) == ctrlOut.identifier,
                "vanished input disturbed the output selection");
    }
    // Both chosen ports vanish at once: still nothing selected, not the first entries.
    refresh({sgIn, gsOut, sgOut});
    require(!tb3::ui::selectedPortId(in, inputs) && !tb3::ui::selectedPortId(out, outputs)
                && inputs.getSelectedItemIndex() == -1 && outputs.getSelectedItemIndex() == -1,
            "vanished ports fell back to the first listed ports");
    // They come back: the remembered choice is re-selected, not whatever is listed first.
    refresh({sgIn, ctrlIn, tb3In, gsOut, sgOut, tb3Out, ctrlOut});
    require(tb3::ui::selectedPortId(in, inputs) == tb3In.identifier && inputs.getTextWhenNothingSelected().isEmpty(),
            "returning input port was not re-selected");
    require(tb3::ui::selectedPortId(out, outputs) == ctrlOut.identifier, "returning output port was not re-selected");

    // No ports at all and nothing chosen yet: nothing is selected and nothing is invented.
    juce::ComboBox empty;
    tb3::ui::MidiPortSelection none {true, "Input: "};
    tb3::ui::refreshPortSelection(none, empty, {});
    require(!none.chosenId && empty.getSelectedItemIndex() == -1 && empty.getTextWhenNothingSelected().isEmpty(),
            "empty port list produced a selection");
    std::cout << "PASS Refresh ports keeps the chosen port and never falls back to item 1\n";
}

void portRefreshKeepsOpenConnectionOnChosenPorts() {
    // The UI selection must keep naming the ports the transport has open; refreshing may neither
    // close, reopen nor re-target it. FakeMidiTransport only opens "fake-in"/"fake-out".
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};

    using studio::midi::MidiPort;
    auto ports = transport.enumeratePorts();
    ports.insert(ports.begin(), {MidiPort {"sg-in", "SG Device I/O", true, false},
                                 MidiPort {"gs-out", "Microsoft GS Wavetable Synth", false, true}});

    juce::ComboBox inputs;
    juce::ComboBox outputs;
    tb3::ui::MidiPortSelection in {true, "Input: "};
    tb3::ui::MidiPortSelection out {false, "Output: "};
    inputs.onChange = [&] { tb3::ui::rememberPortChoice(in, inputs); };
    outputs.onChange = [&] { tb3::ui::rememberPortChoice(out, outputs); };
    tb3::ui::refreshPortSelection(in, inputs, ports);
    tb3::ui::refreshPortSelection(out, outputs, ports);
    inputs.setSelectedItemIndex(1, juce::sendNotificationSync);
    outputs.setSelectedItemIndex(1, juce::sendNotificationSync);
    require(tb3::ui::selectedPortId(in, inputs) == "fake-in" && tb3::ui::selectedPortId(out, outputs) == "fake-out",
            "test setup did not select the fake ports");
    require(engine.connect(*tb3::ui::selectedPortId(in, inputs), *tb3::ui::selectedPortId(out, outputs)),
            "connect from the UI selection failed");
    const auto sentBefore = transport.sent().size();

    std::reverse(ports.begin(), ports.end());
    tb3::ui::refreshPortSelection(in, inputs, ports);
    tb3::ui::refreshPortSelection(out, outputs, ports);
    require(transport.isOpen() && engine.connectionState() != studio::core::ConnectionState::Error,
            "refresh closed the open connection");
    require(transport.sent().size() == sentBefore, "refresh caused MIDI output (reconnect / identity request)");
    require(tb3::ui::selectedPortId(in, inputs) == "fake-in" && tb3::ui::selectedPortId(out, outputs) == "fake-out",
            "UI selection no longer matches the open transport after refresh");

    // Disconnect + Connect after the refresh must reopen the same ports, not a foreign first entry.
    engine.disconnect();
    require(engine.connect(*tb3::ui::selectedPortId(in, inputs), *tb3::ui::selectedPortId(out, outputs))
                && transport.isOpen(),
            "reconnect after refresh targeted another port");
    std::cout << "PASS Refresh ports leaves the open connection on the chosen ports\n";
}

} // namespace

// R2 F12: UI edits never let an engine exception escape; EFX slots follow the type.
void parameterEditsNeverThrowAndEfxSlotsFollowTheType() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    const auto& registry = engine.registry();
    const auto& slot12 = registry.byId("efx1-parameter-12");

    auto view = tb3::ui::slotView(engine, state, slot12);
    require(view.dynamicEffectSlot && !view.usable, "EFX slot editable while the type is unknown");

    tb3::ui::EditOutcome outcome;
    bool escaped = false;
    try {
        outcome = tb3::ui::applyUserEdit(engine, "efx1-parameter-12", 5);
    } catch (...) {
        escaped = true;
    }
    require(!escaped && outcome.rejected && !outcome.written && !outcome.reason.empty(),
            "unknown EFX type edit escaped or was not reported");
    require(!state.get("efx1-parameter-12").intendedValue && transport.sent().empty(),
            "rejected EFX edit changed state or wrote MIDI");

    state.observe("efx1-type", 10, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    view = tb3::ui::slotView(engine, state, slot12);
    const auto* meaning = registry.effectMeaning(tb3::protocol::BlockId::Efx1, 10, 12);
    require(meaning && view.usable && view.name == meaning->name && view.minimum == meaning->rawMin
                && view.maximum == meaning->rawMax,
            "EFX slot view does not follow the selected type");
    outcome = tb3::ui::applyUserEdit(engine, "efx1-parameter-12", meaning->rawMax + 1);
    require(outcome.rejected && !state.get("efx1-parameter-12").intendedValue,
            "out-of-range EFX edit was not rejected cleanly");

    require(registry.effectTypeName(tb3::protocol::BlockId::Efx1, 10)->compare("EQ") == 0
                && registry.effectTypeName(tb3::protocol::BlockId::Efx2, 9)->compare("Reverb") == 0
                && registry.effectTypeName(tb3::protocol::BlockId::Efx1, 11) == nullptr,
            "documented EFX type names are missing or unknown types are accepted");

    state.observe("efx1-type", 1, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    bool foundUnused = false;
    for (int s = 1; s <= 12 && !foundUnused; ++s) {
        if (registry.effectMeaning(tb3::protocol::BlockId::Efx1, 1, s)) continue;
        const auto unused = tb3::ui::slotView(engine, state, registry.byId("efx1-parameter-" + std::to_string(s)));
        require(!unused.usable && unused.unused && unused.name == "Unused for selected type", "unused EFX slot is editable or visible");
        foundUnused = true;
    }
    require(foundUnused, "Compressor test setup has no unused slot");

    state.observe("efx1-type", 11, studio::core::ValueProvenance::DeviceDt1, studio::core::ObservationScope::Stored);
    view = tb3::ui::slotView(engine, state, slot12);
    require(!view.usable && !view.unused && view.name == "Unknown EFX type",
            "unknown EFX type was confused with an unused slot");

    const auto plain = tb3::ui::slotView(engine, state, registry.byId("cutoff"));
    require(!plain.dynamicEffectSlot && plain.usable, "non-EFX control changed by slot view");
    std::cout << "PASS EFX edits never throw into the UI and follow the selected type\n";
}

void manualDisconnectPausesAutoReconnectAndDiffIsReadOnly() {
    tb3::ui::AutoReconnectPolicy policy;
    const double interval = 2000.0;
    require(!policy.shouldAttempt(true, false, true, 10000.0, interval), "auto reconnect before any connection");
    policy.noteConnected();
    require(!policy.shouldAttempt(true, true, true, 10000.0, interval), "auto reconnect while still open");
    // Lost connection: retried on the earlier ports, rate limited.
    require(policy.shouldAttempt(true, false, true, 10000.0, interval), "lost connection not retried");
    require(!policy.shouldAttempt(true, false, true, 11000.0, interval), "retry not rate limited");
    require(policy.shouldAttempt(true, false, true, 12100.0, interval), "retry after interval missing");
    // Other ports chosen in the combobox: never jump there automatically.
    require(!policy.shouldAttempt(true, false, false, 20000.0, interval), "auto reconnect to an unconfirmed selection");
    require(tb3::ui::connectionSheetText(policy, true, false).find("other ports") != std::string::npos,
            "sheet does not explain the changed selection");
    // R2 F10: a clicked Disconnect is a deliberate mode.
    policy.noteUserDisconnect();
    for (double t = 30000.0; t < 60000.0; t += 2500.0)
        require(!policy.shouldAttempt(true, false, true, t, interval), "auto reconnect overrode a manual disconnect");
    require(tb3::ui::connectionSheetText(policy, true, true).find("Disconnected by you") != std::string::npos,
            "manual disconnect not shown as such");
    policy.noteUserConnect();
    policy.noteConnected();
    require(policy.shouldAttempt(true, false, true, 90000.0, interval), "auto reconnect not re-armed by Connect");
    require(!policy.shouldAttempt(false, false, true, 99000.0, interval), "auto reconnect ran while switched off");

    // Diff text: read-only wording, no send offer, intent kept.
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    tb3::engine::ReconnectDiff diff;
    require(tb3::ui::reconnectDiffText(diff, engine.registry()).empty(), "inactive diff produced text");
    diff.active = true;
    diff.collecting = true;
    require(tb3::ui::reconnectDiffText(diff, engine.registry()).find("pending") != std::string::npos,
            "unanswered reconnect looked like 'no change'");
    diff.collecting = false;
    require(tb3::ui::reconnectDiffText(diff, engine.registry()).find("matches") != std::string::npos,
            "finished empty diff not reported as match");
    diff.entries.push_back({"distortion-drive", 0, 0, 1, std::nullopt});
    diff.entries.push_back({"distortion-tone", 30, 0, 7, 30});
    const auto text = tb3::ui::reconnectDiffText(diff, engine.registry());
    require(text.find("2 value(s)") != std::string::npos && text.find("nothing sent") != std::string::npos,
            "diff summary missing or not read-only");
    require(text.find("Distortion Drive: 0 \xE2\x86\x92 1") != std::string::npos, "R16 drive line missing");
    require(text.find("your 30 kept, not resent") != std::string::npos, "kept intent not explained");
    require(text.find("Send") == std::string::npos && text.find("Resend") == std::string::npos,
            "diff offers a send action");
    for (int i = 0; i < 10; ++i) diff.entries.push_back({"distortion-bottom", 0, 0, i + 1, std::nullopt});
    require(tb3::ui::reconnectDiffText(diff, engine.registry(), 6).find("6 more") != std::string::npos,
            "long diff not bounded");
    std::cout << "PASS manual disconnect pauses auto reconnect; reconnect diff is read-only\n";
}

void deviceChipIsGreenOnlyForConfirmedTb3() {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    using tb3::ui::ChipTone;
    require(tb3::ui::deviceChip(transport.isOpen(), engine.identityStatus()).tone == ChipTone::Muted,
            "chip not muted without ports");
    require(engine.connect("fake-in", "fake-out"), "fake connect failed");
    auto chip = tb3::ui::deviceChip(transport.isOpen(), engine.identityStatus());
    require(chip.tone == ChipTone::Pending && chip.text.find("identity pending") != std::string::npos,
            "AC02/F11: open ports shown as a confirmed TB-3");
    // Non-TB-3 identity reply (family 00 00): rejected, red.
    transport.inject(std::vector<std::uint8_t> {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x00, 0x00, 0x00, 0x00,
                                                0x00, 0x01, 0x00, 0x00, 0xf7});
    chip = tb3::ui::deviceChip(transport.isOpen(), engine.identityStatus());
    require(chip.tone == ChipTone::Error, "foreign identity not shown as error");
    require(engine.connect("fake-in", "fake-out"), "fake reconnect failed");
    transport.inject(std::vector<std::uint8_t> {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00,
                                                0x00, 0x01, 0x00, 0x00, 0xf7});
    chip = tb3::ui::deviceChip(transport.isOpen(), engine.identityStatus());
    require(chip.tone == ChipTone::Confirmed && chip.text.find("TB-3") != std::string::npos,
            "confirmed TB-3 not shown green");
    transport.simulateDisconnect();
    engine.tick();
    require(tb3::ui::deviceChip(transport.isOpen(), engine.identityStatus()).tone == ChipTone::Muted,
            "chip stayed green after disconnect");
    std::cout << "PASS device chip is green only for a TB-3 identity confirmed in this session\n";
}

int main() {
    try {
        juce::ScopedJuceInitialiser_GUI juce;
        readAllFeedbackReportsBlocksAndNonRq1Unknowns();
        sendFeedbackNamesVerifiedBlocksAndUnreadableValuesSeparately();
        receiveRunsReadAllOnceWithoutFile();
        receiveAndSaveNeverReportSavedOnFileErrors();
        ux002ReceiveAfterLocalLoadKeepsPresetsApart();
        ux001LoadTransferModes();
        midiMonitorFollowsNewestEventsWithoutBacklog();
        portRefreshKeepsChosenPortByIdentifier();
        portRefreshKeepsOpenConnectionOnChosenPorts();
        parameterEditsNeverThrowAndEfxSlotsFollowTheType();
        manualDisconnectPausesAutoReconnectAndDiffIsReadOnly();
        deviceChipIsGreenOnlyForConfirmedTb3();
        bool callbackState = false;
        int callbackCount = 0;
        int readCount = 0;
        ExtendedLayerPanel panel([&](bool enabled) {
            callbackState = enabled;
            ++callbackCount;
        }, [&] {
            ++readCount;
        });
        panel.setBounds(0, 0, 760, 94);

        auto* toggle = child<juce::ToggleButton>(panel, "extended-layer-toggle");
        auto* chip = child<juce::Label>(panel, "extended-layer-chip");
        auto* warning = child<juce::Label>(panel, "extended-layer-warning");
        auto* status = child<juce::Label>(panel, "extended-layer-status");
        auto* read = child<juce::TextButton>(panel, "extended-layer-read");
        require(toggle && chip && warning && status && read, "Extended Sound panel controls are incomplete");
        require(!toggle->getToggleState() && !panel.extendedLayerEnabled(),
                "Extended Layer was not disabled by default");
        require(chip->getText() == "Extended", "Extended chip is missing");
        // AC12 (decision 14.11.): OFF is neutral; the violet marker belongs to ON only.
        require(chip->findColour(juce::Label::backgroundColourId) != juce::Colour(0xffa970ff),
                "AC12: Extended chip is violet while the layer is OFF");
        require(warning->getText().containsIgnoreCase("nicht von Roland dokumentiert")
                    && warning->getText().containsIgnoreCase("Backup"),
                "Extended warning does not explain the RE risk and backup recommendation");
        panel.setReadAvailable(true);
        require(!read->isVisible() && !read->isEnabled(),
                "manual Extended read was exposed while the layer was disabled");

        panel.setCapabilityStatus(studio::core::CapabilityStatus::Experimental,
                                  studio::core::CapabilityStatus::Experimental,
                                  studio::core::CapabilityStatus::Untested);
        require(status->getText().contains("EXPERIMENTAL")
                    && status->getText().contains("UNTESTED"),
                "Extended capability semantics are not visible in the Sound panel");

        toggle->setToggleState(true, juce::dontSendNotification);
        toggle->onClick();
        require(panel.extendedLayerEnabled() && callbackState && callbackCount == 1,
                "Sound panel did not exclusively opt in to the Extended Layer");
        require(status->getText().startsWith("Enabled"),
                "Extended Sound panel did not show the enabled state");
        require(chip->findColour(juce::Label::backgroundColourId) == juce::Colour(0xffa970ff),
                "Extended chip does not use the planned violet marker when ON");
        require(read->isVisible() && read->isEnabled(),
                "manual Extended read was not available after explicit opt-in");
        read->onClick();
        require(readCount == 1, "manual Extended read action did not invoke its callback exactly once");

        toggle->setToggleState(false, juce::dontSendNotification);
        toggle->onClick();
        require(!panel.extendedLayerEnabled() && !callbackState && callbackCount == 2,
                "Extended Layer could not be disabled again");
        require(!read->isVisible() && !read->isEnabled() && readCount == 1,
                "manual Extended read remained exposed or ran while the layer was disabled");
        require(chip->findColour(juce::Label::backgroundColourId) != juce::Colour(0xffa970ff),
                "AC12: Extended chip stays violet after switching OFF");

        std::cout << "PASS Extended Sound panel safety and capability UI\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
