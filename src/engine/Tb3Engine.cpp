#include "tb3/engine/Tb3Engine.h"

#include "tb3/library/PatchLibrary.h"
#include "tb3/protocol/MidiMessageRouter.h"
#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <stdexcept>

namespace tb3::engine {
namespace {
constexpr auto efx1TypeId = "efx1-type";
constexpr auto tremoloLevelId = "efx1-parameter-9";
constexpr int tremoloType = 4;
constexpr int tremoloLevelMax = 100;
// BUG-001: the official Tremolo slot reports 0 even after a verified change.
// The Dope Robot endpoint is admitted only by the active Tremolo edit/read path.
constexpr protocol::Address tremoloReferenceBlock {{0x10, 0x00, 0x10, 0x00}};
constexpr protocol::Address tremoloReferenceLevel {{0x10, 0x00, 0x10, 0x20}};
constexpr std::uint32_t tremoloReferenceSize = 0x5f;
constexpr std::size_t tremoloReferenceOffset = 0x20;
// UX-009: write only the two EFFECT assignment bytes. Verify with a full-block read
// so the two-byte DT1 sent by the editor cannot satisfy the verification.
constexpr protocol::Address effectAssignmentAddress {{0x10, 0x00, 0x14, 0x06}};
constexpr std::uint32_t effectAssignmentSize = 2;
constexpr protocol::Address effectAssignmentBlock {{0x10, 0x00, 0x14, 0x00}};
constexpr std::uint32_t effectAssignmentBlockSize = 0x12;
constexpr std::size_t effectAssignmentOffset = 6;
// UX-001 CC probe 12.12.2026: Cutoff, Resonance and Env depth are nibble pairs at offsets 0, 2, 4
// of the VCF view, Accent at offset 14 of the assign view; each raw value is 2 x the CC value.
constexpr protocol::Address receiveVcfView {{0x10, 0x00, 0x0a, 0x00}};
constexpr std::uint32_t receiveVcfViewSize = 0x0b;
constexpr std::size_t receiveAccentOffset = 14;

std::string effectTargetHex(std::uint8_t target) {
    constexpr char digits[] = "0123456789ABCDEF";
    return std::string("0x") + digits[target >> 4] + digits[target & 0x0f];
}

bool isEffectAssignmentRequest(RequestKind kind) {
    return kind == RequestKind::ReadEffectAssignment || kind == RequestKind::CheckEffectAssignment
        || kind == RequestKind::VerifyEffectAssignment;
}
}

void initializeTb3Capabilities(diagnostics::CapabilityReport& report) {
    for (const auto* name : {"T1.port-enumeration", "T1.identity", "T1.port-ownership",
                             "T2.cc-direction", "T2.cc-mapping", "T2.echo",
                             "T2.cc-mapping.cutoff", "T2.cc-mapping.resonance",
                             "T2.cc-mapping.accent", "T2.cc-mapping.effect",
                             "T2.cc-mapping.env-mod-x", "T2.cc-mapping.env-mod-y",
                             "T2.cc-mapping.tuning", "T2.cc-mapping.scatter", "T2.echo.cutoff",
                             "T2.echo.resonance", "T2.echo.accent", "T2.echo.effect",
                             "T2.echo.env-mod-x", "T2.echo.env-mod-y", "T2.echo.tuning",
                             "T2.echo.scatter-type", "T2.echo.scatter-depth",
                             "T2.host-to-device-cc",
                              "T2.host-to-device-cc.cutoff", "T2.host-to-device-cc.effect",
                              "T2.host-to-device-cc.resonance", "T2.host-to-device-cc.accent",
                              "T2.host-to-device-cc.env-mod-x", "T2.host-to-device-cc.env-mod-y",
                              "T2.host-to-device-cc.tuning",
                              "T2.host-to-device-cc.scatter-type",
                              "T2.host-to-device-cc.scatter-depth",
                             "T2.effective-output.tb3", "T2.effective-output.tb3-ctrl",
                             "T2.port-duplication", "T2.touchpad-keyboard",
                             "T2.pattern-output", "T2.background-clock",
                             "T3.patch-rq1-response", "T3.distortion-rq1-response",
                             "T3.efx1-rq1-response", "T3.efx2-rq1-response",
                              "T3.controller-rq1.response-present",
                              "T3.controller-rq1.live-state-readable",
                              "T3.distortion-drive.dt1-roundtrip-restore",
                              "T4.extended.lfo.read",
                              "T4.extended.vcf.read",
                              "T4.extended.lfo-retrigger.write-roundtrip-restore"}) {
        report.record({name, core::CapabilityStatus::Untested, "Not run", {}, {}, {},
                       "No real hardware observation recorded"});
    }
}

void applyRecordedTb3HardwareFindings(diagnostics::CapabilityReport& report) {
    // R2 F13: these are historical records, not measurements of the current
    // device, port or build. The date comes from the record; port, platform and
    // build were not recorded and are not assumed.
    const auto historical = [&report](diagnostics::CapabilityEvidence evidence) {
        evidence.context.origin = diagnostics::EvidenceOrigin::HistoricalRecord;
        const auto& name = evidence.testName;
        for (std::size_t i = 0; i + 10 <= name.size(); ++i) {
            const auto digit = [&](std::size_t k) { return name[i + k] >= '0' && name[i + k] <= '9'; };
            if (digit(0) && digit(1) && digit(2) && digit(3) && name[i + 4] == '-' && digit(5) && digit(6)
                && name[i + 7] == '-' && digit(8) && digit(9)) {
                evidence.context.measuredOn = name.substr(i, 10);
                break;
            }
        }
        if (evidence.deviceIdentity.find("Direct USB '3- TB-3'") != std::string::npos)
            evidence.context.port = "Direct USB '3- TB-3'";
        report.record(std::move(evidence));
    };
    constexpr auto test = "Real hardware gate reported 2026-09-15";
    constexpr auto device = "Roland TB-3; identity F0 7E 10 06 02 41 7B 02 00 00 00 03 01 00 F7";

    historical({"T1.port-enumeration", core::CapabilityStatus::Available, test, device, {}, {},
                   "Ports 'TB-3' and 'TB-3 CTRL' both opened successfully"});
    historical({"T1.identity", core::CapabilityStatus::Available, test, device, {}, {},
                   "Both ports returned the matching Universal Identity Reply in approximately 1 ms; "
                   "firmware not inferred from revision bytes 00 03 01 00"});
    historical({"T3.patch-rq1-response", core::CapabilityStatus::Available, test, device, {}, {},
                   "TB-3 port: matching checksum-valid DT1, 46 frame bytes, approximately 3 ms"});
    historical({"T3.distortion-rq1-response", core::CapabilityStatus::Available, test, device, {}, {},
                   "TB-3 port: matching checksum-valid DT1, 20 frame bytes, approximately 2-3 ms"});
    historical({"T3.efx1-rq1-response", core::CapabilityStatus::Available, test, device, {}, {},
                   "TB-3 port: matching checksum-valid DT1, 39 frame bytes, approximately 2-3 ms"});
    historical({"T3.efx2-rq1-response", core::CapabilityStatus::Available, test, device, {}, {},
                   "TB-3 port: matching checksum-valid DT1, 35 frame bytes, approximately 2-3 ms"});
    historical({"T3.controller-rq1.response-present", core::CapabilityStatus::Available, test, device, {}, {},
                   "7/7 matching checksum-valid DT1 replies; all reported value 0"});
    historical({"T3.controller-rq1.live-state-readable", core::CapabilityStatus::Unavailable, test, device, {}, {},
                   "Repeated after substantial physical controller changes; all seven replies remained byte-identical at value 0"});
    historical({"T3.distortion-drive.dt1-roundtrip-restore", core::CapabilityStatus::Available, test, device, {}, {},
                   "Address 00 20 10 02: read 0, write 1, read 1, restore 0, read 0; restore successful"});

    constexpr auto t2Test = "Real T2 hardware gate observed 2026-09-16";
    historical({"T2.cc-direction", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Manual hardware movements produced MIDI input on both 'TB-3' and 'TB-3 CTRL'"});
    historical({"T2.cc-mapping", core::CapabilityStatus::Untested, t2Test, device, {}, {},
                   "Aggregate deliberately unresolved; use per-controller evidence because Scatter differed and other official CCs were not physically tested"});
    historical({"T2.cc-mapping.cutoff", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Both inputs: CC 74, channel 2, observed 0..127"});
    historical({"T2.cc-mapping.resonance", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Both inputs: CC 71, channel 2, observed 0..127"});
    historical({"T2.cc-mapping.accent", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Both inputs: CC 16, channel 2, observed 0..127"});
    historical({"T2.cc-mapping.effect", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Both inputs: CC 17, channel 2, observed 0..127"});
    historical({"T2.cc-mapping.env-mod-x", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "ENV MOD on both inputs: CC 12, channel 2; horizontal sweep observed 0..127; X and Y are emitted as paired CCs"});
    historical({"T2.cc-mapping.env-mod-y", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "ENV MOD on both inputs: CC 13, channel 2; vertical sweep observed 0..126; X and Y are emitted as paired CCs"});
    historical({"T2.cc-mapping.scatter", core::CapabilityStatus::Unavailable, t2Test, device, {}, {},
                   "No movement-correlated MIDI appeared in stopped or running Scatter tests; running-pattern CC 102/103 and notes were also present without touch"});
    historical({"T2.port-duplication", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "All tested knob, ENV MOD and keyboard-pad messages appeared with identical type/channel/controller on both input ports"});
    historical({"T2.touchpad-keyboard", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Keyboard-mode horizontal pad movement: NOTE_ON/OFF channel 2, notes 37..48, value 64, on both inputs"});
    historical({"T2.pattern-output", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Running-pattern control window and no-touch baseline: CC 102/103 values 0..127 and NOTE_ON/OFF notes 24..60 on channel 2, both inputs"});
    historical({"T2.background-clock", core::CapabilityStatus::Available, t2Test, device, {}, {},
                   "Idle observation: MIDI Clock F8 on 'TB-3'; no Clock observed on 'TB-3 CTRL' in the same short window"});
    historical({"T2.echo.cutoff", core::CapabilityStatus::Unavailable, t2Test, device, {}, {},
                   "CC 74 value 0 channel 2 sent once through each output; no matching input on either port in either four-second window"});
    constexpr auto hostCcTest = "Real reversible Host-to-TB-3 CC gate observed 2026-09-16";
    historical({"T2.host-to-device-cc", core::CapabilityStatus::Available, hostCcTest, device, {}, {},
                   "Host CC control is effective for the tested Cutoff and Effect mappings on both available output ports; not generalized to other CCs"});
    historical({"T2.host-to-device-cc.cutoff", core::CapabilityStatus::Available, hostCcTest, device, {}, {},
                   "Channel 2 CC 74: known 0, write 127, audible filter opening, restore 0 audible; confirmed separately through outputs 'TB-3' and 'TB-3 CTRL'"});
    historical({"T2.host-to-device-cc.effect", core::CapabilityStatus::Available, hostCcTest, device, {}, {},
                   "Channel 2 CC 17: known 0, write 127, audible effect change, restore 0 audible; confirmed separately through outputs 'TB-3' and 'TB-3 CTRL'"});
    historical({"T2.effective-output.tb3", core::CapabilityStatus::Available, hostCcTest, device, {}, {},
                   "Output 'TB-3' produced audible Cutoff and Effect changes and successful restores"});
    historical({"T2.effective-output.tb3-ctrl", core::CapabilityStatus::Available, hostCcTest, device, {}, {},
                   "Output 'TB-3 CTRL' produced audible Cutoff and Effect changes and successful restores"});
    historical({"T2.echo.cutoff", core::CapabilityStatus::Unavailable, hostCcTest, device, {}, {},
                   "No CC 74 echo on either input for write or restore through either output; device effect was nevertheless audible"});
    historical({"T2.echo.effect", core::CapabilityStatus::Unavailable, hostCcTest, device, {}, {},
                   "No CC 17 echo on either input for write or restore through either output; device effect was nevertheless audible"});
    constexpr auto completedPerformanceCcTest = "Real reversible Host-to-TB-3 performance CC gates reported 2026-09-17";
    historical({"T2.host-to-device-cc", core::CapabilityStatus::Available, completedPerformanceCcTest, device, {}, {},
                   "Host CC control is effective for all six tested Performance mappings; Tuning is recorded separately; not generalized to Scatter or other CCs"});
    historical({"T2.host-to-device-cc.resonance", core::CapabilityStatus::Available, completedPerformanceCcTest, device, {}, {},
                   "Channel 2 CC 71: known 0, write 127 produced clear audible change, restore 0 successful"});
    historical({"T2.host-to-device-cc.accent", core::CapabilityStatus::Available, completedPerformanceCcTest, device, {}, {},
                   "Channel 2 CC 16: known 0, write 127 produced clear audible change, restore 0 successful"});
    historical({"T2.host-to-device-cc.env-mod-x", core::CapabilityStatus::Available, completedPerformanceCcTest, device, {}, {},
                   "Channel 2 CC 12: controlled 0 to 127 to 0 test produced audible device effect"});
    historical({"T2.host-to-device-cc.env-mod-y", core::CapabilityStatus::Available, completedPerformanceCcTest, device, {}, {},
                   "Channel 2 CC 13: controlled 127 to 0 to 127 test produced audible device effect"});
    historical({"T2.echo.resonance", core::CapabilityStatus::Unavailable, completedPerformanceCcTest, device, {}, {},
                   "No CC 71 echo on either input during write or restore"});
    historical({"T2.echo.accent", core::CapabilityStatus::Unavailable, completedPerformanceCcTest, device, {}, {},
                   "No CC 16 echo on either input during write or restore"});
    historical({"T2.echo.env-mod-x", core::CapabilityStatus::Unavailable, completedPerformanceCcTest, device, {}, {},
                   "No CC 12 echo on either input during the controlled test"});
    historical({"T2.echo.env-mod-y", core::CapabilityStatus::Unavailable, completedPerformanceCcTest, device, {}, {},
                   "No CC 13 echo on either input during the controlled test"});
    historical({"T2.echo", core::CapabilityStatus::Untested, completedPerformanceCcTest, device, {}, {},
                   "All six confirmed Performance CCs are non-echoing; aggregate remains UNTESTED for other CC functions"});

    constexpr auto tuningCcTest = "Real Host-to-TB-3 Tuning CC gate observed 2026-09-17";
    historical({"T2.host-to-device-cc.tuning", core::CapabilityStatus::Available,
                   tuningCcTest, device, {}, {},
                   "Output 'TB-3', channel 2 CC 104: WRITTEN baseline 64, then 32, 64, 96, final WRITTEN baseline 64; "
                   "pitch changes were clearly audible; original device state remained UNKNOWN and was not claimed restored"});
    historical({"T2.echo.tuning", core::CapabilityStatus::Unavailable,
                   tuningCcTest, device, {}, {},
                   "No CC 104 echo observed on input 'TB-3' or 'TB-3 CTRL' during the baseline test"});
    historical({"T2.echo", core::CapabilityStatus::Untested, tuningCcTest, device, {}, {},
                   "Six Performance CCs plus Tuning CC 104 are individually non-echoing; aggregate remains UNTESTED for Scatter and other CC functions"});

    constexpr auto scatterCcTest = "Real Host-to-TB-3 Scatter CC gates observed 2026-09-17";
    historical({"T2.host-to-device-cc.scatter-depth", core::CapabilityStatus::Available,
                   scatterCcTest, device, {}, {},
                   "Output 'TB-3', channel 2 CC 69: WRITTEN baseline 0, then 32, 64, 96, final WRITTEN baseline 0; "
                   "Scatter change was clearly audible; original device state remained UNKNOWN and was not claimed restored"});
    historical({"T2.host-to-device-cc.scatter-type", core::CapabilityStatus::Available,
                   scatterCcTest, device, {}, {},
                   "Output 'TB-3', channel 2 CC 68: no audible effect with Scatter Depth near 0; with controlled WRITTEN Depth 64, "
                   "values 0,16,32,48,64,80,96,112 produced clearly different Scatter/pattern effects; final Type baseline 0 and Depth baseline 0 were WRITTEN only"});
    historical({"T2.echo.scatter-depth", core::CapabilityStatus::Unavailable,
                   scatterCcTest, device, {}, {},
                   "No CC 69 echo observed on input 'TB-3' or 'TB-3 CTRL' during the baseline test"});
    historical({"T2.echo.scatter-type", core::CapabilityStatus::Unavailable,
                   scatterCcTest, device, {}, {},
                   "No CC 68 echo observed on input 'TB-3' or 'TB-3 CTRL' during the Depth-64 combination test"});
    historical({"T2.host-to-device-cc", core::CapabilityStatus::Available,
                   scatterCcTest, device, {}, {},
                   "Host CC control has parameter-specific real evidence for six Performance controls, Tuning, Scatter Type and Scatter Depth; not generalized to other CCs"});
    historical({"T2.echo", core::CapabilityStatus::Untested, scatterCcTest, device, {}, {},
                   "Confirmed CCs including Scatter Type/Depth are individually non-echoing; aggregate remains UNTESTED for other CC functions"});

    constexpr auto t4Test = "Real Extended LFO/VCF T4 gate observed 2026-09-26";
    constexpr auto t4Device = "Roland TB-3 via Direct USB '3- TB-3'; identity not re-probed in T4 run";
    historical({"T4.extended.lfo.read", core::CapabilityStatus::Available, t4Test, t4Device, {}, {},
                   "Unofficial RE block 10 00 00 00: checksum-valid exact-address DT1 with 13-byte payload "
                   "00 00 00 00 00 7F 00 00 40 40 40 00 00"});
    historical({"T4.extended.vcf.read", core::CapabilityStatus::Available, t4Test, t4Device, {}, {},
                   "Unofficial RE block 10 00 0A 00: checksum-valid exact-address DT1 with 11-byte payload "
                   "00 00 04 0C 00 00 00 7F 00 00 00"});
    historical({"T4.extended.lfo-retrigger.write-roundtrip-restore",
                   core::CapabilityStatus::Available, t4Test, t4Device, {}, {},
                   "Address 10 00 00 0C only: baseline 0, write 1, full LFO read changed only byte +0C, "
                   "restore 0, final 13-byte LFO payload exactly matched persisted baseline"});
}

Tb3Engine::Tb3Engine(midi::IMidiTransport& transport,
                     core::StateStore& state,
                     diagnostics::SessionLog& log,
                     diagnostics::CapabilityReport& capabilities,
                     TimingPolicy policy)
    : transport_(transport), state_(state), log_(log), capabilities_(capabilities), policy_(policy) {
    initializeTb3Capabilities(capabilities_);
    for (const auto& parameter : registry_.all()) state_.registerParameter(parameter.id, parameter.protocol);
    transport_.setMessageHandler([this](std::span<const std::uint8_t> bytes) { receiveFromTransport(bytes); });
    transport_.setDisconnectHandler([this] { receiveDisconnectFromTransport(); });
}

bool Tb3Engine::onOwnerThread() const { return std::this_thread::get_id() == ownerThread_; }

void Tb3Engine::advanceGeneration() {
    ++connectionGeneration_;
    publishedGeneration_.store(connectionGeneration_, std::memory_order_release);
}

void Tb3Engine::receiveFromTransport(std::span<const std::uint8_t> bytes) {
    if (onOwnerThread()) {
        processInbound();
        onMessage(bytes);
        return;
    }
    std::lock_guard lock(inboxMutex_);
    if (inbox_.size() >= maxPendingInbound) {
        ++droppedInbound_;
        return;
    }
    inbox_.push_back({publishedGeneration_.load(std::memory_order_acquire), false,
                      std::vector<std::uint8_t>(bytes.begin(), bytes.end())});
}

void Tb3Engine::receiveDisconnectFromTransport() {
    if (onOwnerThread()) {
        processInbound();
        onDisconnect();
        return;
    }
    std::lock_guard lock(inboxMutex_);
    // A disconnect notice is never dropped by the bound; it only needs one slot.
    inbox_.push_back({publishedGeneration_.load(std::memory_order_acquire), true, {}});
}

void Tb3Engine::processInbound() {
    // Re-entrant calls (an applied event reaching a public entry point) return
    // immediately; the outer drain keeps strict FIFO order and bounded depth.
    if (!onOwnerThread() || processingInbound_) return;
    processingInbound_ = true;
    struct Reset { bool& flag; ~Reset() { flag = false; } } reset {processingInbound_};
    std::deque<InboundEvent> events;
    std::uint64_t droppedByBound = 0;
    {
        std::lock_guard lock(inboxMutex_);
        events.swap(inbox_);
        droppedByBound = droppedInbound_ - reportedDroppedInbound_;
        reportedDroppedInbound_ = droppedInbound_;
    }
    if (droppedByBound > 0)
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Inbound MIDI overflow: " + std::to_string(droppedByBound) + " message(s) discarded", std::nullopt});
    std::size_t stale = 0;
    for (const auto& event : events) {
        if (event.generation != connectionGeneration_) {
            ++stale;
            continue;
        }
        if (event.disconnect) onDisconnect();
        else onMessage(event.bytes);
    }
    if (stale > 0)
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Discarded " + std::to_string(stale) + " inbound event(s) from a previous connection",
                  std::nullopt});
}

std::string toString(IdentityStatus status) {
    switch (status) {
        case IdentityStatus::Unconfirmed: return "unconfirmed";
        case IdentityStatus::ConfirmedTb3: return "confirmed TB-3";
        case IdentityStatus::Rejected: return "not a TB-3";
    }
    return "unknown";
}

IdentityStatus Tb3Engine::identityStatus() const { return identityStatus_; }

bool Tb3Engine::writesAllowed() const {
    return transport_.isOpen() && identityStatus_ == IdentityStatus::ConfirmedTb3;
}

bool Tb3Engine::largeTransferActive() const {
    return connectionState_ == core::ConnectionState::Reading || pending_.has_value() || !readQueue_.empty()
        || !verifyDue_.empty() || tremoloReadDue_.has_value() || !patternReadQueue_.empty()
        || patternTransferStatus_.state == PatternTransferState::Writing
        || patternTransferStatus_.state == PatternTransferState::Verifying;
}

void Tb3Engine::clearPatternSession() {
    const auto revision = patternTransferStatus_.revision;
    patternReadQueue_.clear();
    for (auto& payload : patternReadPayloads_) payload.reset();
    observedPattern_.reset();
    patternVerifyFrames_ = {};
    patternTransferStatus_ = {};
    patternTransferStatus_.revision = revision;
}

bool Tb3Engine::requestPatternRead(int slot) {
    processInbound();
    if (slot < 1 || slot > 64 || !writesAllowed() || patternPlaybackActive_
        || connectionState_ != core::ConnectionState::Connected || largeTransferActive()) return false;
    clearPatternSession();
    patternTransferStatus_.state = PatternTransferState::Reading;
    patternTransferStatus_.slot = slot;
    patternTransferStatus_.generation = connectionGeneration_;
    patternTransferStatus_.message = "Lese aktuell gewählten TB-3-Pattern-Puffer; kein Schreibzugriff";
    ++patternTransferStatus_.revision;
    patternReadKind_ = RequestKind::PatternRead;
    for (std::size_t block = 0; block < pattern::patternBlockCount; ++block)
        patternReadQueue_.push_back(static_cast<pattern::PatternBlock>(block));
    const auto first = patternReadQueue_.front();
    patternReadQueue_.pop_front();
    return sendPatternRead(first, patternReadKind_);
}

bool Tb3Engine::sendPatternDump(const pattern::PrmDocument& document, int slot, bool confirmed) {
    processInbound();
    if (!confirmed || !writesAllowed() || patternPlaybackActive_
        || connectionState_ != core::ConnectionState::Connected || largeTransferActive()
        || patternTransferStatus_.state != PatternTransferState::ReadReady
        || patternTransferStatus_.slot != slot || patternTransferStatus_.generation != connectionGeneration_
        || !observedPattern_) return false;
    const auto frames = pattern::encodePatternDump(document);
    patternTransferStatus_.state = PatternTransferState::Writing;
    patternTransferStatus_.sentMessages = 0;
    patternTransferStatus_.totalMessages = frames.size();
    patternTransferStatus_.message = "Schreibe fünf bestätigte Pattern-Blöcke auf den aktuell gewählten Slot";
    ++patternTransferStatus_.revision;
    for (const auto& frame : frames) {
        if (!transport_.send(frame)) {
            failPatternTransfer("Pattern-DT1 konnte nicht vollständig übergeben werden; kein automatischer Retry oder Restore");
            return false;
        }
        ++patternTransferStatus_.sentMessages;
        noteOutput(frame, "Pattern DT1 " + protocol::hex(pattern::patternBlockAddress(static_cast<pattern::PatternBlock>(
                              patternTransferStatus_.sentMessages - 1)).bytes)
                              + " slot=" + std::to_string(slot));
    }
    return beginPatternVerification(document, slot);
}

bool Tb3Engine::writePatternStep(pattern::PatternBlock block, int stepIndex, int value, int slot, bool confirmed) {
    processInbound();
    if (!confirmed || !writesAllowed() || patternPlaybackActive_
        || connectionState_ != core::ConnectionState::Connected || largeTransferActive()
        || patternTransferStatus_.state != PatternTransferState::ReadReady
        || patternTransferStatus_.slot != slot || patternTransferStatus_.generation != connectionGeneration_
        || !observedPattern_) return false;
    const auto frame = pattern::encodePatternStepDt1(block, stepIndex, value);
    auto expected = *observedPattern_;
    auto& step = expected.steps[static_cast<std::size_t>(stepIndex)];
    switch (block) {
        case pattern::PatternBlock::Pitch: step.pitch = value; break;
        case pattern::PatternBlock::Slide: step.field2 = value; break;
        case pattern::PatternBlock::Gate: step.field3 = value; break;
        case pattern::PatternBlock::Accent: step.field4 = value; break;
        case pattern::PatternBlock::Settings: return false;
    }
    patternTransferStatus_.state = PatternTransferState::Writing;
    patternTransferStatus_.sentMessages = 0;
    patternTransferStatus_.totalMessages = 1;
    patternTransferStatus_.message = "Schreibe genau einen bestätigten Pattern-Step-Wert";
    ++patternTransferStatus_.revision;
    if (!transport_.send(frame)) {
        failPatternTransfer("Einzel-Pattern-DT1 konnte nicht übergeben werden; kein automatischer Retry");
        return false;
    }
    patternTransferStatus_.sentMessages = 1;
    noteOutput(frame, "Pattern single-step DT1 slot=" + std::to_string(slot)
                          + " step=" + std::to_string(stepIndex + 1) + " value=" + std::to_string(value));
    return beginPatternVerification(expected, slot);
}

bool Tb3Engine::beginPatternVerification(const pattern::PrmDocument& expected, int slot) {
    patternVerifyFrames_ = pattern::encodePatternDump(expected);
    for (auto& payload : patternReadPayloads_) payload.reset();
    patternReadQueue_.clear();
    for (std::size_t block = 0; block < pattern::patternBlockCount; ++block)
        patternReadQueue_.push_back(static_cast<pattern::PatternBlock>(block));
    patternReadKind_ = RequestKind::PatternVerify;
    patternTransferStatus_.state = PatternTransferState::Verifying;
    patternTransferStatus_.slot = slot;
    patternTransferStatus_.readBlocks = 0;
    patternTransferStatus_.message = "Prüfe Live-Rücklesung; Persistenz ist damit noch nicht bewiesen";
    ++patternTransferStatus_.revision;
    const auto first = patternReadQueue_.front();
    patternReadQueue_.pop_front();
    return sendPatternRead(first, patternReadKind_);
}

void Tb3Engine::failPatternTransfer(const std::string& reason) {
    pending_.reset();
    patternReadQueue_.clear();
    patternTransferStatus_.state = PatternTransferState::Failed;
    patternTransferStatus_.message = reason;
    ++patternTransferStatus_.revision;
    if (transport_.isOpen()) connectionState_ = core::ConnectionState::Connected;
    log_.add({core::Clock::now(), diagnostics::Direction::System, {}, reason, std::nullopt});
}

std::optional<std::string> Tb3Engine::beginPatternPlayback() {
    processInbound();
    if (!transport_.isOpen()) return std::string("keine MIDI-Verbindung");
    if (identityStatus_ != IdentityStatus::ConfirmedTb3)
        return "TB-3-Identity nicht bestÃ¤tigt (" + toString(identityStatus_) + ")";
    if (largeTransferActive()) return std::string("Patchtransfer lÃ¤uft (Send/Receive/Read all)");
    patternPlaybackActive_ = true;
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "Pattern playback started; Send and general reads are blocked until stop; single-write verify remains allowed", std::nullopt});
    return std::nullopt;
}

void Tb3Engine::endPatternPlayback() {
    if (!patternPlaybackActive_) return;
    patternPlaybackActive_ = false;
    log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "Pattern playback stopped", std::nullopt});
}

bool Tb3Engine::patternPlaybackActive() const { return patternPlaybackActive_; }
std::uint64_t Tb3Engine::patternMessagesRejected() const { return patternMessagesRejected_; }

bool Tb3Engine::sendPatternMessage(std::span<const std::uint8_t> message) {
    processInbound();
    const auto reject = [this] { ++patternMessagesRejected_; return false; };
    // Start requires an active session; Stop is also accepted as cleanup directly
    // after a one-pass player has ended its own session.
    if (message.size() == 1 && (message[0] == 0xfa || message[0] == 0xfc)) {
        if (!writesAllowed() || (message[0] == 0xfa && !patternPlaybackActive_)) return reject();
        if (!transport_.send(message)) return reject();
        noteOutput(message, message[0] == 0xfa ? "TB-3 Start (FA)" : "TB-3 Stop (FC)");
        return true;
    }
    // Otherwise exactly one 3-byte channel message; anything else (SysEx DT1/RQ1
    // to pattern memory included) never reaches the transport.
    if (message.size() != 3 || (message[1] & 0x80) != 0 || (message[2] & 0x80) != 0) return reject();
    const std::uint8_t status = message[0] & 0xf0;
    const bool noteOff = status == 0x80 || (status == 0x90 && message[2] == 0);
    const bool noteOn = status == 0x90 && message[2] != 0;
    const bool allOff = status == 0xb0 && (message[1] == 120 || message[1] == 123) && message[2] == 0;
    const bool articulation = status == 0xb0 && (message[1] == 102 || message[1] == 103);
    if (!noteOn && !noteOff && !allOff && !articulation) return reject();
    if (!writesAllowed()) return reject();
    if ((noteOn || articulation) && !patternPlaybackActive_) return reject();
    if (!transport_.send(message)) return reject();
    const auto channel = std::to_string((message[0] & 0x0f) + 1);
    noteOutput(message, noteOn ? "Pattern Note On ch" + channel + " " + std::to_string(message[1]) + " vel "
                                     + std::to_string(message[2])
                       : noteOff ? "Pattern Note Off ch" + channel + " " + std::to_string(message[1])
                       : articulation ? "Pattern " + std::string(message[1] == 102 ? "Slide" : "Accent")
                                            + " CC ch" + channel + " " + std::to_string(message[2])
                                 : (message[1] == 123 ? "All Notes Off ch" : "All Sound Off ch") + channel);
    return true;
}

std::size_t Tb3Engine::pendingInboundCount() const {
    std::lock_guard lock(inboxMutex_);
    return inbox_.size();
}

std::uint64_t Tb3Engine::droppedInboundCount() const {
    std::lock_guard lock(inboxMutex_);
    return droppedInbound_;
}

bool Tb3Engine::connect(const std::string& inputId, const std::string& outputId) {
    processInbound();
    if (transport_.isOpen()) transport_.close();
    connectionState_ = core::ConnectionState::Connecting;
    inputId_ = inputId;
    outputId_ = outputId;
    // Publish the new generation before the ports open so that every inbound
    // event of the new session carries it and nothing older can pass as current.
    advanceGeneration();
    // R2 F10/F11: a new session starts without device identity and without raw
    // or echo caches from an earlier session; they must be re-established.
    identityStatus_ = IdentityStatus::Unconfirmed;
    patternPlaybackActive_ = false; // I1: a new session never resumes a pattern
    logClockSummary();
    observedBlocks_.clear();
    tremoloReadDue_.reset();
    tremoloReadConfirmed_ = false;
    tremoloReadForBlock_ = false;
    tremoloReadTimedOut_ = false;
    if (pending_ && isEffectAssignmentRequest(pending_->kind)) pending_.reset();
    effectAssignment_ = {};
    effectAssignmentTarget_.reset();
    workingEffectAssignment_.reset();
    restoreEffectAssignment_.reset();
    clearPatternSession();
    recentDt1Writes_.clear();
    // R2 F10/R16: keep the interrupted working state as the comparison basis
    // for the first read of the new session (read-only diff, never resent).
    reconnectBaseline_.clear();
    for (const auto& [id, value] : state_.snapshot())
        if (value.workingValue && value.confidence != core::Confidence::Unknown) reconnectBaseline_.emplace(id, value);
    reconnectDiff_ = {};
    reconnectDiff_.generation = connectionGeneration_;
    reconnectDiff_.active = !reconnectBaseline_.empty();
    if (!transport_.open(inputId, outputId)) {
        connectionState_ = core::ConnectionState::Error;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "Failed to open MIDI ports", std::nullopt});
        return false;
    }
    connectionState_ = core::ConnectionState::Connected;
    const auto identity = protocol::encodeIdentityRequest();
    const auto requestId = nextRequestId_++;
    if (transport_.send(identity)) noteOutput(identity, "Identity request", requestId);
    startInitialRead();
    // Set after startInitialRead: a later manual read cycle ends the comparison.
    reconnectDiff_.collecting = reconnectDiff_.active && transport_.isOpen();
    return true;
}

bool Tb3Engine::reconnect() {
    reconnecting_ = true;
    const bool result = connect(inputId_, outputId_);
    reconnecting_ = false;
    return result;
}

const std::string& Tb3Engine::sessionInputId() const { return inputId_; }
const std::string& Tb3Engine::sessionOutputId() const { return outputId_; }
const ReconnectDiff& Tb3Engine::reconnectDiff() const { return reconnectDiff_; }

void Tb3Engine::dismissReconnectDiff() {
    reconnectDiff_.entries.clear();
    reconnectDiff_.active = false;
    reconnectDiff_.collecting = false;
    reconnectBaseline_.clear();
}

void Tb3Engine::disconnect() {
    processInbound();
    transport_.close();
    onDisconnect();
}

core::ConnectionState Tb3Engine::connectionState() const { return connectionState_; }
const TimingPolicy& Tb3Engine::timingPolicy() const { return policy_; }

void Tb3Engine::setTimingPolicy(TimingPolicy policy) {
    if (policy.requestTimeout.count() <= 0 || policy.requestSpacing.count() < 0 ||
        policy.verifyQuietWindow.count() < 0 || policy.readRetries < 0)
        throw std::invalid_argument("Invalid timing policy");
    policy_ = policy;
}

void Tb3Engine::startInitialRead() {
    processInbound();
    if (!transport_.isOpen()) return;
    if (patternPlaybackActive_) {
        // I1: no large read transfer while a pattern plays (Receive, "Read all").
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Read cycle blocked: pattern playback running (stop it first)", std::nullopt});
        return;
    }
    if (!patternReadQueue_.empty() || patternTransferStatus_.state == PatternTransferState::Writing
        || patternTransferStatus_.state == PatternTransferState::Verifying) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Read cycle blocked: direct pattern transfer running", std::nullopt});
        return;
    }
    // Let an outstanding reference RQ1 drain before issuing another read.
    // Demoting the observations below prevents its answer from supplying the new cycle.
    if (pending_ && pending_->kind != RequestKind::ReadTremoloLevel
        && !isEffectAssignmentRequest(pending_->kind))
        pending_.reset();
    invalidateEffectAssignment();
    readQueue_.clear();
    verifyDue_.clear();
    tremoloReadDue_.reset();
    tremoloReadForBlock_ = false;
    // A new read cycle: only answers to this cycle can complete it (R2 F05).
    readCycleValidBlocks_.clear();
    readCycleFailedBlocks_.clear();
    reconnectDiff_.collecting = false;
    state_.markReconnectReadStarted();
    for (const auto& block : registry_.blocks()) {
        if (block.protocol == core::ProtocolClass::Official)
            readQueue_.push_back({block.id, RequestKind::ReadBlock});
    }
    connectionState_ = core::ConnectionState::Reading;
    if (!pending_ && !readQueue_.empty()) {
        const auto [block, kind] = readQueue_.front();
        readQueue_.pop_front();
        sendRead(block, kind);
    }
}

void Tb3Engine::readBlock(protocol::BlockId block, RequestKind kind) {
    processInbound();
    if (!transport_.isOpen()) return;
    if (patternPlaybackActive_ && kind != RequestKind::VerifyBlock) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Read blocked: pattern playback running (stop it first)", std::nullopt});
        return;
    }
    if (!patternReadQueue_.empty() || patternTransferStatus_.state == PatternTransferState::Writing
        || patternTransferStatus_.state == PatternTransferState::Verifying) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Read blocked: direct pattern transfer running", std::nullopt});
        return;
    }
    if (!blockEnabled(registry_.block(block))) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Read blocked by Extended Layer capability gate: " + protocol::toString(block),
                  std::nullopt});
        return;
    }
    if (pending_) {
        readQueue_.push_back({block, kind});
    } else {
        sendRead(block, kind);
    }
}

bool Tb3Engine::canReadEffectAssignment() const {
    return writesAllowed() && connectionState_ == core::ConnectionState::Connected
        && !patternPlaybackActive_ && !largeTransferActive()
        && effectAssignment_.status != EffectAssignmentStatus::TimedOut;
}

bool Tb3Engine::requestEffectAssignment() {
    processInbound();
    if (!canReadEffectAssignment()) return false;
    return sendEffectAssignmentRead(RequestKind::ReadEffectAssignment);
}

bool Tb3Engine::canWriteEffectAssignment() const {
    return canReadEffectAssignment() && effectAssignment_.status == EffectAssignmentStatus::Observed
        && protocol::effectAssignmentTargetName(effectAssignment_.parameterId) != nullptr;
}

bool Tb3Engine::requestEffectAssignmentWrite(std::uint8_t target) {
    processInbound();
    if (!canWriteEffectAssignment() || !protocol::effectAssignmentTargetName(target)
        || target == effectAssignment_.parameterId) return false;
    effectAssignmentTarget_ = target;
    return sendEffectAssignmentRead(RequestKind::CheckEffectAssignment);
}

void Tb3Engine::cancelUnsentEffectAssignmentWrite() {
    if (effectAssignment_.status == EffectAssignmentStatus::Checking)
        invalidateEffectAssignment();
}

bool Tb3Engine::sendEffectAssignmentRead(RequestKind kind) {
    const bool verifying = kind == RequestKind::VerifyEffectAssignment;
    const auto address = verifying ? effectAssignmentBlock : effectAssignmentAddress;
    const auto size = verifying ? effectAssignmentBlockSize : effectAssignmentSize;
    const auto frame = protocol::encodeRq1(protocol::defaultDeviceId, address, size);
    const auto now = std::chrono::steady_clock::now();
    const PendingRequest request {nextRequestId_++, kind, std::nullopt, address, size, now, now + policy_.requestTimeout, 0};
    if (!transport_.send(frame)) {
        effectAssignment_ = {EffectAssignmentStatus::Failed};
        effectAssignmentTarget_.reset();
        log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "EFFECT assignment RQ1 could not be sent", request.id});
        return false;
    }
    pending_ = request;
    if (verifying) effectAssignment_.status = EffectAssignmentStatus::Verifying;
    else if (kind == RequestKind::CheckEffectAssignment) effectAssignment_.status = EffectAssignmentStatus::Checking;
    else effectAssignment_.status = EffectAssignmentStatus::Reading;
    noteOutput(frame, "RQ1 EFFECT knob assignment " + address.hex(), request.id);
    return true;
}

