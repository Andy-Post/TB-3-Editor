// I1: software pattern model + playback through the shared MIDI owner.
// Fake transport only: no MIDI device is opened, nothing reaches a TB-3.
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"
#include "tb3/pattern/ExternalClock.h"
#include "tb3/pattern/PatternModel.h"
#include "tb3/pattern/PatternPlayer.h"
#include "tb3/pattern/PrmFile.h"
#include "tb3/pattern/StepTransfer.h"
#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace tb3::pattern;
namespace protocol = tb3::protocol;
namespace engine = tb3::engine;
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

int passed = 0;
void run(const std::string& name, const std::function<void()>& test) {
    test();
    ++passed;
    std::cout << "PASS " << name << '\n';
}

struct Rig {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};

    static Bytes identityReply() {
        return {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
    }
    void connect(bool confirm = true) {
        require(engine.connect("fake-in", "fake-out"), "connect failed");
        if (confirm) transport.inject(identityReply());
        drainReads();
    }
    void drainReads() {
        int guard = 0;
        while (auto pending = engine.pendingRequest()) {
            require(++guard < 30, "read queue did not drain");
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
    }
};

Clock::time_point at(double ms) {
    return Clock::time_point {} + std::chrono::hours(1)
         + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double, std::milli>(ms));
}

PatternData pattern(const std::string& text, double tempo = 120.0) {
    // text: per step "n<pitch>[a][s]" | "t" | "r", separated by spaces
    PatternData p;
    p.tempoBpm = tempo;
    std::size_t pos = 0;
    while (pos < text.size()) {
        auto end = text.find(' ', pos);
        if (end == std::string::npos) end = text.size();
        const auto token = text.substr(pos, end - pos);
        pos = end + 1;
        if (token.empty()) continue;
        PatternStep step;
        step.e = token[0];
        if (step.e == 'n') {
            std::size_t digits = 1;
            while (digits < token.size() && std::isdigit(static_cast<unsigned char>(token[digits]))) ++digits;
            step.p = std::stoi(token.substr(1, digits - 1));
            step.a = token.find('a', digits) != std::string::npos;
            step.s = token.find('s', digits) != std::string::npos;
        }
        p.steps.push_back(step);
    }
    return p;
}

bool isNoteOn(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0x90 && b[2] != 0; }
bool isNoteOff(const Bytes& b) { return b.size() == 3 && ((b[0] & 0xf0) == 0x80 || ((b[0] & 0xf0) == 0x90 && b[2] == 0)); }
bool isAllNotesOff(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0xb0 && b[1] == 123 && b[2] == 0; }
bool isAllSoundOff(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0xb0 && b[1] == 120 && b[2] == 0; }
bool isSysEx(const Bytes& b) { return !b.empty() && b[0] == 0xf0; }

std::vector<Bytes> since(const std::vector<Bytes>& all, std::size_t from) {
    return {all.begin() + static_cast<std::ptrdiff_t>(std::min(from, all.size())), all.end()};
}

// Every Note On on a pitch is followed by its Note Off; returns the open count at the end.
int openNotes(const std::vector<Bytes>& messages) {
    std::vector<int> open(128, 0);
    for (const auto& m : messages) {
        if (isNoteOn(m)) ++open[m[1]];
        else if (isNoteOff(m) && open[m[1]] > 0) --open[m[1]];
        else if (isAllNotesOff(m)) std::fill(open.begin(), open.end(), 0);
    }
    int total = 0;
    for (const auto count : open) total += count;
    return total;
}

void modelTests() {
    run("I1/model validate enforces contract v1 limits", [] {
        require(!validate(pattern("n36 r")), "valid pattern rejected");
        PatternData empty;
        require(validate(empty).has_value(), "0 steps accepted");
        auto longer = pattern("r");
        longer.steps.resize(65);
        require(validate(longer).has_value(), "65 steps accepted");
        auto pitch = pattern("n36");
        pitch.steps[0].p = 128;
        require(validate(pitch).has_value(), "pitch 128 accepted");
        auto spb = pattern("n36");
        spb.stepsPerBeat = 0;
        require(validate(spb).has_value(), "stepsPerBeat 0 accepted");
        spb.stepsPerBeat = 17;
        require(validate(spb).has_value(), "stepsPerBeat 17 accepted");
        auto tempo = pattern("n36", 0.0);
        require(validate(tempo).has_value(), "tempo 0 accepted");
        tempo.tempoBpm = 1000.5;
        require(validate(tempo).has_value(), "tempo > 1000 accepted");
        auto event = pattern("n36");
        event.steps[0].e = 'x';
        require(validate(event).has_value(), "unknown step event accepted");
    });

    run("I1/model notes follow buildNotes (gate, accent, tie, slide overlap, same-pitch slide)", [] {
        // step = 24 ticks; gate 12; slide overlap = round(24 * 1.1) = 26
        auto notes = buildLoopNotes(pattern("n36 r n38a t"));
        require(notes.size() == 2, "expected 2 notes");
        require(notes[0].onTick == 0 && notes[0].offTick == 12 && notes[0].velocity == 64, "plain gate note wrong");
        require(notes[1].onTick == 48 && notes[1].offTick == 48 + 24 + 12 && notes[1].velocity == 127,
                "tie or accent wrong");
        notes = buildLoopNotes(pattern("n36s n40 r r"));
        require(notes.size() == 2 && notes[0].offTick == 26 && notes[1].onTick == 24, "slide overlap wrong");
        notes = buildLoopNotes(pattern("n36s n36 r r"));
        require(notes.size() == 1 && notes[0].onTick == 0 && notes[0].offTick == 24 + 12,
                "same-pitch slide is not one long note");
        // slide on the last event overlaps into the next loop (continuous loop)
        notes = buildLoopNotes(pattern("n36 r r n40s"));
        require(notes.size() == 2 && notes[1].onTick == 72 && notes[1].offTick == 72 + 26,
                "slide over the loop boundary wrong");
        require(buildLoopNotes(pattern("r r t r")).empty(), "rests produce notes");
    });
}

