// I1: software pattern model + playback through the shared MIDI owner.
// Fake transport only: no MIDI device is opened, nothing reaches a TB-3.
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"
#include "tb3/pattern/PatternModel.h"
#include "tb3/pattern/PatternPlayer.h"
#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace tb3::pattern;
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

} // namespace

int main() {
    try {
        modelTests();
        playbackTests();
        std::cout << "PASS pattern core tests (" << passed << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