void Tb3Engine::invalidateEffectAssignment() {
    // Keep the timeout lock until reconnect. DT1 carries no request ID.
    if (effectAssignment_.status != EffectAssignmentStatus::TimedOut)
        effectAssignment_ = {};
    effectAssignmentTarget_.reset();
    workingEffectAssignment_.reset();
    restoreEffectAssignment_.reset();
}

bool Tb3Engine::userSet(const core::ParameterId& id, int value, core::ValueSource source) {
    processInbound();
    const auto& parameter = registry_.byId(id);
    parameter.requireValue(value);
    // R2 F12: a dynamic EFX slot is validated against the selected type before
    // any state change, also when the write itself is blocked (no identity):
    // an unknown type or unused slot never becomes a pending intent.
    if (parameter.block && (*parameter.block == protocol::BlockId::Efx1 || *parameter.block == protocol::BlockId::Efx2))
        checkEffectSlot(parameter, value,
                        state_.get(*parameter.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type").workingValue);
    if (!canUserSet(id)) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Outbound parameter write blocked by capability: " + id
                      + " (including Extended Layer gate)",
                  std::nullopt});
        return false;
    }
    if (!transport_.isOpen() || !writesAllowed()) {
        const auto provenance = source == core::ValueSource::Host
            ? core::ValueProvenance::Host
            : (parameter.liveEndpoint ? core::ValueProvenance::EditorCc
                                      : core::ValueProvenance::EditorDt1);
        state_.setIntended(id, value, source, false,
                           provenance);
        if (transport_.isOpen())
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      "Write blocked: TB-3 identity not confirmed (" + toString(identityStatus_)
                          + "); value kept as pending intent for " + id,
                      std::nullopt});
        return false;
    }
    return sendParameter(parameter, value, source);
}