void prmTests() {
    run("MIDI-Fallback/PRM strict parse and canonical roundtrip", [] {
        PrmDocument document;
        document.lastStep = 31;
        document.gateWidth = 67;
        document.patch = -1;
        for (std::size_t i = 0; i < document.steps.size(); ++i)
            document.steps[i] = {36 + static_cast<int>(i % 12), 0, 0, 0};
        const auto text = serializePrm(document);
        const auto parsed = parsePrm(text);
        require(parsed == document, "PRM canonical roundtrip changed fields");
        require(serializePrm(parsed) == text, "PRM canonical roundtrip changed bytes");
        auto malformed = text;
        malformed.replace(malformed.find("STEP1(36,"), 9, "STEP1(128,");
        bool rejected = false;
        try { (void)parsePrm(malformed); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "invalid PRM pitch accepted");
        rejected = false;
        try { (void)parsePrm(text + "EXTRA(1);\n"); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "unknown PRM content accepted");
    });

    run("MIDI-Fallback/evidence checks all articulations, persistence and 63 neighbours", [] {
        const auto root = std::filesystem::temp_directory_path() / "tb3-recording-evidence-test";
        std::filesystem::remove_all(root);
        const auto before = root / "before";
        const auto recorded = root / "recorded";
        const auto cold = root / "cold";
        std::filesystem::create_directories(before);
        std::filesystem::create_directories(recorded);
        std::filesystem::create_directories(cold);
        PrmDocument initial;
        initial.lastStep = 7;
        initial.gateWidth = 67;
        initial.patch = -1;
        for (auto& step : initial.steps) step = {46, 0, 1, 0};
        auto expected = initial;
        expected.steps[0] = {36, 0, 0, 0};
        expected.steps[1] = {36, 0, 0, 0};
        expected.steps[2] = {36, 1, 0, 0};
        expected.steps[3] = {36, 0, 1, 0};
        expected.steps[4] = {48, 0, 0, 1};
        expected.steps[5] = {55, 1, 0, 0};
        expected.steps[6] = {60, 0, 0, 0};
        expected.steps[7] = {60, 0, 1, 0};
        for (int slot = 1; slot <= 64; ++slot) {
            const auto beforeText = serializePrm(initial);
            const auto recordedText = serializePrm(slot == 34 ? expected : initial);
            std::ofstream(prmPath(before, slot), std::ios::binary) << beforeText;
            std::ofstream(prmPath(recorded, slot), std::ios::binary) << recordedText;
            std::ofstream(prmPath(cold, slot), std::ios::binary) << recordedText;
        }
        auto evidence = evaluateRecordingEvidence(before, recorded, cold);
        require(evidence.passed, "valid recording evidence rejected");
        require(evidence.checks.size() == 15, "unexpected evidence check count");

        expected.steps[4].field4 = 0;
        expected.steps[4].field2 = 1;
        std::ofstream(prmPath(recorded, 34), std::ios::binary) << serializePrm(expected);
        std::ofstream(prmPath(cold, 34), std::ios::binary) << serializePrm(expected);
        evidence = evaluateRecordingEvidence(before, recorded, cold);
        require(!evidence.passed, "swapped Accent field accepted");
        require(std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) { return c.id == "accent" && !c.passed; }),
                "Accent failure not identified");

        expected.steps[4] = {48, 0, 0, 1};
        std::ofstream(prmPath(recorded, 34), std::ios::binary) << serializePrm(expected);
        std::ofstream(prmPath(cold, 34), std::ios::binary) << serializePrm(expected);
        auto neighbour = initial;
        neighbour.steps[0].pitch = 40;
        std::ofstream(prmPath(cold, 35), std::ios::binary) << serializePrm(neighbour);
        evidence = evaluateRecordingEvidence(before, recorded, cold);
        require(!evidence.passed, "changed neighbour accepted");
        require(std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) { return c.id == "neighbours_cold" && !c.passed; }),
                "neighbour failure not identified");
        auto nonBlank = initial;
        nonBlank.steps[0] = {36, 0, 0, 0};
        std::ofstream(prmPath(before, 34), std::ios::binary) << serializePrm(nonBlank);
        evidence = evaluateRecordingEvidence(before, recorded, cold);
        require(std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) { return c.id == "blank_baseline" && !c.passed; }),
                "non-blank baseline accepted");
        std::filesystem::remove_all(root);
    });

    run("MIDI-Fallback/probe separates Pitch, Rest, Reattack, Tie, Accent and Slide", [] {
        const auto probe = recordingProbePattern();
        require(!validate(probe) && probe.steps.size() == 8 && probe.stepsPerBeat == 4 && probe.tempoBpm == 120.0,
                "probe contract invalid");
        require(probe.steps[0].p == 36 && probe.steps[1].p == 36 && probe.steps[1].e == 'n', "Reattack probe missing");
        require(probe.steps[2].e == 't' && probe.steps[3].e == 'r', "Tie or Rest probe missing");
        require(probe.steps[4].a && !probe.steps[4].s, "Accent-only probe missing");
        require(!probe.steps[5].a && probe.steps[5].s && probe.steps[6].e == 'n', "Slide-only probe missing");
        require(events(probe).size() == 5, "probe must contain exactly five Note On events");
    });
}