bool Tb3Engine::canUserSet(const core::ParameterId& id) const {
    const auto& parameter = registry_.byId(id);
    if (id == "effect" && pending_ && (pending_->kind == RequestKind::CheckEffectAssignment
                                       || pending_->kind == RequestKind::VerifyEffectAssignment))
        return false;
    if (parameter.protocol != core::ProtocolClass::Official
        && registry_.presentation(parameter, extendedLayerEnabled_) != core::CapabilityPresentation::Normal)
        return false;
    if (!parameter.liveEndpoint && parameter.write == protocol::WriteCapability::Unsupported)
        return false;
    return !parameter.liveEndpoint
        || parameter.liveEndpoint->hostToDevice == core::CapabilityStatus::Available;
}

bool Tb3Engine::resendIntended(const core::ParameterId& id) {
    const auto current = state_.get(id);
    if (!current.intendedValue) return false;
    return userSet(id, *current.intendedValue, core::ValueSource::Application);
}

void Tb3Engine::loadPreset(const library::Patch& patch) {
    processInbound();
    // R2 F09: validate first, then apply. A failed load changes nothing.
    if (const auto problem = preflightPatch(patch)) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Preset load rejected; no value changed: " + *problem, std::nullopt});
        throw std::invalid_argument("Preset rejected: " + *problem);
    }
    receivedWithout_.clear();
    std::vector<std::pair<core::ParameterId, int>> values;
    for (const auto& [id, value] : patch.deviceData.officialValues) {
        if (!state_.contains(id)) continue;
        if (registry_.byId(id).protocol != core::ProtocolClass::Official) continue;
        values.emplace_back(id, value);
    }
    for (const auto& [id, value] : patch.deviceData.performanceSnapshot) {
        if (!state_.contains(id)) continue;
        if (registry_.byId(id).protocol != core::ProtocolClass::Official) continue;
        values.emplace_back(id, value);
    }
    if (extendedLayerEnabled_ && patch.extended
        && patch.extended->protocolVersion == library::extendedProtocolVersion) {
        for (const auto& [id, value] : patch.extended->values) {
            if (!state_.contains(id)) continue;
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol == core::ProtocolClass::Official
                || registry_.presentation(parameter, true) != core::CapabilityPresentation::Normal)
                continue;
            values.emplace_back(id, value);
        }
    }
    for (const auto& [id, value] : values) state_.setFromPreset(id, value);
    // Older presets carry no assignment: nothing is intended and Send never touches the device target.
    workingEffectAssignment_ = patch.deviceData.effectAssignment;
    // AC5/R08 (decision A): the load is the new comparison basis for every
    // parameter. Values outside the patch keep their working value (nothing is
    // invented) but are neither referenced nor dirty: no foreign dirty rest.
    std::set<core::ParameterId> loaded;
    for (const auto& entry : values) loaded.insert(entry.first);
    std::size_t outside = 0;
    for (const auto& [id, _] : state_.snapshot()) {
        if (loaded.contains(id)) continue;
        state_.markOutsideReference(id);
        ++outside;
    }
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "Preset loaded locally; zero MIDI writes"
                  + (outside ? "; " + std::to_string(outside) + " value(s) not in the patch kept, unreferenced"
                             : std::string()),
              std::nullopt});
}

std::size_t Tb3Engine::restoreRecovery(const library::RecoverySnapshot& snapshot) {
    processInbound();
    struct Entry { core::ParameterId id; library::RecoveredParameter value; };
    std::vector<Entry> entries;
    std::size_t skipped = 0;
    try {
        if (snapshot.version != library::recoverySchemaVersion)
            throw std::invalid_argument("unsupported recovery schema version");
        const auto workingOf = [&](const char* id) -> std::optional<int> {
            if (const auto it = snapshot.parameters.find(id); it != snapshot.parameters.end()) return it->second.working;
            return std::nullopt;
        };
        for (const auto& [id, value] : snapshot.parameters) {
            if (!state_.contains(id)) { ++skipped; continue; }
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol != core::ProtocolClass::Official
                && !(snapshot.extendedLayerEnabled
                     && registry_.presentation(parameter, true) == core::CapabilityPresentation::Normal)) {
                ++skipped;
                continue;
            }
            parameter.requireValue(value.working);
            if (value.intended) parameter.requireValue(*value.intended);
            if (value.reference) parameter.requireValue(*value.reference);
            if (value.pending && !value.intended) throw std::invalid_argument(id + " is pending without an intended value");
            // Dynamic EFX slots: only checked where the recovered type gives the slot a meaning.
            if (parameter.block && (*parameter.block == protocol::BlockId::Efx1 || *parameter.block == protocol::BlockId::Efx2)
                && id.find("-parameter-") != std::string::npos) {
                const auto type = workingOf(*parameter.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type");
                if (type && registry_.effectMeaning(*parameter.block, *type, std::stoi(id.substr(id.find("-parameter-") + 11))))
                    checkEffectSlot(parameter, value.working, type);
            }
            entries.push_back({id, value});
        }
    } catch (const std::exception& error) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  std::string("Recovery rejected; no value changed: ") + error.what(), std::nullopt});
        throw std::invalid_argument(std::string("Recovery rejected: ") + error.what());
    }
    for (const auto& entry : entries)
        state_.restoreRecovered(entry.id, entry.value.working, entry.value.intended, entry.value.reference,
                                entry.value.pending, core::Clock::now(), entry.value.outsideReference,
                                entry.value.dirty);
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "Recovery restored locally: " + std::to_string(entries.size()) + " value(s) unconfirmed"
                  + (skipped ? ", " + std::to_string(skipped) + " skipped" : std::string()) + "; zero MIDI writes",
              std::nullopt});
    return entries.size();
}

void Tb3Engine::adoptObservedEffectAssignment() {
    workingEffectAssignment_.reset();
    if (effectAssignment_.status == EffectAssignmentStatus::Observed) workingEffectAssignment_ = effectAssignment_.parameterId;
}

bool Tb3Engine::requestReceiveControllers() {
    processInbound();
    receiveControllerValues_.clear();
    receiveControllerStatus_ = ReceiveControllerStatus::Failed;
    if (!transport_.isOpen() || !writesAllowed() || pending_ || patternPlaybackActive_) return false;
    return sendReceiveControllerRead(receiveVcfView, receiveVcfViewSize);
}

bool Tb3Engine::sendReceiveControllerRead(const protocol::Address& address, std::uint32_t size) {
    const auto frame = protocol::encodeRq1(protocol::defaultDeviceId, address, size);
    const auto now = std::chrono::steady_clock::now();
    const PendingRequest request {nextRequestId_++, RequestKind::ReadReceiveControllers, std::nullopt, address, size,
                                  now, now + policy_.requestTimeout, 0};
    if (!transport_.send(frame)) {
        receiveControllerStatus_ = ReceiveControllerStatus::Failed;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "Receive controller RQ1 could not be sent", request.id});
        return false;
    }
    pending_ = request;
    receiveControllerStatus_ = ReceiveControllerStatus::Reading;
    noteOutput(frame, "RQ1 Receive controllers " + address.hex(), request.id);
    return true;
}

void Tb3Engine::applyReceiveControllers(const protocol::Address& address, const std::vector<std::uint8_t>& data,
                                        std::uint64_t requestId) {
    const auto pair = [&](std::size_t offset) -> std::optional<int> {
        if (offset + 1 >= data.size() || data[offset] > 15 || data[offset + 1] > 15) return std::nullopt;
        return (data[offset] << 4 | data[offset + 1]) / 2;
    };
    const auto fail = [&](const std::string& what) {
        receiveControllerValues_.clear();
        receiveControllerStatus_ = ReceiveControllerStatus::Failed;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "Receive controllers: " + what, requestId});
    };
    if (address == receiveVcfView) {
        const auto cutoff = pair(0), resonance = pair(2), envModX = pair(4);
        if (!cutoff || !resonance || !envModX) return fail("invalid VCF view nibbles");
        receiveControllerValues_ = {{"cutoff", *cutoff}, {"resonance", *resonance}, {"env-mod-x", *envModX}};
        if (!sendReceiveControllerRead(effectAssignmentBlock, effectAssignmentBlockSize)) fail("assign view RQ1 not sent");
        return;
    }
    const auto accent = pair(receiveAccentOffset);
    if (!accent) return fail("invalid Accent nibbles");
    receiveControllerValues_["accent"] = *accent;
    receiveControllerStatus_ = ReceiveControllerStatus::Read;
    std::string text = "Receive controllers read from the active sound:";
    for (const auto& [id, value] : receiveControllerValues_) text += " " + id + "=" + std::to_string(value);
    log_.add({core::Clock::now(), diagnostics::Direction::System, {}, text, requestId});
}

void Tb3Engine::adoptReceivedControllers() {
    processInbound();
    receivedWithout_.clear();
    const bool read = receiveControllerStatus_ == ReceiveControllerStatus::Read;
    for (const auto& parameter : registry_.all()) {
        if (!parameter.cc || !state_.contains(parameter.id) || protocol::deviceOutputOnly(parameter)) continue;
        const auto value = receiveControllerValues_.find(parameter.id);
        if (read && value != receiveControllerValues_.end())
            state_.observe(parameter.id, value->second, core::ValueProvenance::DeviceDt1, core::ObservationScope::Stored);
        else
            receivedWithout_.insert(parameter.id);
    }
    receivedAt_ = core::Clock::now();
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "Receive: " + std::to_string(receivedWithout_.size())
                  + " controller value(s) not readable from the active sound are not part of the received sound"
                  + (read ? std::string() : std::string(" (controller read failed)")),
              std::nullopt});
}

void Tb3Engine::dropUnreceivedControllers(library::Patch& patch) const {
    for (const auto& id : receivedWithout_) {
        if (!state_.contains(id) || state_.get(id).lastChangedAt > receivedAt_) continue;
        if (patch.deviceData.performanceSnapshot.erase(id) > 0) patch.completeness = library::Completeness::Partial;
    }
}

void Tb3Engine::adoptSavedReference(const library::Patch& patch) {
    processInbound();
    const auto adopt = [&](const std::map<core::ParameterId, int>& values) {
        for (const auto& [id, value] : values)
            if (state_.contains(id)) state_.adoptReference(id, value);
    };
    adopt(patch.deviceData.officialValues);
    adopt(patch.deviceData.performanceSnapshot);
    if (patch.extended) adopt(patch.extended->values);
}

library::Patch Tb3Engine::captureCurrentPatch(std::string id, std::string name) const {
    auto patch = library::capturePatch(id, name, state_, registry_, extendedLayerEnabled_);
    for (const auto& [blockId, original] : observedBlocks_) {
        auto data = original;
        const auto& block = registry_.block(blockId);
        if (block.protocol != core::ProtocolClass::Official) continue;
        for (const auto* parameter : registry_.parametersIn(blockId)) {
            const auto current = state_.get(parameter->id).workingValue;
            if (!current) continue;
            const auto encoded = parameter->encodeValue(*current);
            const auto offset = parameter->address->linear() - block.start.linear();
            std::copy(encoded.begin(), encoded.end(), data.begin() + offset);
        }
        patch.deviceData.rawBlocks[blockId] = std::move(data);
        patch.deviceData.includedBlocks.insert(blockId);
    }
    // EFFECT target: the loaded intent wins, otherwise a target read from the active sound.
    if (workingEffectAssignment_) patch.deviceData.effectAssignment = workingEffectAssignment_;
    else if (effectAssignment_.status == EffectAssignmentStatus::Observed)
        patch.deviceData.effectAssignment = effectAssignment_.parameterId;
    dropUnreceivedControllers(patch);
    return patch;
}