void sysexTests() {
    run("R2/direct SysEx: Dope Robot 2.21 five blocks, 196 bytes and exact RQ1 frames", [] {
        PrmDocument document;
        document.triplet = 1;
        document.lastStep = 7;
        document.gateWidth = 67;
        document.patch = -1;
        for (std::size_t i = 0; i < document.steps.size(); ++i)
            document.steps[i] = {36 + static_cast<int>(i % 12), static_cast<int>(i % 2), static_cast<int>(i % 3 == 0), static_cast<int>(i % 4 == 0)};
        const auto frames = encodePatternDump(document);
        const std::size_t sizes[] {16, 45, 45, 45, 45};
        const protocol::Address addresses[] {
            protocol::Address {{0x30, 0x00, 0x00, 0x00}}, protocol::Address {{0x30, 0x00, 0x02, 0x00}},
            protocol::Address {{0x30, 0x00, 0x04, 0x00}}, protocol::Address {{0x30, 0x00, 0x06, 0x00}},
            protocol::Address {{0x30, 0x00, 0x08, 0x00}}
        };
        std::size_t total = 0;
        for (std::size_t block = 0; block < frames.size(); ++block) {
            require(frames[block].size() == sizes[block], "wrong frame size at block " + std::to_string(block));
            total += frames[block].size();
            require(frames[block][6] == protocol::dt1Command, "not DT1");
            require(protocol::Address {{frames[block][7], frames[block][8], frames[block][9], frames[block][10]}} == addresses[block],
                    "wrong DT1 address");
            require(protocol::isChecksumValid(std::span(frames[block]).subspan(7, frames[block].size() - 9),
                                              frames[block][frames[block].size() - 2]), "wrong DT1 checksum");
        }
        require(total == 196, "pattern dump is not 196 bytes");
        require(frames[0][11] == 1 && frames[0][12] == 7 && frames[0][13] == 67, "settings mapping wrong");
        for (std::size_t i = 0; i < 32; ++i) {
            require(frames[1][11 + i] == document.steps[i].pitch, "pitch mapping wrong");
            require(frames[2][11 + i] == document.steps[i].field2, "slide mapping wrong");
            require(frames[3][11 + i] == document.steps[i].field3, "gate polarity changed");
            require(frames[4][11 + i] == document.steps[i].field4, "accent mapping wrong");
        }
        require(decodePatternDump(frames) == document, "SysEx/PRM roundtrip changed data including inactive steps");
        const std::string expectedRq1[] {
            "F0 41 10 00 00 7B 11 30 00 00 00 00 00 00 03 4D F7",
            "F0 41 10 00 00 7B 11 30 00 02 00 00 00 00 32 1C F7",
            "F0 41 10 00 00 7B 11 30 00 04 00 00 00 00 20 2C F7",
            "F0 41 10 00 00 7B 11 30 00 06 00 00 00 00 20 2A F7",
            "F0 41 10 00 00 7B 11 30 00 08 00 00 00 00 20 28 F7"
        };
        for (std::size_t block = 0; block < frames.size(); ++block)
            require(protocol::hex(encodePatternRq1(static_cast<PatternBlock>(block))) == expectedRq1[block],
                    "RQ1 differs from Dope Robot at block " + std::to_string(block));
        require(protocol::hex(encodePatternStepDt1(PatternBlock::Pitch, 0, 37))
                    == "F0 41 10 00 00 7B 12 30 00 02 00 25 29 F7", "single Pitch Step 1 frame wrong");
        require(protocol::hex(encodePatternStepDt1(PatternBlock::Pitch, 31, 108))
                    == "F0 41 10 00 00 7B 12 30 00 02 1F 6C 43 F7", "single Pitch Step 32 frame wrong");
        require(protocol::hex(encodePatternStepDt1(PatternBlock::Gate, 0, 1))
                    == "F0 41 10 00 00 7B 12 30 00 06 00 01 49 F7", "single Gate frame/polarity wrong");
        bool rejected = false;
        try { (void)encodePatternStepDt1(PatternBlock::Settings, 0, 0); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "settings accepted as a step field");
        rejected = false;
        try { (void)encodePatternStepDt1(PatternBlock::Pitch, 32, 36); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "step 33 accepted");
        rejected = false;
        try { (void)encodePatternStepDt1(PatternBlock::Accent, 0, 2); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "non-boolean Accent accepted");
        auto truncated = frames;
        truncated[1].pop_back();
        rejected = false;
        try { (void)decodePatternDump(truncated); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "truncated pattern dump accepted");
    });

    run("R2/direct SysEx engine: read, separately confirmed single DT1, live verify and full transfer", [] {
        Rig rig;
        rig.connect();
        PrmDocument initial;
        initial.lastStep = 7;
        initial.gateWidth = 67;
        initial.patch = -1;
        for (std::size_t i = 0; i < initial.steps.size(); ++i)
            initial.steps[i] = {36 + static_cast<int>(i % 12), 0, static_cast<int>(i >= 8), 0};
        const auto answer = [&](const PrmDocument& document) {
            const auto frames = encodePatternDump(document);
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard <= 5 && pending->patternBlock, "pattern read did not finish in five requests");
                rig.transport.inject(frames[patternBlockIndex(*pending->patternBlock)]);
            }
        };
        const auto before = rig.transport.sent().size();
        require(rig.engine.requestPatternRead(34), "pattern read rejected with confirmed identity");
        answer(initial);
        require(rig.engine.patternTransferStatus().state == engine::PatternTransferState::ReadReady
                    && rig.engine.observedPattern() && *rig.engine.observedPattern() == initial,
                "baseline not read completely");
        const auto baselineMessages = since(rig.transport.sent(), before);
        require(baselineMessages.size() == 5, "baseline did not contain exactly five RQ1 messages");
        for (std::size_t i = 0; i < 5; ++i)
            require(baselineMessages[i] == encodePatternRq1(static_cast<PatternBlock>(i)), "baseline RQ1 order wrong");
        require(!rig.engine.writePatternStep(PatternBlock::Pitch, 0, 37, 34, false)
                    && rig.transport.sent().size() == before + 5, "unconfirmed single DT1 was sent");
        require(!rig.engine.writePatternStep(PatternBlock::Pitch, 0, 37, 35, true)
                    && rig.transport.sent().size() == before + 5, "slot mismatch did not block single DT1");
        require(rig.engine.writePatternStep(PatternBlock::Pitch, 0, 37, 34, true), "confirmed single DT1 rejected");
        require(rig.transport.sent().size() == before + 7
                    && rig.transport.sent()[before + 5] == encodePatternStepDt1(PatternBlock::Pitch, 0, 37),
                "single write was not exactly one DT1 followed by verification RQ1");
        auto changed = initial;
        changed.steps[0].pitch = 37;
        answer(changed);
        require(rig.engine.patternTransferStatus().state == engine::PatternTransferState::Verified
                    && rig.engine.observedPattern() && *rig.engine.observedPattern() == changed,
                "single DT1 live verification failed");
        const auto probeMessages = since(rig.transport.sent(), before);
        require(std::count_if(probeMessages.begin(), probeMessages.end(), [](const Bytes& message) {
                    return message.size() > 7 && message[0] == 0xf0 && message[6] == protocol::dt1Command; }) == 1,
                "probe sent more than one DT1");
        require(probeMessages.size() == 11, "probe must be 5 RQ1 + 1 DT1 + 5 RQ1");

        require(rig.engine.requestPatternRead(34), "read before full transfer rejected");
        answer(changed);
        auto target = changed;
        target.triplet = 1;
        target.steps[4].field4 = 1;
        require(!rig.engine.sendPatternDump(target, 34, false), "unconfirmed full transfer accepted");
        const auto writeStart = rig.transport.sent().size();
        require(rig.engine.sendPatternDump(target, 34, true), "confirmed full transfer rejected");
        const auto expected = encodePatternDump(target);
        const auto afterSend = rig.transport.sent();
        require(afterSend.size() == writeStart + 6, "full transfer did not send five DT1 plus first verify RQ1");
        for (std::size_t i = 0; i < 5; ++i) require(afterSend[writeStart + i] == expected[i], "full DT1 order/content wrong");
        answer(target);
        require(rig.engine.patternTransferStatus().state == engine::PatternTransferState::Verified
                    && rig.engine.patternTransferStatus().sentMessages == 5,
                "196-byte full transfer was not live-verified");

        Rig unconfirmed;
        unconfirmed.connect(false);
        const auto noIdentityBefore = unconfirmed.transport.sent().size();
        require(!unconfirmed.engine.requestPatternRead(34)
                    && unconfirmed.transport.sent().size() == noIdentityBefore,
                "pattern RQ1 sent without confirmed identity");
    });

    run("R2/direct SysEx evidence: live and persistence checks fail independently", [] {
        const auto root = std::filesystem::temp_directory_path() / "tb3-sysex-probe-evidence-test";
        std::filesystem::remove_all(root);
        const auto before = root / "before";
        const auto live = root / "live";
        const auto cold = root / "cold";
        std::filesystem::create_directories(before);
        std::filesystem::create_directories(live);
        std::filesystem::create_directories(cold);
        PrmDocument initial;
        initial.lastStep = 7;
        initial.gateWidth = 67;
        initial.patch = -1;
        for (auto& step : initial.steps) step = {36, 0, 0, 0};
        auto changed = initial;
        changed.steps[0].pitch = 37;
        for (int slot = 1; slot <= 64; ++slot) {
            std::ofstream(prmPath(before, slot), std::ios::binary) << serializePrm(initial);
            std::ofstream(prmPath(live, slot), std::ios::binary) << serializePrm(slot == 34 ? changed : initial);
            std::ofstream(prmPath(cold, slot), std::ios::binary) << serializePrm(slot == 34 ? changed : initial);
        }
        auto evidence = evaluateSysexPitchProbeEvidence(before, live, cold, 37);
        require(evidence.passed && evidence.checks.size() == 5, "valid SysEx pitch evidence rejected");
        auto extra = changed;
        extra.steps[0].field4 = 1;
        std::ofstream(prmPath(live, 34), std::ios::binary) << serializePrm(extra);
        evidence = evaluateSysexPitchProbeEvidence(before, live, cold, 37);
        require(!evidence.passed && std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) {
                    return c.id == "live_target_only" && !c.passed; }), "extra live field change accepted");
        std::ofstream(prmPath(live, 34), std::ios::binary) << serializePrm(changed);
        auto neighbour = initial;
        neighbour.steps[0].pitch = 40;
        std::ofstream(prmPath(cold, 35), std::ios::binary) << serializePrm(neighbour);
        evidence = evaluateSysexPitchProbeEvidence(before, live, cold, 37);
        require(!evidence.passed && std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) {
                    return c.id == "cold_neighbours" && !c.passed; }), "cold neighbour change accepted");
        std::ofstream(prmPath(cold, 35), std::ios::binary) << serializePrm(initial);
        std::ofstream(prmPath(cold, 34), std::ios::binary) << serializePrm(initial);
        evidence = evaluateSysexPitchProbeEvidence(before, live, cold, 37);
        require(!evidence.passed && std::any_of(evidence.checks.begin(), evidence.checks.end(), [](const auto& c) {
                    return c.id == "persistent_target" && !c.passed; }), "lost cold persistence accepted");
        std::filesystem::remove_all(root);
    });
}