SendProgress Tb3Engine::sendToDevice(const library::Patch& patch) {
    processInbound();
    sendProgress_ = {};
    if (!patchSendReleased_) {
        // Locked before anything else, also before the transport check.
        sendProgress_.incomplete = true;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Send blocked before first write: whole-patch send is not released in this build", std::nullopt});
        return sendProgress_;
    }
    if (!transport_.isOpen()) {
        sendProgress_.incomplete = true;
        return sendProgress_;
    }
    if (patternPlaybackActive_) {
        // I1: no large patch transfer while a pattern plays: zero writes.
        sendProgress_.incomplete = true;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Send blocked before first write: pattern playback running (stop it first)", std::nullopt});
        return sendProgress_;
    }
    if (!writesAllowed()) {
        // Preflight before the first write: zero writes, transfer not started.
        sendProgress_.incomplete = true;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Send blocked before first write: TB-3 identity not confirmed (" + toString(identityStatus_) + ")",
                  std::nullopt});
        return sendProgress_;
    }
    if (const auto problem = preflightPatch(patch)) {
        // R2 F04 / Astra 5.1: an invalid patch is rejected before the first write:
        // zero writes, no state change, "send not started".
        sendProgress_.incomplete = true;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Send rejected before first write (preflight): " + *problem, std::nullopt});
        return sendProgress_;
    }

    std::set<core::ParameterId> covered;
    for (const auto& [blockId, _] : patch.deviceData.rawBlocks)
        if (registry_.block(blockId).protocol == core::ProtocolClass::Official)
            ++sendProgress_.totalMessages;
    // UX-001 hardware acceptance 12.12.2026: presets saved while the TB-3 sequencer ran carry its
    // Pattern Slide/Accent output. The device does not accept these values; they are not sent and
    // not counted, instead of ending the transfer after the first of them.
    const auto sendablePerformance = [&](const core::ParameterId& id) {
        return state_.contains(id) && registry_.byId(id).protocol == core::ProtocolClass::Official
            && !protocol::deviceOutputOnly(registry_.byId(id)) && protocol::presetTransfersByCc(id);
    };
    for (const auto& [id, _] : patch.deviceData.performanceSnapshot) {
        if (sendablePerformance(id)) ++sendProgress_.totalMessages;
        else if (state_.contains(id) && protocol::deviceOutputOnly(registry_.byId(id)))
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      "Preset send: " + id + " is TB-3 sequencer output, not a sound setting; not sent", std::nullopt});
        else if (state_.contains(id))
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      "Preset send: " + id + " not sent as CC (it overwrites an official block byte or has no "
                      "verified target in the sound buffer)", std::nullopt});
    }
    // G2 3.4: a logical value for an EFX slot the patch's type does not use is a
    // leftover byte. It is never written as a single value; inside a raw block it
    // travels with the block as before.
    const auto leftoverSlot = [&](const protocol::ParameterDefinition& p) {
        if (!p.block || (*p.block != protocol::BlockId::Efx1 && *p.block != protocol::BlockId::Efx2)) return false;
        const char* typeId = *p.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type";
        std::optional<int> type;
        if (const auto it = patch.deviceData.officialValues.find(typeId); it != patch.deviceData.officialValues.end())
            type = it->second;
        else if (state_.contains(typeId))
            type = state_.get(typeId).workingValue;
        return type && unusedEffectSlot(p, *type);
    };
    for (const auto& [id, _] : patch.deviceData.officialValues) {
        if (!state_.contains(id)) continue;
        const auto& p = registry_.byId(id);
        if (p.protocol != core::ProtocolClass::Official) continue;
        if (p.block && patch.deviceData.rawBlocks.contains(*p.block)) continue;
        if (leftoverSlot(p)) continue;
        ++sendProgress_.totalMessages;
    }
    if (extendedLayerEnabled_ && patch.extended) {
        for (const auto& [id, _] : patch.extended->values) {
            if (!state_.contains(id)) continue;
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol != core::ProtocolClass::Official
                && registry_.presentation(parameter, true) == core::CapabilityPresentation::Normal
                && canUserSet(id))
                ++sendProgress_.totalMessages;
        }
    }

    connectionState_ = core::ConnectionState::Sending;
    for (const auto& [blockId, data] : patch.deviceData.rawBlocks) {
        const auto& block = registry_.block(blockId);
        if (block.protocol != core::ProtocolClass::Official) continue;
        if (data.size() != block.size) throw std::invalid_argument("Patch raw block has wrong length");
        const auto frame = protocol::encodeDt1(protocol::defaultDeviceId, block.start, data);
        if (!transport_.send(frame)) { sendProgress_.incomplete = true; break; }
        noteOutput(frame, "DT1 block " + protocol::toString(blockId));
        ++sendProgress_.sentMessages;
        sendProgress_.sentBlocks.insert(blockId);
        sendProgress_.sentBlockData[blockId] = data;
        for (const auto* parameter : registry_.parametersIn(blockId)) {
            const auto offset = parameter->address->linear() - block.start.linear();
            if (offset + parameter->byteLength() > data.size()) continue;
            try {
                const int value = parameter->decodeValue(std::span(data).subspan(offset, parameter->byteLength()));
                state_.markWriteSent(parameter->id, value, core::ValueSource::Preset,
                                     core::ValueProvenance::EditorDt1);
                recentDt1Writes_[parameter->id] = value;
                covered.insert(parameter->id);
            } catch (const std::exception&) {}
        }
    }

    if (!sendProgress_.incomplete) {
        std::vector<std::pair<const protocol::ParameterDefinition*, int>> ordered;
        for (const auto& [id, value] : patch.deviceData.officialValues) {
            if (!state_.contains(id)) continue;
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol != core::ProtocolClass::Official || covered.contains(id)) continue;
            if (leftoverSlot(parameter)) {
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Preset send: " + id + " is unused for the patch's effect type; not sent", std::nullopt});
                continue;
            }
            ordered.push_back({&parameter, value});
        }
        std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
            const bool aType = a.first->id == "efx1-type" || a.first->id == "efx2-type";
            const bool bType = b.first->id == "efx1-type" || b.first->id == "efx2-type";
            return aType && !bType;
        });
        for (const auto& [parameter, value] : ordered) {
            try {
                if (sendParameter(*parameter, value, core::ValueSource::Preset)) {
                    ++sendProgress_.sentMessages;
                    continue;
                }
            } catch (const std::exception& error) {
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Preset send rejected for " + parameter->id + ": " + error.what(), std::nullopt});
            }
            {
                sendProgress_.incomplete = true;
                break;
            }
        }
    }

    if (!sendProgress_.incomplete && extendedLayerEnabled_ && patch.extended) {
        for (const auto& [id, value] : patch.extended->values) {
            if (!state_.contains(id)) continue;
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol == core::ProtocolClass::Official
                || registry_.presentation(parameter, true) != core::CapabilityPresentation::Normal
                || !canUserSet(id))
                continue;
            try {
                if (sendParameter(parameter, value, core::ValueSource::Preset)) {
                    ++sendProgress_.sentMessages;
                    continue;
                }
            } catch (const std::exception& error) {
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Extended preset send rejected for " + id + ": " + error.what(),
                          std::nullopt});
            }
            sendProgress_.incomplete = true;
            break;
        }
    }

    if (!sendProgress_.incomplete) {
        for (const auto& [id, value] : patch.deviceData.performanceSnapshot) {
            if (!sendablePerformance(id)) continue;
            try {
                if (sendParameter(registry_.byId(id), value, core::ValueSource::Preset)) {
                    ++sendProgress_.sentMessages;
                    continue;
                }
            } catch (const std::exception& error) {
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Performance send rejected for " + id + ": " + error.what(), std::nullopt});
            }
            {
                sendProgress_.incomplete = true;
                break;
            }
        }
    }

    sendProgress_.complete = !sendProgress_.incomplete;
    restoreEffectAssignment_.reset();
    if (sendProgress_.complete && patch.deviceData.effectAssignment) {
        const auto target = *patch.deviceData.effectAssignment;
        if (protocol::effectAssignmentTargetName(target)) {
            restoreEffectAssignment_ = target;
            // The target counts as confirmed only after a fresh read in this transfer: an earlier
            // observation may belong to another sound selected on the device since then.
            if (effectAssignment_.status != EffectAssignmentStatus::TimedOut) {
                effectAssignment_ = {};
                effectAssignmentTarget_.reset();
            }
        } else {
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      "Preset EFFECT target is not a verified ID; device assignment left unchanged", std::nullopt});
        }
    }
    connectionState_ = transport_.isOpen() ? core::ConnectionState::Connected : core::ConnectionState::Disconnected;
    if (sendProgress_.complete) {
        for (const auto block : sendProgress_.sentBlocks) readBlock(block, RequestKind::VerifyBlock);
    }
    return sendProgress_;
}

library::Patch Tb3Engine::receiveAsPatch(std::string name) const {
    auto patch = library::capturePatch("received", name, state_, registry_, extendedLayerEnabled_);
    for (const auto& [id, data] : observedBlocks_) {
        if (registry_.block(id).protocol != core::ProtocolClass::Official) continue;
        auto stored = data;
        // Keep the patch's logical and raw representations consistent. The cache
        // itself retains the exact official block for bytewise Send verification.
        if (id == protocol::BlockId::Efx1 && stored.front() == tremoloType) {
            const auto level = patch.deviceData.officialValues.find(tremoloLevelId);
            if (level != patch.deviceData.officialValues.end()) {
                const auto& parameter = registry_.byId(tremoloLevelId);
                const auto bytes = parameter.encodeValue(level->second);
                const auto offset = parameter.address->linear() - registry_.block(id).start.linear();
                std::copy(bytes.begin(), bytes.end(), stored.begin() + offset);
            }
        }
        patch.deviceData.rawBlocks[id] = std::move(stored);
        patch.deviceData.includedBlocks.insert(id);
    }
    if (effectAssignment_.status == EffectAssignmentStatus::Observed)
        patch.deviceData.effectAssignment = effectAssignment_.parameterId;
    dropUnreceivedControllers(patch);
    patch.completeness = library::Completeness::Partial;
    patch.metadata.origin = "Received from device; performance values may be unreadable";
    return patch;
}

void Tb3Engine::tick(std::chrono::steady_clock::time_point now) {
    processInbound();
    advanceRequests(now);
}

void Tb3Engine::advanceRequests(std::chrono::steady_clock::time_point now) {
    if (!transport_.isOpen()) return;
    if (pending_ && now >= pending_->deadline) {
        const auto expired = *pending_;
        pending_.reset();
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Timeout request=" + std::to_string(expired.id) + " address=" + expired.address.hex(), expired.id});
        if (expired.kind == RequestKind::ReadReceiveControllers) {
            receiveControllerValues_.clear();
            receiveControllerStatus_ = ReceiveControllerStatus::Failed;
        }
        else if (expired.kind == RequestKind::ReadTremoloLevel)
            expireTremoloLevelRead(expired);
        else if (isEffectAssignmentRequest(expired.kind)) {
            effectAssignment_ = {EffectAssignmentStatus::TimedOut};
            effectAssignmentTarget_.reset();
        }
        else if (!expired.supersededByWrite && failRequest(expired, "timeout"))
            return;
    }

    if (!pending_ && !readQueue_.empty()) {
        const auto [block, kind] = readQueue_.front();
        readQueue_.pop_front();
        sendRead(block, kind);
        return;
    }

    if (!pending_ && !patternReadQueue_.empty()) {
        const auto block = patternReadQueue_.front();
        patternReadQueue_.pop_front();
        sendPatternRead(block, patternReadKind_);
        return;
    }

    if (!pending_) {
        const auto it = std::find_if(verifyDue_.begin(), verifyDue_.end(), [&](const auto& pair) { return now >= pair.second; });
        if (it != verifyDue_.end()) {
            const auto block = it->first;
            verifyDue_.erase(it);
            sendRead(block, RequestKind::VerifyBlock);
            return;
        }
    }

    if (!pending_ && tremoloReadDue_ && now >= *tremoloReadDue_) {
        tremoloReadDue_.reset();
        if (sendTremoloLevelRead()) return;
    }

    if (restoreEffectAssignment_) advanceEffectAssignmentRestore();
    if (!pending_ && readQueue_.empty() && !tremoloReadDue_) reconnectDiff_.collecting = false;
    if (!pending_ && readQueue_.empty() && verifyDue_.empty() && !tremoloReadDue_
        && connectionState_ == core::ConnectionState::Reading)
        connectionState_ = core::ConnectionState::Connected;
}

// Preset restore of the EFFECT target after a completed Send. It only chains the
// confirmed paths: read the active target, then the verified write (which re-reads
// first and refuses to write on any disagreement). It never writes on its own.
void Tb3Engine::advanceEffectAssignmentRestore() {
    const auto drop = [&](const std::string& reason) {
        restoreEffectAssignment_.reset();
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Preset EFFECT target not restored: " + reason, std::nullopt});
    };
    if (pending_ || !readQueue_.empty() || !verifyDue_.empty() || tremoloReadDue_) return;
    if (connectionState_ != core::ConnectionState::Connected) return;
    if (!canReadEffectAssignment()) return drop("device not ready");
    const auto target = *restoreEffectAssignment_;
    switch (effectAssignment_.status) {
        case EffectAssignmentStatus::NotRead:
            if (!requestEffectAssignment()) drop("read could not be sent");
            return;
        case EffectAssignmentStatus::Reading:
        case EffectAssignmentStatus::Checking:
        case EffectAssignmentStatus::Verifying:
            return;
        case EffectAssignmentStatus::Observed:
            if (effectAssignment_.parameterId == target) {
                restoreEffectAssignment_.reset();
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Preset EFFECT target already assigned (read after the transfer): "
                              + effectTargetHex(target), std::nullopt});
                return;
            }
            restoreEffectAssignment_.reset();
            if (!requestEffectAssignmentWrite(target))
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Preset EFFECT target not restored: current target unknown or write blocked", std::nullopt});
            return;
        case EffectAssignmentStatus::Mismatch:
        case EffectAssignmentStatus::Failed:
        case EffectAssignmentStatus::TimedOut:
            return drop("assignment unconfirmed");
    }
}

std::optional<PendingRequest> Tb3Engine::pendingRequest() const { return pending_; }
SendProgress Tb3Engine::sendProgress() const { return sendProgress_; }

std::string Tb3Engine::syncSummary() const {
    if (!transport_.isOpen()) return "Nicht verbunden";
    if (connectionState_ == core::ConnectionState::Error || sendProgress_.incomplete) return "Übertragung fehlgeschlagen";
    // R2 F06: "Synchron" is derived from confidence, not from the absence of
    // running requests. Every visible value that the device can report back must
    // currently be OBSERVED; Assumed/Written readable values are unconfirmed.
    std::size_t unknown = 0;
    std::size_t unconfirmedReadable = 0;
    bool conflict = false;
    for (const auto& parameter : registry_.all()) {
        if (registry_.presentation(parameter, extendedLayerEnabled_)
            == core::CapabilityPresentation::Hidden)
            continue;
        const auto current = state_.get(parameter.id);
        if (current.conflict) conflict = true;
        if (current.confidence == core::Confidence::Unknown) {
            ++unknown;
            continue;
        }
        const bool readable = parameter.read == protocol::ReadCapability::Supported && parameter.block
            && blockEnabled(registry_.block(*parameter.block));
        if (readable && current.confidence != core::Confidence::Observed) ++unconfirmedReadable;
    }
    if (conflict) return "Abweichung erkannt";
    if (connectionState_ == core::ConnectionState::Reading) return "Lese Gerät…";
    if (connectionState_ == core::ConnectionState::Sending) return "Sende…";
    if (!sendProgress_.verifyFailedBlocks.empty())
        return "Verifikation fehlgeschlagen (" + std::to_string(sendProgress_.verifyFailedBlocks.size())
            + " Block/Blöcke unbestätigt)";
    if (!readCycleFailedBlocks_.empty())
        return "Lesen fehlgeschlagen (" + std::to_string(readCycleFailedBlocks_.size()) + " Block/Blöcke)";
    if (unknown > 0) return "Teilweise bekannt (" + std::to_string(unknown) + " unbekannt)";
    if (unconfirmedReadable > 0) return "Unbestätigt (" + std::to_string(unconfirmedReadable) + " nicht verifiziert)";
    return "Synchron";
}