void playbackTests() {
    run("I1/playback without release switch = 0 bytes (identity confirmed)", [] {
        Rig rig;
        rig.connect(true);
        require(rig.engine.writesAllowed(), "precondition: identity confirmed");
        const auto before = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        const auto outcome = player.play(pattern("n36 n38 n40 n41"), at(0));
        require(!outcome.started && outcome.refusal == PlayRefusal::NotReleased, "play started without release");
        for (int ms = 0; ms <= 3000; ms += 5) player.tick(at(ms));
        player.panic();
        player.stop();
        require(rig.transport.sent().size() == before, "bytes left without the release switch");
        require(!rig.engine.patternPlaybackActive(), "engine marked playback without release");
    });

    run("I1/playback without confirmed identity = 0 bytes (switch released)", [] {
        Rig rig;
        rig.connect(false);
        require(!rig.engine.writesAllowed(), "precondition: identity unconfirmed");
        const auto before = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        const auto outcome = player.play(pattern("n36 n38 n40 n41"), at(0));
        require(!outcome.started && outcome.refusal == PlayRefusal::EngineRefused, "play started without identity");
        require(outcome.message.find("Identity") != std::string::npos, "refusal does not name the identity");
        for (int ms = 0; ms <= 3000; ms += 5) player.tick(at(ms));
        player.panic();
        require(rig.transport.sent().size() == before, "bytes left without a confirmed identity");
    });

    run("I1/playback without connection = 0 bytes and a clear refusal", [] {
        Rig rig;
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        const auto outcome = player.play(pattern("n36"), at(0));
        require(!outcome.started && outcome.message.find("Verbindung") != std::string::npos, "no refusal text");
        require(rig.transport.sent().empty(), "bytes without a connection");
    });

    run("I1/playback: every Note On gets its Note Off, channel 2, stop sends All Notes Off", [] {
        Rig rig;
        rig.connect();
        const auto start = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 n38a t n40s n43 r n36 r"), at(0)).started, "play refused");
        require(rig.engine.patternPlaybackActive(), "engine not in playback");
        for (int ms = 0; ms <= 2600; ms += 3) player.tick(at(ms)); // > 2 loops at 120 BPM (1000 ms per loop)
        player.stop();
        const auto out = since(rig.transport.sent(), start);
        require(std::count_if(out.begin(), out.end(), isNoteOn) >= 10, "too few notes played");
        for (const auto& m : out) {
            require(!isSysEx(m), "SysEx during pattern playback");
            require(isNoteOn(m) || isNoteOff(m) || isAllNotesOff(m), "unexpected message during playback");
            require((m[0] & 0x0f) == 1, "not on MIDI channel 2");
        }
        require(std::any_of(out.begin(), out.end(), [](const Bytes& m) { return isNoteOn(m) && m[2] == 127; }),
                "accent velocity missing");
        require(openNotes(out) == 0, "hanging note after stop");
        require(isAllNotesOff(out.back()), "stop does not end with All Notes Off");
        require(player.soundingNotes() == 0 && player.queuedEvents() == 0, "player keeps state after stop");
        require(!rig.engine.patternPlaybackActive(), "engine still in playback after stop");
        require(player.notesOn() == player.notesOff(), "note on/off counts differ");
    });

    run("I1/stop in the middle of a note sends its Note Off at once", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 t t t"), at(0)).started, "play refused");
        player.tick(at(10));
        require(player.soundingNotes() == 1, "note not sounding");
        const auto before = rig.transport.sent().size();
        player.stop();
        const auto out = since(rig.transport.sent(), before);
        require(out.size() == 2 && isNoteOff(out[0]) && out[0][1] == 36 && isAllNotesOff(out[1]),
                "stop did not send Note Off + All Notes Off");
        for (int ms = 20; ms < 3000; ms += 5) player.tick(at(ms));
        require(rig.transport.sent().size() == before + 2, "events after stop (old queue)");
    });

    run("I1/panic sends Note Off, All Notes Off and All Sound Off", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 t t t"), at(0)).started, "play refused");
        player.tick(at(10));
        const auto before = rig.transport.sent().size();
        player.panic();
        const auto out = since(rig.transport.sent(), before);
        require(out.size() == 3 && isNoteOff(out[0]) && isAllNotesOff(out[1]) && isAllSoundOff(out[2]),
                "panic messages wrong");
        require(!player.playing() && player.lastStopReason() == StopReason::Panic, "panic did not stop");
    });

    run("MIDI-Fallback/one pass emits CC102/103, five Note Ons and no second loop", [] {
        Rig rig;
        rig.connect();
        const auto start = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.playRecordingPass(recordingProbePattern(), 0, at(0)).started, "recording pass refused");
        require(rig.transport.sent().size() == start, "recording pass emitted before the controller could send FA");
        for (int ms = 0; ms <= 1700; ms += 5) player.tick(at(ms));
        const auto out = since(rig.transport.sent(), start);
        require(std::count_if(out.begin(), out.end(), isNoteOn) == 5, "probe did not emit exactly five Note Ons");
        require(std::count_if(out.begin(), out.end(), isNoteOff) == 5, "probe did not emit exactly five Note Offs");
        require(std::count_if(out.begin(), out.end(), [](const Bytes& m) {
                    return m.size() == 3 && m[0] == 0xb1 && (m[1] == 102 || m[1] == 103); }) == 16,
                "probe did not emit exactly two articulation CCs per step");
        require(std::count_if(out.begin(), out.end(), [](const Bytes& m) { return m == Bytes {0xb1, 102, 127}; }) == 1,
                "Slide CC102 must be set only at Step 6");
        require(std::count_if(out.begin(), out.end(), [](const Bytes& m) { return m == Bytes {0xb1, 103, 127}; }) == 1,
                "Accent CC103 must be set only at Step 5");
        require(std::all_of(out.begin(), out.end(), [](const Bytes& m) { return !isNoteOn(m) || m[2] == 64; }),
                "recording probe must isolate CC103 from accent velocity");
        require(std::none_of(out.begin(), out.end(), isSysEx), "recording probe sent SysEx");
        require(!player.playing() && player.recordingPassComplete() && player.queuedEvents() == 0,
                "one-pass recording did not stop exactly once");
        require(player.skippedLate() == 0 && player.notesOn() == player.notesOff(), "recording pass timing or Note Off mismatch");
        const auto count = rig.transport.sent().size();
        for (int ms = 1705; ms <= 4000; ms += 5) player.tick(at(ms));
        require(rig.transport.sent().size() == count, "recording pass looped or replayed");
    });

    run("I1/no pattern-memory write: playback never sends SysEx, engine rejects DT1/RQ1/other messages", [] {
        Rig rig;
        rig.connect();
        const auto start = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36a n38s n40 t n43 r n31 n33s"), at(0)).started, "play refused");
        for (int ms = 0; ms <= 4000; ms += 4) player.tick(at(ms));
        player.panic();
        const auto out = since(rig.transport.sent(), start);
        require(std::none_of(out.begin(), out.end(), isSysEx), "SysEx sent by pattern playback");
        // Direct attempts through the pattern send path: all rejected, nothing sent.
        const auto beforeAttack = rig.transport.sent().size();
        const auto rejectedBefore = rig.engine.patternMessagesRejected();
        const Bytes one {0x01};
        const std::vector<Bytes> forbidden {
            tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, tb3::protocol::Address {{0x10, 0x00, 0x00, 0x00}}, one),
            tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, tb3::protocol::Address {{0x10, 0x00, 0x00, 0x00}}, 16),
            {0xf0, 0x41, 0x10, 0xf7},
            {0xc1, 0x05},             // program change
            {0xb1, 74, 64},           // parameter CC: editor path only
            {0xb1, 123, 1},           // all notes off with a value
            {0xe1, 0x00, 0x40},       // pitch bend
            {0x91, 0x80, 0x40},       // data byte out of range
            {0x91, 36},               // short
            {0xf8},                   // MIDI Clock is never generated
            {0xfb},                   // Continue is not part of the transport contract
        };
        for (const auto& frame : forbidden) require(!rig.engine.sendPatternMessage(frame), "forbidden frame accepted");
        require(rig.transport.sent().size() == beforeAttack, "forbidden frame reached the transport");
        require(rig.engine.patternMessagesRejected() == rejectedBefore + forbidden.size(), "rejections not counted");
        // The fake counts every CC and every DT1 as a write: only the channel-mode offs may appear.
        const auto modeOffs = static_cast<std::size_t>(std::count_if(out.begin(), out.end(), [](const Bytes& m) {
            return isAllNotesOff(m) || isAllSoundOff(m); }));
        require(rig.transport.writeCount() == modeOffs, "a parameter CC or DT1 write was counted by the fake transport");
        // A Note On outside an active playback is rejected as well.
        const Bytes noteOn {0x91, 36, 100};
        require(!rig.engine.sendPatternMessage(noteOn), "Note On accepted without active playback");
    });

    run("I1/transfer lock: Send and read cycles blocked while playing, allowed after stop", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 n38 n40 n41"), at(0)).started, "play refused");
        const auto patch = rig.engine.captureCurrentPatch("p", "P");
        const auto before = rig.transport.sent().size();
        rig.engine.setPatchSendReleased(true); // the playback lock is under test, not the G2 send lock
        const auto progress = rig.engine.sendToDevice(patch);
        require(progress.incomplete && progress.sentMessages == 0, "Send not blocked during playback");
        // The block must come from the playback lock itself, not from a later preflight rejection.
        const auto events = rig.log.snapshot();
        require(std::any_of(events.begin(), events.end(), [](const auto& e) {
                    return e.decoded.find("Send blocked before first write: pattern playback running") != std::string::npos; }),
                "Send was not refused by the playback lock");
        require(std::none_of(events.begin(), events.end(), [](const auto& e) {
                    return e.decoded.find("preflight") != std::string::npos; }),
                "Send reached the preflight during playback");
        rig.engine.startInitialRead();
        require(rig.engine.connectionState() != studio::core::ConnectionState::Reading, "read cycle started");
        require(rig.transport.sent().size() == before, "transfer bytes during playback");
        player.stop();
        const auto afterStop = rig.transport.sent().size();
        rig.engine.startInitialRead();
        require(rig.engine.connectionState() == studio::core::ConnectionState::Reading, "read blocked after stop");
        require(rig.transport.sent().size() > afterStop, "no RQ1 after stop");
        // ...and play is refused while that read cycle runs.
        const auto outcome = player.play(pattern("n36"), at(5000));
        require(!outcome.started && outcome.refusal == PlayRefusal::EngineRefused, "play during a transfer");
        rig.drainReads();
        require(player.play(pattern("n36"), at(6000)).started, "play refused after the transfer");
        player.stop();
    });

    run("S1/5.4+5.5: Decay writes and Verify-RQ1 run during playback; general reads stay blocked", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 n38 n40 n41"), at(0)).started, "play refused");
        const auto& decay = rig.engine.registry().byId("patch-decay");
        const int original = rig.state.get("patch-decay").workingValue.value_or(0);
        const auto beforeWrites = rig.transport.sent().size();
        require(rig.engine.userSet("patch-decay", original == 62 ? 63 : 62), "Decay change rejected during playback");
        require(rig.engine.userSet("patch-decay", original), "Decay restore rejected during playback");
        const auto afterWrites = since(rig.transport.sent(), beforeWrites);
        require(afterWrites.size() == 2
                    && afterWrites[0] == tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId,
                                                                  decay.storedEndpoint->address,
                                                                  decay.encodeValue(original == 62 ? 63 : 62))
                    && afterWrites[1] == tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId,
                                                                  decay.storedEndpoint->address,
                                                                  decay.encodeValue(original)),
                "Decay did not produce exactly the two deliberate DT1 writes");

        const auto beforeBlockedReads = rig.transport.sent().size();
        rig.engine.startInitialRead();
        rig.engine.readBlock(tb3::protocol::BlockId::Patch, tb3::engine::RequestKind::ReadBlock);
        require(rig.transport.sent().size() == beforeBlockedReads && player.playing(),
                "Receive/Read-all/manual read sent RQ1 or stopped playback");
        rig.engine.tick(Clock::now() + rig.engine.timingPolicy().verifyQuietWindow + std::chrono::milliseconds(20));
        const auto pending = rig.engine.pendingRequest();
        require(pending && pending->kind == tb3::engine::RequestKind::VerifyBlock
                    && pending->block == tb3::protocol::BlockId::Patch,
                "single-write Verify-RQ1 was blocked by the general playback read lock");
        require(rig.transport.sent().back() == tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId,
                                                                        pending->address, pending->size),
                "Verify request bytes differ");
        rig.drainReads();
        require(rig.state.get("patch-decay").workingValue == std::optional(original) && player.playing(),
                "restore/verify changed the value or interrupted playback");
        player.stop();
        require(openNotes(rig.transport.sent()) == 0, "hanging note after Decay restore");
    });

    run("I1/mixed: pattern plays + editor CC + disconnect with waiting events -> no replay after reconnect", [] {
        Rig rig;
        rig.connect();
        const auto start = rig.transport.sent().size();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 t n38 t n40 t n41 t"), at(0)).started, "play");
        for (int ms = 0; ms <= 400; ms += 5) player.tick(at(ms));
        // An allowed editor change while the pattern plays goes out on its own path.
        require(rig.engine.userSet("cutoff", 90), "editor change rejected during playback");
        const auto withCc = since(rig.transport.sent(), start);
        require(std::any_of(withCc.begin(), withCc.end(), [](const Bytes& m) {
                    return m.size() == 3 && m[0] == 0xb1 && m[1] == 74 && m[2] == 90; }),
                "editor CC missing during playback");
        for (int ms = 405; ms <= 520; ms += 5) player.tick(at(ms));
        require(player.soundingNotes() == 1 && player.queuedEvents() > 0, "precondition: note sounding, queue waiting");
        rig.transport.simulateDisconnect();
        const auto atDisconnect = rig.transport.sent().size();
        for (int ms = 525; ms <= 3000; ms += 5) player.tick(at(ms));
        require(!player.playing() && player.lastStopReason() == StopReason::Disconnected, "playback survived disconnect");
        require(player.droppedOnDisconnect() > 0 && player.queuedEvents() == 0, "waiting events not discarded");
        require(rig.transport.sent().size() == atDisconnect, "bytes after the disconnect");
        require(player.cleanupPending(), "no cleanup marked for the sounding note");
        // Reconnect: the old queue is never replayed; only one cleanup All Notes Off.
        rig.connect();
        const auto afterReconnect = rig.transport.sent().size();
        for (int ms = 3000; ms <= 8000; ms += 5) player.tick(at(ms));
        const auto out = since(rig.transport.sent(), afterReconnect);
        require(out.size() == 1 && isAllNotesOff(out[0]), "after reconnect: expected exactly one All Notes Off");
        require(!player.playing() && !rig.engine.patternPlaybackActive(), "playback resumed after reconnect");
        require(!player.cleanupPending(), "cleanup sent twice");
    });

    run("I1/mixed: new connection (connect while playing) ends playback without replay", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 n38 n40 n41"), at(0)).started, "play");
        player.tick(at(10));
        rig.connect();
        const auto before = rig.transport.sent().size();
        for (int ms = 15; ms <= 2000; ms += 5) player.tick(at(ms));
        const auto out = since(rig.transport.sent(), before);
        require(std::none_of(out.begin(), out.end(), isNoteOn), "Note On after a new connection");
        require(!player.playing(), "still playing in a new session");
    });

    run("I1/locking the release switch while playing stops with Note Offs", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 t t t"), at(0)).started, "play");
        player.tick(at(5));
        const auto before = rig.transport.sent().size();
        player.setHardwarePlaybackReleased(false);
        const auto out = since(rig.transport.sent(), before);
        require(!player.playing() && player.lastStopReason() == StopReason::Locked, "lock did not stop");
        require(openNotes(since(rig.transport.sent(), 0)) == 0 && !out.empty(), "hanging note after lock");
    });

    run("I1/stalled tick: no burst, late Note Ons skipped with their Note Offs", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 n38 n40 n41 n43 n45 n46 n48"), at(0)).started, "play");
        const auto start = rig.transport.sent().size();
        player.tick(at(10000)); // 10 s stall = 10 loops
        const auto out = since(rig.transport.sent(), start);
        // At most the notes inside the 250 ms late window (2 of 8 at 125 ms per step) are sent.
        require(std::count_if(out.begin(), out.end(), isNoteOn) <= 3, "burst of late notes");
        require(player.skippedLate() > 0, "late notes not counted");
        for (int ms = 10000; ms <= 12000; ms += 5) player.tick(at(ms));
        player.stop();
        require(openNotes(since(rig.transport.sent(), start)) == 0, "hanging note after stall");
    });

    run("I1/pattern change while playing takes effect at the next loop", [] {
        Rig rig;
        rig.connect();
        PatternPlayer player(rig.engine, 2);
        player.setHardwarePlaybackReleased(true);
        require(player.play(pattern("n36 r r r"), at(0)).started, "play");
        player.tick(at(10));
        player.updatePattern(pattern("n50 r r r"));
        const auto before = rig.transport.sent().size();
        for (int ms = 15; ms <= 2600; ms += 5) player.tick(at(ms));
        player.stop();
        const auto out = since(rig.transport.sent(), before);
        std::vector<int> pitches;
        for (const auto& m : out) if (isNoteOn(m)) pitches.push_back(m[1]);
        require(!pitches.empty() && pitches.front() == 50, "next loop still started with the old pattern");
        require(std::find(pitches.begin(), pitches.end(), 36) == pitches.end(), "stale Note On from the replaced loop");
        require(std::find(pitches.begin(), pitches.end(), 50) != pitches.end(), "new pattern never played");
    });

    run("I1/shutdown: destroying a playing player sends Note Offs, no callback afterwards", [] {
        Rig rig;
        rig.connect();
        std::size_t before = 0;
        {
            PatternPlayer player(rig.engine, 2);
            player.setHardwarePlaybackReleased(true);
            require(player.play(pattern("n36 t t t"), at(0)).started, "play");
            player.tick(at(5));
            before = rig.transport.sent().size();
        }
        require(openNotes(since(rig.transport.sent(), 0)) == 0, "hanging note after shutdown");
        require(rig.transport.sent().size() > before, "no Note Off at shutdown");
        require(!rig.engine.patternPlaybackActive(), "engine still in playback after shutdown");
    });
}


void externalClockTests() {
    run("UX-007/ExternalClock: edges, position, tempo window, signal timeout, SPP, reset", [] {
        ExternalClock clock;
        const auto t0 = Clock::now();
        const auto interval = std::chrono::microseconds(20833); // 120 BPM
        auto t = t0;
        const auto send = [&](std::uint8_t byte) { const std::uint8_t b[1] {byte}; clock.onMessage(b, t); };
        for (int i = 0; i < 30; ++i) { t += interval; send(0xf8); }
        auto s = clock.snapshot(t);
        require(s.signal && !s.running && s.position == -1 && std::abs(s.bpm - 120.0) < 0.5, "idle clock: signal and tempo only");
        send(0xfa);
        for (int i = 0; i < 6; ++i) { t += interval; send(0xf8); }
        s = clock.snapshot(t);
        require(s.running && s.position == 5 && s.startCount == 1, "first F8 after FA must be position 0");
        send(0xfc);
        for (int i = 0; i < 6; ++i) { t += interval; send(0xf8); }
        s = clock.snapshot(t);
        require(!s.running && s.position == 5 && s.stopCount == 1, "F8 while stopped moved the position");
        send(0xfb);
        t += interval; send(0xf8);
        require(clock.snapshot(t).position == 6 && clock.snapshot(t).continueCount == 1, "continue did not resume");
        // tempo change is followed within one beat
        for (int i = 0; i < 25; ++i) { t += interval * 2; send(0xf8); }
        require(std::abs(clock.snapshot(t).bpm - 60.0) < 0.5, "tempo change not followed");
        // Song Position Pointer only while stopped
        send(0xfc);
        const std::uint8_t spp[3] {0xf2, 4, 0};
        clock.onMessage(spp, t);
        t += interval; send(0xf8);
        send(0xfb);
        t += interval; send(0xf8);
        require(clock.snapshot(t).position == 24, "SPP 4 (=24 clocks): the next running F8 lands on position 24");
        const std::uint8_t other[3] {0x90, 60, 100};
        const auto before = clock.snapshot(t).clocks;
        clock.onMessage(other, t);
        require(clock.snapshot(t).clocks == before, "non-realtime message counted");
        require(!clock.snapshot(t + std::chrono::milliseconds(600)).signal, "signal did not time out");
        clock.reset();
        s = clock.snapshot(t);
        require(!s.signal && !s.running && s.position == -1 && s.bpm == 0.0, "reset left stale state");
    });
}

} // namespace

int main() {
    try {
        modelTests();
        prmTests();
        sysexTests();
        playbackTests();
        externalClockTests();
        std::cout << "PASS pattern core tests (" << passed << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