const protocol::ParameterRegistry& Tb3Engine::registry() const { return registry_; }
const protocol::PresentationSchema& Tb3Engine::presentation() const { return presentation_; }
std::uint64_t Tb3Engine::connectionGeneration() const { return connectionGeneration_; }

void Tb3Engine::setExtendedLayerEnabled(bool enabled) {
    processInbound();
    if (extendedLayerEnabled_ == enabled) return;
    extendedLayerEnabled_ = enabled;
    if (!enabled) {
        std::erase_if(readQueue_, [this](const auto& queued) {
            return registry_.block(queued.first).protocol != core::ProtocolClass::Official;
        });
        std::erase_if(verifyDue_, [this](const auto& queued) {
            return registry_.block(queued.first).protocol != core::ProtocolClass::Official;
        });
        if (pending_ && pending_->block
            && registry_.block(*pending_->block).protocol != core::ProtocolClass::Official)
            pending_.reset();
        std::erase_if(recentDt1Writes_, [this](const auto& write) {
            return registry_.byId(write.first).protocol != core::ProtocolClass::Official;
        });
    }
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              std::string("Extended Layer ") + (enabled ? "enabled; no automatic hardware action"
                                                        : "disabled; RE reads, writes and patch application blocked"),
              std::nullopt});
}

bool Tb3Engine::extendedLayerEnabled() const { return extendedLayerEnabled_; }

core::CapabilityPresentation Tb3Engine::parameterPresentation(const core::ParameterId& id) const {
    return registry_.presentation(registry_.byId(id), extendedLayerEnabled_);
}

void Tb3Engine::onMessage(std::span<const std::uint8_t> bytes) {
    const auto routed = protocol::routeMidiMessage(bytes);
    if (routed.kind == protocol::MidiMessageKind::Clock) {
        // A running TB-3 sends F8 continuously (24 per quarter note). Logging every tick
        // flooded the monitor and evicted real diagnostics from the bounded session log,
        // so only the first tick of a connection is logged and the rest are counted.
        if (midiClockCount_++ == 0)
            noteInput(bytes, "MIDI Clock receiving; further F8 ticks are counted, not logged individually");
        return;
    }
    if (routed.kind == protocol::MidiMessageKind::Realtime) {
        noteInput(bytes, "MIDI Realtime");
        return;
    }
    if (routed.kind == protocol::MidiMessageKind::ProgramChange) {
        invalidateEffectAssignment();
        noteInput(bytes, "Program Change; EFFECT assignment must be read for the active sound");
        return;
    }
    if (routed.kind == protocol::MidiMessageKind::ControlChange) {
        const auto* parameter = registry_.byLiveCc(routed.channel, routed.number);
        if (!parameter) {
            noteInput(bytes, "Diagnostic CC channel=" + std::to_string(routed.channel)
                             + " controller=" + std::to_string(routed.number)
                             + " value=" + std::to_string(routed.value));
            return;
        }
        if (registry_.presentation(*parameter, extendedLayerEnabled_)
            == core::CapabilityPresentation::Hidden) {
            noteInput(bytes, "RE CC ignored while Extended Layer is disabled or unavailable");
            return;
        }
        // Hardware evidence shows no loopback echo. Any received matching CC is
        // therefore a real device message, but not necessarily a manual gesture.
        state_.observe(parameter->id, routed.value, core::ValueProvenance::DeviceCc,
                       core::ObservationScope::Live);
        noteInput(bytes, "DEVICE_CC channel=" + std::to_string(routed.channel)
                         + " controller=" + std::to_string(routed.number) + " "
                         + parameter->technicalName + " = " + std::to_string(routed.value));
        return;
    }
    if (routed.kind == protocol::MidiMessageKind::NoteOn
        || routed.kind == protocol::MidiMessageKind::NoteOff) {
        noteInput(bytes, std::string(routed.kind == protocol::MidiMessageKind::NoteOn ? "NOTE_ON" : "NOTE_OFF")
                         + " channel=" + std::to_string(routed.channel)
                         + " note=" + std::to_string(routed.number)
                         + " value=" + std::to_string(routed.value));
        return;
    }

    if (routed.kind != protocol::MidiMessageKind::SysEx) {
        noteInput(bytes, "Other MIDI diagnostic");
        return;
    }

    if (const auto identity = protocol::decodeIdentityReply(bytes)) {
        if (identity->isTb3) {
            identityStatus_ = IdentityStatus::ConfirmedTb3;
            noteInput(bytes, "Identity reply: Roland TB-3 confirmed; writes enabled");
            if (deviceTremoloActive() && !tremoloReadConfirmed_ && !tremoloReadDue_ && !tremoloReadTimedOut_)
                tremoloReadDue_ = std::chrono::steady_clock::now();
        } else {
            identityStatus_ = IdentityStatus::Rejected;
            invalidateEffectAssignment();
            noteInput(bytes, "Identity reply: " + identity->deviceName + "; writes stay blocked");
        }
        return;
    }

    const auto decoded = protocol::decodeRawDt1(bytes, protocol::defaultDeviceId);
    if (decoded.error != protocol::DecodeError::None) {
        noteInput(bytes, "SysEx rejected: " + protocol::toString(decoded.error));
        return;
    }

    if (pending_ && pending_->kind == RequestKind::ReadReceiveControllers
        && pending_->address == decoded.message->address && decoded.message->data.size() == pending_->size) {
        const auto request = *pending_;
        pending_.reset();
        noteInput(bytes, "Receive controllers DT1", request.id);
        applyReceiveControllers(decoded.message->address, decoded.message->data, request.id);
        advanceRequests(std::chrono::steady_clock::now());
        return;
    }
    if (decoded.message->address == effectAssignmentAddress || decoded.message->address == effectAssignmentBlock) {
        if (pending_ && isEffectAssignmentRequest(pending_->kind)
            && pending_->address == decoded.message->address
            && decoded.message->data.size() == pending_->size) {
            applyEffectAssignment(bytes, *decoded.message);
            advanceRequests(std::chrono::steady_clock::now());
        } else {
            noteInput(bytes, "Unexpected EFFECT assignment DT1 ignored");
        }
        return;
    }

    if (pending_ && pending_->patternBlock) {
        const auto block = *pending_->patternBlock;
        if (decoded.message->address == pattern::patternBlockAddress(block)
            && decoded.message->data.size() == pattern::patternPayloadSize(block)
            && pending_->size == decoded.message->data.size()) {
            applyPatternDt1(*decoded.message, *pending_);
        } else {
            noteInput(bytes, "Unexpected DT1 while pattern request=" + std::to_string(pending_->id) + " remained pending");
        }
        return;
    }
    if (decoded.message->address.bytes[0] == 0x30) {
        noteInput(bytes, "Unsolicited pattern DT1 ignored; no matching pattern request");
        return;
    }
    if (pending_ && pending_->kind == RequestKind::ReadTremoloLevel
        && pending_->address == decoded.message->address && pending_->size == decoded.message->data.size()) {
        const auto request = *pending_;
        pending_.reset();
        const auto now = std::chrono::steady_clock::now();
        if (now >= request.deadline) {
            noteInput(bytes, "Late Tremolo Level DT1 ignored", request.id);
            expireTremoloLevelRead(request);
            advanceRequests(now);
            return;
        }
        noteInput(bytes, "Tremolo Level reference DT1", request.id);
        const auto& data = decoded.message->data;
        if (!request.supersededByWrite && writesAllowed() && deviceTremoloActive()) {
            if (data.front() == tremoloType && data[tremoloReferenceOffset] <= tremoloLevelMax) {
                tremoloReadConfirmed_ = true;
                observeStored(tremoloLevelId, data[tremoloReferenceOffset], request.id, reconnectDiff_.collecting);
                if (tremoloReadForBlock_) {
                    readCycleValidBlocks_.insert(protocol::BlockId::Efx1);
                    readCycleFailedBlocks_.erase(protocol::BlockId::Efx1);
                    tremoloReadForBlock_ = false;
                }
            } else {
                failRequest(request, "invalid type or Level");
            }
        }
        advanceRequests(std::chrono::steady_clock::now());
        return;
    }
    if (!registry_.isWhitelisted(decoded.message->address, decoded.message->data.size(), extendedLayerEnabled_)) {
        noteInput(bytes, "SysEx rejected: " + protocol::toString(protocol::DecodeError::AddressRange));
        return;
    }

    PendingRequest* matching = nullptr;
    if (pending_ && pending_->address == decoded.message->address && pending_->size == decoded.message->data.size())
        matching = &*pending_;

    if (pending_ && !matching) {
        noteInput(bytes, "Unexpected DT1 while request=" + std::to_string(pending_->id) + " remained pending");
        return;
    }

    if (matching && matching->supersededByWrite) {
        noteInput(bytes, "EFX1 verify ignored: a newer write requires fresh read-back", matching->id);
        pending_.reset();
        advanceRequests(std::chrono::steady_clock::now());
        return;
    }

    if (!matching && decoded.message->data.size() <= 2) {
        const auto* parameter = registry_.at(decoded.message->address);
        if (parameter) {
            try {
                const int value = parameter->decodeValue(decoded.message->data);
                const auto it = recentDt1Writes_.find(parameter->id);
                if (it != recentDt1Writes_.end() && it->second == value) {
                    noteInput(bytes, "DT1 echo ignored for " + parameter->id);
                    recentDt1Writes_.erase(it);
                    return;
                }
            } catch (const std::exception&) {}
        }
    }
    applyDt1(*decoded.message, matching);
}

void Tb3Engine::onDisconnect() {
    const bool alreadyDisconnected = connectionState_ == core::ConnectionState::Disconnected;
    connectionState_ = core::ConnectionState::Disconnected;
    pending_.reset();
    readQueue_.clear();
    verifyDue_.clear();
    tremoloReadDue_.reset();
    tremoloReadConfirmed_ = false;
    tremoloReadForBlock_ = false;
    effectAssignment_ = {};
    effectAssignmentTarget_.reset();
    workingEffectAssignment_.reset();
    restoreEffectAssignment_.reset();
    identityStatus_ = IdentityStatus::Unconfirmed;
    patternPlaybackActive_ = false; // I1: no replay after a reconnect
    reconnectDiff_.collecting = false;
    // R2 F02: a disconnect aborts the write path. Closing cancels queued writes
    // that never reached the device instead of draining them to a lost or
    // different device later.
    if (transport_.isOpen()) transport_.close();
    const bool incompletePatternWrite = patternTransferStatus_.sentMessages > 0
        && (patternTransferStatus_.state == PatternTransferState::Writing
            || patternTransferStatus_.state == PatternTransferState::Verifying);
    if (incompletePatternWrite) {
        patternReadQueue_.clear();
        patternTransferStatus_.state = PatternTransferState::Failed;
        patternTransferStatus_.message = "Pattern-Transfer durch Trennung abgebrochen; kein automatischer Retry oder Restore";
        ++patternTransferStatus_.revision;
    } else {
        clearPatternSession();
    }
    if (!alreadyDisconnected) {
        if (const auto discarded = transport_.discardedOnLastClose(); discarded > 0) {
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      std::to_string(discarded) + " queued MIDI write(s) cancelled before reaching the device; "
                          "affected values stay pending",
                      std::nullopt});
            if (sendProgress_.totalMessages > 0) {
                sendProgress_.incomplete = true;
                sendProgress_.complete = false;
            }
        }
        advanceGeneration();
        logClockSummary();
        state_.markDisconnected();
        if (sendProgress_.sentMessages > 0 && sendProgress_.sentMessages < sendProgress_.totalMessages)
            sendProgress_.incomplete = true;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "MIDI disconnected; local changes retained; no automatic resend", std::nullopt});
    }
}

bool Tb3Engine::sendRead(protocol::BlockId blockId, RequestKind kind, int attempt) {
    if (!transport_.isOpen() || pending_ || (patternPlaybackActive_ && kind != RequestKind::VerifyBlock)) return false;
    const auto& block = registry_.block(blockId);
    if (!blockEnabled(block)) return false;
    const auto frame = protocol::encodeRq1(protocol::defaultDeviceId, block.start, block.size);
    const auto now = std::chrono::steady_clock::now();
    PendingRequest request {nextRequestId_++, kind, blockId, block.start, block.size, now,
                            now + policy_.requestTimeout, attempt};
    if (!transport_.send(frame)) return false;
    pending_ = request;
    connectionState_ = core::ConnectionState::Reading;
    noteOutput(frame, "RQ1 " + protocol::toString(blockId) + " attempt=" + std::to_string(attempt), request.id);
    return true;
}

bool Tb3Engine::deviceTremoloActive() const {
    const auto type = state_.get(efx1TypeId);
    return type.workingValue == tremoloType && type.confidence == core::Confidence::Observed;
}

void Tb3Engine::applyEffectAssignment(std::span<const std::uint8_t> bytes, const protocol::Dt1Message& message) {
    const auto request = *pending_;
    if (std::chrono::steady_clock::now() >= request.deadline) {
        pending_.reset();
        effectAssignment_ = {EffectAssignmentStatus::TimedOut};
        effectAssignmentTarget_.reset();
        noteInput(bytes, "Late EFFECT assignment DT1 ignored", request.id);
        return;
    }
    const auto& data = message.data;
    const bool verifying = request.kind == RequestKind::VerifyEffectAssignment;
    const auto offset = verifying ? effectAssignmentOffset : 0;
    if (data[offset] > 0x0f || data[offset + 1] > 0x0f) {
        noteInput(bytes, "Invalid EFFECT assignment nibbles; request remains pending", request.id);
        return;
    }
    pending_.reset();
    if (effectAssignment_.status == EffectAssignmentStatus::NotRead || !writesAllowed()) {
        noteInput(bytes, "EFFECT assignment DT1 ignored after observation was invalidated", request.id);
        return;
    }
    const auto observed = static_cast<std::uint8_t>((data[offset] << 4) | data[offset + 1]);
    const auto target = effectAssignmentTarget_;
    if (request.kind == RequestKind::CheckEffectAssignment && target && observed == effectAssignment_.parameterId) {
        noteInput(bytes, "EFFECT assignment preflight DT1", request.id);
        const std::array<std::uint8_t, 2> payload {static_cast<std::uint8_t>(*target >> 4),
                                                   static_cast<std::uint8_t>(*target & 0x0f)};
        const auto write = protocol::encodeDt1(protocol::defaultDeviceId, effectAssignmentAddress, payload);
        if (!transport_.send(write)) {
            effectAssignment_ = {EffectAssignmentStatus::Failed};
            effectAssignmentTarget_.reset();
            log_.add({core::Clock::now(), diagnostics::Direction::System, {}, "EFFECT assignment DT1 could not be sent", request.id});
            return;
        }
        noteOutput(write, "DT1 EFFECT knob assignment", request.id);
        sendEffectAssignmentRead(RequestKind::VerifyEffectAssignment);
        return;
    }
    const bool mismatch = request.kind == RequestKind::CheckEffectAssignment || (verifying && observed != target);
    effectAssignment_ = {mismatch ? EffectAssignmentStatus::Mismatch : EffectAssignmentStatus::Observed, observed};
    if (verifying && !mismatch) workingEffectAssignment_ = observed;
    effectAssignmentTarget_.reset();
    noteInput(bytes, mismatch ? "EFFECT assignment changed unexpectedly" : "EFFECT assignment DT1", request.id);
}

bool Tb3Engine::sendTremoloLevelRead(int attempt) {
    if (pending_ || tremoloReadTimedOut_ || !writesAllowed() || !deviceTremoloActive()) return false;
    const auto frame = protocol::encodeRq1(protocol::defaultDeviceId, tremoloReferenceBlock, tremoloReferenceSize);
    const auto now = std::chrono::steady_clock::now();
    PendingRequest request {nextRequestId_++, RequestKind::ReadTremoloLevel, std::nullopt,
                            tremoloReferenceBlock, tremoloReferenceSize, now, now + policy_.requestTimeout, attempt};
    if (!transport_.send(frame)) {
        tremoloReadConfirmed_ = false;
        return false;
    }
    pending_ = request;
    connectionState_ = core::ConnectionState::Reading;
    noteOutput(frame, "RQ1 Tremolo Level reference attempt=" + std::to_string(attempt), request.id);
    return true;
}

void Tb3Engine::expireTremoloLevelRead(const PendingRequest& request) {
    // DT1 has no request ID. Another request on this connection would let an
    // outstanding old answer satisfy the new verification.
    tremoloReadTimedOut_ = true;
    tremoloReadDue_.reset();
    failRequest(request, "timeout; reconnect required");
}

bool Tb3Engine::sendPatternRead(pattern::PatternBlock block, RequestKind kind, int attempt) {
    if (!transport_.isOpen() || pending_ || patternPlaybackActive_) return false;
    const auto address = pattern::patternBlockAddress(block);
    const auto frame = pattern::encodePatternRq1(block);
    const auto now = std::chrono::steady_clock::now();
    PendingRequest request {nextRequestId_++, kind, std::nullopt, address,
                            static_cast<std::uint32_t>(pattern::patternPayloadSize(block)), now,
                            now + policy_.requestTimeout, attempt, block};
    if (!transport_.send(frame)) {
        failPatternTransfer("Pattern-RQ1 konnte nicht übergeben werden; kein automatischer Schreibzugriff");
        return false;
    }
    pending_ = request;
    connectionState_ = core::ConnectionState::Reading;
    noteOutput(frame, "Pattern RQ1 " + address.hex() + " expected="
                          + std::to_string(pattern::patternPayloadSize(block)) + " attempt=" + std::to_string(attempt),
               request.id);
    return true;
}

bool Tb3Engine::sendParameter(const protocol::ParameterDefinition& parameter, int value, core::ValueSource source) {
    parameter.requireValue(value);
    if (!canUserSet(parameter.id)) return false;
    if (!writesAllowed()) return false; // R2 F11: never write to an unconfirmed device
    if (parameter.liveEndpoint
        && parameter.liveEndpoint->hostToDevice != core::CapabilityStatus::Available) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Outbound parameter write blocked by capability: " + parameter.id + " = "
                      + core::toString(parameter.liveEndpoint->hostToDevice),
                  std::nullopt});
        return false;
    }
    if (parameter.block && (*parameter.block == protocol::BlockId::Efx1 || *parameter.block == protocol::BlockId::Efx2))
        checkEffectSlot(parameter, value,
                        state_.get(*parameter.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type").workingValue);
    std::vector<std::uint8_t> message;
    const bool usesCc = parameter.liveEndpoint.has_value();
    const bool tremoloEdit = source != core::ValueSource::Preset && parameter.id == tremoloLevelId
        && state_.get(efx1TypeId).workingValue == tremoloType;
    if (tremoloEdit && tremoloReadTimedOut_)
        throw std::invalid_argument("Tremolo Level: Zeitlimit beim Lesen erreicht. Bitte neu verbinden.");
    if (tremoloEdit && (!deviceTremoloActive() || !tremoloReadConfirmed_))
        throw std::invalid_argument("Tremolo Level: zuerst den Geraetewert mit Receive bestaetigen");
    const auto provenance = source == core::ValueSource::Host
        ? core::ValueProvenance::Host
        : (usesCc ? core::ValueProvenance::EditorCc : core::ValueProvenance::EditorDt1);
    if (usesCc) {
        const auto& endpoint = *parameter.liveEndpoint;
        if (value < endpoint.minimum || value > endpoint.maximum)
            throw std::invalid_argument("No documented CC-to-internal scaling; CC value must be 0..127");
        message = {static_cast<std::uint8_t>(0xb0 | (endpoint.channel - 1)), endpoint.controller,
                   static_cast<std::uint8_t>(value)};
    } else if (tremoloEdit) {
        const std::array data {static_cast<std::uint8_t>(value)};
        message = protocol::encodeDt1(protocol::defaultDeviceId, tremoloReferenceLevel, data);
    } else if (parameter.storedEndpoint) {
        const auto data = parameter.encodeValue(value);
        message = protocol::encodeDt1(protocol::defaultDeviceId, parameter.storedEndpoint->address, data);
    } else {
        return false;
    }
    if (!transport_.send(message)) {
        onDisconnect();
        state_.setIntended(parameter.id, value, source, false, provenance);
        return false;
    }
    state_.markWriteSent(parameter.id, value, source, provenance);
    if (!usesCc && !tremoloEdit) recentDt1Writes_[parameter.id] = value;
    noteOutput(message, usesCc ? "CC channel=" + std::to_string(parameter.liveEndpoint->channel)
                                  + " controller=" + std::to_string(parameter.liveEndpoint->controller) + " "
                                  + parameter.technicalName + " = " + std::to_string(value)
                                : "DT1 " + (tremoloEdit ? tremoloReferenceLevel : parameter.storedEndpoint->address).hex() + " "
                                  + parameter.technicalName + " = " + std::to_string(value));
    // S1 content verification: a later single write into a block of the last whole-patch send
    // changes that block on purpose. Its read-back can no longer be compared with the sent bytes,
    // so the reference is dropped and the block is never reported as verified for that send.
    if (!usesCc && parameter.block && source != core::ValueSource::Preset
        && sendProgress_.sentBlockData.erase(*parameter.block) > 0) {
        sendProgress_.verifiedBlocks.erase(*parameter.block);
        sendProgress_.verifyFailedBlocks.insert(*parameter.block);
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Send verify: " + protocol::toString(*parameter.block) + " changed by a later single write ("
                      + parameter.id + "); block of the last Send stays UNCONFIRMED",
                  std::nullopt});
    }
    if (parameter.id == efx1TypeId || tremoloEdit) {
        if (pending_ && pending_->kind == RequestKind::ReadTremoloLevel)
            pending_->supersededByWrite = true;
        if (parameter.id == efx1TypeId) {
            tremoloReadConfirmed_ = false;
            tremoloReadDue_.reset();
        }
    }
    if (tremoloEdit)
        tremoloReadDue_ = std::chrono::steady_clock::now() + policy_.verifyQuietWindow;
    else if (!usesCc && parameter.block && parameter.read == protocol::ReadCapability::Supported)
        scheduleVerify(*parameter.block);
    return true;
}

void Tb3Engine::applyPatternDt1(const protocol::Dt1Message& message, const PendingRequest& request) {
    const auto block = *request.patternBlock;
    const auto kind = request.kind;
    const auto requestId = request.id;
    const auto index = pattern::patternBlockIndex(block);
    noteInput(protocol::encodeDt1(message.deviceId, message.address, message.data),
              "Pattern DT1 response address=" + message.address.hex() + " length=" + std::to_string(message.data.size()),
              request.id);
    patternReadPayloads_[index] = message.data;
    pending_.reset();
    patternTransferStatus_.readBlocks = static_cast<std::size_t>(std::count_if(
        patternReadPayloads_.begin(), patternReadPayloads_.end(), [](const auto& payload) { return payload.has_value(); }));
    ++patternTransferStatus_.revision;
    if (!patternReadQueue_.empty()) {
        const auto next = patternReadQueue_.front();
        patternReadQueue_.pop_front();
        (void)sendPatternRead(next, kind);
        return;
    }

    pattern::PatternFrames actualFrames;
    for (std::size_t i = 0; i < pattern::patternBlockCount; ++i) {
        if (!patternReadPayloads_[i]) {
            failPatternTransfer("Pattern-Rücklesung unvollständig; Ergebnis bleibt UNCONFIRMED");
            return;
        }
        actualFrames[i] = protocol::encodeDt1(message.deviceId, pattern::patternBlockAddress(static_cast<pattern::PatternBlock>(i)),
                                              *patternReadPayloads_[i]);
    }
    try {
        const auto decoded = pattern::decodePatternDump(actualFrames);
        observedPattern_ = decoded;
        if (kind == RequestKind::PatternRead) {
            patternTransferStatus_.state = PatternTransferState::ReadReady;
            patternTransferStatus_.message = "Aktuellen Pattern-Puffer vollständig gelesen; Schreiben erfordert separate Bestätigung";
        } else if (actualFrames == patternVerifyFrames_) {
            patternTransferStatus_.state = PatternTransferState::Verified;
            patternTransferStatus_.message = "Live-Rücklesung bytegleich; Persistenz erst nach Kaltstart und erneutem Read/Backup beurteilen";
        } else {
            patternTransferStatus_.state = PatternTransferState::Failed;
            patternTransferStatus_.message = "Live-Rücklesung weicht vom Soll ab; kein Retry, kein Restore und kein Persistenz-PASS";
        }
        ++patternTransferStatus_.revision;
        connectionState_ = core::ConnectionState::Connected;
        log_.add({core::Clock::now(), diagnostics::Direction::System, {}, patternTransferStatus_.message, requestId});
    } catch (const std::exception& error) {
        failPatternTransfer("Pattern-Rücklesung fachlich ungültig: " + std::string(error.what()));
    }
}

void Tb3Engine::applyDt1(const protocol::Dt1Message& message, const PendingRequest* request) {
    const auto start = message.address.linear();
    // Copy: `request` may point into pending_, which is reset below.
    const std::optional<PendingRequest> answered = request ? std::optional(*request) : std::nullopt;
    const auto requestId = answered ? std::optional(answered->id) : std::nullopt;
    std::optional<protocol::BlockId> blockId;
    if (answered) blockId = answered->block;

    // R2 F05: validate the whole message before anything is applied. A single
    // invalid field rejects the message: no observation, no raw-cache commit and
    // no verification credit. Old values must never complete a new read.
    std::vector<std::pair<const protocol::ParameterDefinition*, int>> decoded;
    std::optional<std::string> invalidField;
    for (const auto& parameter : registry_.all()) {
        if (!parameter.address) continue;
        if (registry_.presentation(parameter, extendedLayerEnabled_)
            == core::CapabilityPresentation::Hidden)
            continue;
        const auto position = parameter.address->linear();
        if (position < start) continue;
        const auto offset = position - start;
        if (offset + parameter.byteLength() > message.data.size()) continue;
        if (parameter.storedEndpoint
            && parameter.storedEndpoint->read == core::CapabilityStatus::Unavailable) {
            log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                      "DT1 value ignored for " + parameter.id + ": stored state read is unavailable",
                      requestId});
            continue;
        }
        try {
            decoded.push_back({&parameter,
                               parameter.decodeValue(std::span(message.data).subspan(offset, parameter.byteLength()))});
        } catch (const std::exception&) {
            invalidField = parameter.id;
            break;
        }
    }

    noteInput(protocol::encodeDt1(message.deviceId, message.address, message.data),
              "DT1 response address=" + message.address.hex() + " length=" + std::to_string(message.data.size()),
              requestId);

    if (invalidField) {
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "DT1 rejected as a whole: invalid value for " + *invalidField
                      + "; nothing applied, block not counted as read or verified",
                  requestId});
        if (answered) {
            pending_.reset();
            failRequest(*answered, "invalid response");
        }
        advanceRequests(std::chrono::steady_clock::now());
        return;
    }

    const bool comparing = reconnectDiff_.collecting && answered && answered->kind == RequestKind::ReadBlock
        && reconnectDiff_.generation == connectionGeneration_;
    const auto type = std::find_if(decoded.begin(), decoded.end(),
                                   [](const auto& entry) { return entry.first->id == efx1TypeId; });
    const bool tremolo = type != decoded.end() ? type->second == tremoloType : deviceTremoloActive();
    if (type != decoded.end()) {
        if (tremolo && !deviceTremoloActive()) {
            tremoloReadConfirmed_ = false;
            state_.clearObservation(tremoloLevelId);
        }
        if (!tremolo) {
            tremoloReadConfirmed_ = false;
            tremoloReadDue_.reset();
        }
    }
    for (const auto& [parameter, value] : decoded) {
        if (tremolo && parameter->id == tremoloLevelId) continue;
        observeStored(parameter->id, value, requestId, comparing);
    }
    if (type != decoded.end() && tremolo && writesAllowed() && !tremoloReadDue_ && !tremoloReadTimedOut_)
        tremoloReadDue_ = std::chrono::steady_clock::now();
    if (blockId) {
        observedBlocks_[*blockId] = message.data;
        if (answered->kind == RequestKind::VerifyBlock) {
            // S1 content verification: a block of the whole-patch send is verified only if the
            // device returns exactly the bytes that were sent. A read-back alone is not enough.
            const auto sent = sendProgress_.sentBlockData.find(*blockId);
            if (sent == sendProgress_.sentBlockData.end() && sendProgress_.sentBlocks.contains(*blockId)) {
                // Sent, but its reference was dropped by a later single write: nothing to credit.
            } else if (sent != sendProgress_.sentBlockData.end() && sent->second != message.data) {
                std::string offsets;
                const auto length = std::max(sent->second.size(), message.data.size());
                for (std::size_t i = 0, shown = 0; i < length && shown < 16; ++i) {
                    const bool same = i < sent->second.size() && i < message.data.size()
                        && sent->second[i] == message.data[i];
                    if (same) continue;
                    offsets += (shown++ ? " " : "") + std::to_string(i);
                }
                sendProgress_.verifiedBlocks.erase(*blockId);
                sendProgress_.verifyFailedBlocks.insert(*blockId);
                sendProgress_.verifyMismatchBlocks.insert(*blockId);
                log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                          "Verify content differs for " + protocol::toString(*blockId) + ": sent "
                              + std::to_string(sent->second.size()) + " bytes, read back "
                              + std::to_string(message.data.size()) + ", differing offsets: " + offsets
                              + "; block stays UNCONFIRMED",
                          requestId});
            } else {
                sendProgress_.verifiedBlocks.insert(*blockId);
                sendProgress_.verifyFailedBlocks.erase(*blockId);
                sendProgress_.verifyMismatchBlocks.erase(*blockId);
            }
        } else if (answered->kind == RequestKind::ReadBlock) {
            if (*blockId == protocol::BlockId::Efx1 && tremolo) {
                readCycleValidBlocks_.erase(*blockId);
                tremoloReadForBlock_ = !tremoloReadTimedOut_;
                if (tremoloReadTimedOut_) readCycleFailedBlocks_.insert(*blockId);
            } else {
                if (*blockId == protocol::BlockId::Efx1) tremoloReadForBlock_ = false;
                readCycleValidBlocks_.insert(*blockId);
                readCycleFailedBlocks_.erase(*blockId);
            }
        }
    }
    if (answered) pending_.reset();
    // Advance the request pipeline without draining the inbound queue again:
    // applyDt1 already runs inside processInbound() or a synchronous owner callback.
    advanceRequests(std::chrono::steady_clock::now());
}

void Tb3Engine::observeStored(const core::ParameterId& id, int value,
                              std::optional<std::uint64_t> requestId, bool comparing) {
    state_.observe(id, value, core::ValueProvenance::DeviceDt1, core::ObservationScope::Stored);
    recentDt1Writes_.erase(id);
    if (!comparing) return;
    const auto base = reconnectBaseline_.find(id);
    if (base == reconnectBaseline_.end() || base->second.workingValue == std::optional(value)) return;
    const auto current = state_.get(id);
    ReconnectDiffEntry entry {id, base->second.workingValue, base->second.observedDeviceValue, value,
                              current.conflict ? current.intendedValue : std::nullopt};
    auto existing = std::find_if(reconnectDiff_.entries.begin(), reconnectDiff_.entries.end(),
                                 [&](const auto& e) { return e.id == id; });
    if (existing != reconnectDiff_.entries.end()) *existing = entry;
    else reconnectDiff_.entries.push_back(entry);
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "Reconnect diff (read-only, nothing sent): " + id + " "
                   + std::to_string(*base->second.workingValue) + " -> " + std::to_string(value),
              requestId});
}

// True for a dynamic EFX slot that has no meaning under `type` (a leftover byte).
bool Tb3Engine::unusedEffectSlot(const protocol::ParameterDefinition& parameter, int type) const {
    if (!parameter.block || (*parameter.block != protocol::BlockId::Efx1 && *parameter.block != protocol::BlockId::Efx2))
        return false;
    const auto marker = parameter.id.find("-parameter-");
    if (marker == std::string::npos) return false;
    return registry_.effectMeaning(*parameter.block, type, std::stoi(parameter.id.substr(marker + 11))) == nullptr;
}

// Throws when `value` is not allowed for a dynamic EFX slot under the given type.
void Tb3Engine::checkEffectSlot(const protocol::ParameterDefinition& parameter, int value,
                                std::optional<int> type) const {
    if (!parameter.block || (*parameter.block != protocol::BlockId::Efx1 && *parameter.block != protocol::BlockId::Efx2))
        return;
    const auto marker = parameter.id.find("-parameter-");
    if (marker == std::string::npos) return;
    if (!type) throw std::logic_error("Effect type is unknown; dynamic slot cannot be written safely");
    const int slot = std::stoi(parameter.id.substr(marker + 11));
    const auto* meaning = registry_.effectMeaning(*parameter.block, *type, slot);
    if (!meaning) throw std::invalid_argument("Effect slot is unused for the selected type");
    if (value < meaning->rawMin || value > meaning->rawMax)
        throw std::out_of_range("Value outside selected effect type range");
}

// R2 F04/F09: complete, side-effect-free validation of a patch before the first
// state change or the first write. Returns the first problem, or nullopt.
std::optional<std::string> Tb3Engine::preflightPatch(const library::Patch& patch) const {
    try {
        std::map<core::ParameterId, int> rawValues;
        for (const auto& [blockId, data] : patch.deviceData.rawBlocks) {
            const auto& block = registry_.block(blockId);
            if (block.protocol != core::ProtocolClass::Official) continue;
            if (data.size() != block.size)
                return "raw block " + protocol::toString(blockId) + " has length " + std::to_string(data.size())
                    + ", expected " + std::to_string(block.size);
            for (const auto byte : data)
                if (byte > 0x7f) return "raw block " + protocol::toString(blockId) + " contains a non-7-bit byte";
            for (const auto* parameter : registry_.parametersIn(blockId)) {
                if (!parameter->address) continue;
                const auto offset = parameter->address->linear() - block.start.linear();
                if (offset + parameter->byteLength() > data.size()) continue;
                try {
                    rawValues[parameter->id] =
                        parameter->decodeValue(std::span(data).subspan(offset, parameter->byteLength()));
                } catch (const std::exception& error) {
                    return "raw block " + protocol::toString(blockId) + ": invalid " + parameter->id + " (" + error.what() + ")";
                }
            }
        }
        // EFX type context: the patch's own type wins over the current state.
        const auto typeFor = [&](const char* typeId) -> std::optional<int> {
            if (const auto it = patch.deviceData.officialValues.find(typeId); it != patch.deviceData.officialValues.end())
                return it->second;
            if (const auto it = rawValues.find(typeId); it != rawValues.end()) return it->second;
            if (state_.contains(typeId)) return state_.get(typeId).workingValue;
            return std::nullopt;
        };
        const auto checkValue = [&](const core::ParameterId& id, int value) {
            const auto& parameter = registry_.byId(id);
            parameter.requireValue(value);
            if (parameter.block && (*parameter.block == protocol::BlockId::Efx1 || *parameter.block == protocol::BlockId::Efx2)
                && parameter.id.find("-parameter-") != std::string::npos) {
                const auto type = typeFor(*parameter.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type");
                // G2 3.4: a slot without a meaning for the patch's type holds a leftover
                // byte. A device read stores it, a save writes it into the raw block and
                // into the logical values alike, so both are treated the same here: the
                // generic range above applies, the type-specific check does not. Such a
                // slot is never sent as a single value (see sendToDevice). Slots with a
                // meaning are range-checked for the type, and an unknown type still fails.
                if (type && unusedEffectSlot(parameter, *type)) return;
                checkEffectSlot(parameter, value, type);
            }
        };
        for (const auto& [id, value] : rawValues) checkValue(id, value);
        for (const auto& [id, value] : patch.deviceData.officialValues) {
            if (!state_.contains(id)) continue;
            if (registry_.byId(id).protocol != core::ProtocolClass::Official) continue;
            checkValue(id, value);
            if (const auto it = rawValues.find(id); it != rawValues.end() && it->second != value)
                return "raw and logical value disagree for " + id + " (" + std::to_string(it->second)
                    + " vs " + std::to_string(value) + ")";
        }
        for (const auto& [id, value] : patch.deviceData.performanceSnapshot) {
            if (!state_.contains(id)) continue;
            const auto& parameter = registry_.byId(id);
            if (parameter.protocol != core::ProtocolClass::Official) continue;
            parameter.requireValue(value);
            if (!parameter.cc || value < 0 || value > 127) return "invalid performance snapshot value for " + id;
        }
        if (patch.extended && patch.extended->protocolVersion == library::extendedProtocolVersion) {
            for (const auto& [id, value] : patch.extended->values) {
                if (!state_.contains(id)) continue;
                registry_.byId(id).requireValue(value);
            }
        }
    } catch (const std::exception& error) {
        return error.what();
    }
    return std::nullopt;
}

// Retries a failed read/verify attempt or records the terminal failure. Returns
// true when a retry request was sent. A terminal failure stays a failure: it is
// never converted into a successful read or verification (R2 F06).
bool Tb3Engine::failRequest(const PendingRequest& failed, const std::string& reason) {
    if (failed.kind == RequestKind::ReadTremoloLevel) {
        if (failed.attempt < policy_.readRetries && sendTremoloLevelRead(failed.attempt + 1)) return true;
        tremoloReadConfirmed_ = false;
        state_.clearObservation(tremoloLevelId);
        if (tremoloReadForBlock_) {
            readCycleFailedBlocks_.insert(protocol::BlockId::Efx1);
            tremoloReadForBlock_ = false;
        }
        log_.add({core::Clock::now(), diagnostics::Direction::System, {},
                  "Tremolo Level read failed: " + reason + "; device value remains unconfirmed", failed.id});
        return false;
    }
    if (failed.patternBlock) {
        if (failed.attempt < policy_.readRetries)
            return sendPatternRead(*failed.patternBlock, failed.kind, failed.attempt + 1);
        failPatternTransfer("Pattern-Read/Verify nach " + std::to_string(failed.attempt + 1)
                            + " Versuch(en) fehlgeschlagen: " + reason + "; Ergebnis bleibt UNCONFIRMED");
        return false;
    }
    if (failed.attempt < policy_.readRetries && failed.block)
        return sendRead(*failed.block, failed.kind, failed.attempt + 1);
    if (!failed.block) return false;
    if (failed.kind == RequestKind::ReadBlock) readCycleFailedBlocks_.insert(*failed.block);
    if (failed.kind == RequestKind::VerifyBlock) sendProgress_.verifyFailedBlocks.insert(*failed.block);
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              std::string(failed.kind == RequestKind::VerifyBlock ? "Verify" : "Read") + " failed for "
                  + protocol::toString(*failed.block) + " after " + std::to_string(failed.attempt + 1)
                  + " attempt(s): " + reason + "; result stays UNCONFIRMED",
              failed.id});
    return false;
}

const std::set<protocol::BlockId>& Tb3Engine::readCycleValidBlocks() const { return readCycleValidBlocks_; }
const std::set<protocol::BlockId>& Tb3Engine::readCycleFailedBlocks() const { return readCycleFailedBlocks_; }

void Tb3Engine::scheduleVerify(protocol::BlockId block) {
    // An EFX1 reply can contain a snapshot taken before the latest live edit.
    // Consume it without updating state or the raw block cache. The existing
    // quiet-window read will verify the new value.
    if (block == protocol::BlockId::Efx1 && pending_ && pending_->block == block
        && pending_->kind == RequestKind::VerifyBlock)
        pending_->supersededByWrite = true;
    verifyDue_[block] = std::chrono::steady_clock::now() + policy_.verifyQuietWindow;
}

void Tb3Engine::noteOutput(std::span<const std::uint8_t> bytes, std::string decoded,
                           std::optional<std::uint64_t> requestId) {
    log_.add({core::Clock::now(), diagnostics::Direction::Output,
              {bytes.begin(), bytes.end()}, std::move(decoded), requestId});
}

void Tb3Engine::logClockSummary() {
    if (midiClockCount_ == 0) return;
    log_.add({core::Clock::now(), diagnostics::Direction::System, {},
              "MIDI Clock: " + std::to_string(midiClockCount_)
                  + " F8 tick(s) received in this connection (counted, not logged individually)",
              std::nullopt});
    midiClockCount_ = 0;
}

std::uint64_t Tb3Engine::midiClockCount() const { return midiClockCount_; }

void Tb3Engine::noteInput(std::span<const std::uint8_t> bytes, std::string decoded,
                          std::optional<std::uint64_t> requestId) {
    log_.add({core::Clock::now(), diagnostics::Direction::Input,
              {bytes.begin(), bytes.end()}, std::move(decoded), requestId});
}

bool Tb3Engine::blockEnabled(const protocol::BlockDefinition& block) const {
    return registry_.presentation(block, extendedLayerEnabled_)
        != core::CapabilityPresentation::Hidden;
}

} // namespace tb3::engine
