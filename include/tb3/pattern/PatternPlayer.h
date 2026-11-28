#pragma once

// Software-pattern playback through the shared MIDI owner: continuous looping
// by default, or a confirmed single recording pass with CC102/103 articulation.
// No own port, no own scheduler thread: tick() runs on the engine owner thread
// (the message thread in the app) and hands due Note On/Off messages to
// Tb3Engine::sendPatternMessage. Rules (Auftrag I1 §3.4 / plan §7 I1.1):
//  - play needs the hardware playback release switch (default locked) AND a
//    confirmed TB-3 identity; without both nothing is sent (0 bytes);
//  - every Note On gets its Note Off; stop/panic send Note Off for every
//    sounding note plus All Notes Off (panic also All Sound Off);
//  - a disconnect (or a new connection generation) discards all events not
//    sent yet; after a reconnect nothing is replayed (stays stopped);
//  - whole-patch Send and general reads are blocked by the engine while playback
//    runs; deliberate single-value writes and their Verify-RQ1 remain allowed.

#include "tb3/engine/Tb3Engine.h"
#include "tb3/pattern/PatternModel.h"

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <set>
#include <vector>

namespace tb3::pattern {

enum class PlayRefusal { None, NotReleased, NoPattern, InvalidPattern, EngineRefused };
enum class StopReason { None, User, Panic, Disconnected, Shutdown, Locked };
[[nodiscard]] std::string toString(StopReason reason);

struct PlayOutcome {
    bool started { false };
    PlayRefusal refusal { PlayRefusal::None };
    std::string message;
};

class PatternPlayer {
public:
    using Clock = std::chrono::steady_clock;

    PatternPlayer(engine::Tb3Engine& engine, std::uint8_t oneBasedChannel, PlaybackProfile profile = {});
    ~PatternPlayer();
    PatternPlayer(const PatternPlayer&) = delete;
    PatternPlayer& operator=(const PatternPlayer&) = delete;

    // The separate hardware playback switch (Andy 14.11.: locked by default,
    // never persisted). Locking it while playing stops the playback.
    void setHardwarePlaybackReleased(bool released, Clock::time_point now = Clock::now());
    [[nodiscard]] bool hardwarePlaybackReleased() const { return released_; }

    PlayOutcome play(const PatternData& pattern, Clock::time_point now = Clock::now());
    PlayOutcome playRecordingPass(const PatternData& pattern, int leadInSteps = 4,
                                  Clock::time_point now = Clock::now());
    // A changed pattern while playing takes effect at the next loop boundary.
    void updatePattern(const PatternData& pattern);
    void stop(StopReason reason = StopReason::User);
    void panic();
    void tick(Clock::time_point now = Clock::now());

    [[nodiscard]] bool playing() const { return playing_; }
    [[nodiscard]] bool recordingPass() const { return recordingPass_; }
    [[nodiscard]] bool recordingPassComplete() const { return recordingPassComplete_; }
    [[nodiscard]] StopReason lastStopReason() const { return lastStopReason_; }
    [[nodiscard]] std::size_t queuedEvents() const { return queue_.size(); }
    [[nodiscard]] std::size_t soundingNotes() const;
    [[nodiscard]] std::uint64_t droppedOnDisconnect() const { return droppedOnDisconnect_; }
    [[nodiscard]] std::uint64_t notesOn() const { return notesOn_; }
    [[nodiscard]] std::uint64_t notesOff() const { return notesOff_; }
    [[nodiscard]] std::uint8_t channel() const { return channel_; }
    [[nodiscard]] std::uint64_t skippedLate() const { return skippedLate_; }
    // Set when a disconnect aborted while notes were sounding: the next session
    // with writes allowed (and the switch released) gets ONE All Notes Off as a
    // cleanup. This is never a replay: no Note On is ever sent for it.
    [[nodiscard]] bool cleanupPending() const { return cleanupPending_; }

    // Note Ons more than this late (e.g. after a stalled message thread) are
    // skipped together with their Note Off instead of being sent in a burst.
    static constexpr double lateLimitMs = 250.0;

private:
    struct Key {
        double timeMs {};
        int order {}; // note-on of a slide target (1) precedes the note-off of its source (2)
        std::uint64_t sequence {};
        bool operator<(const Key& other) const {
            return std::tie(timeMs, order, sequence) < std::tie(other.timeMs, other.order, other.sequence);
        }
    };
    struct Event {
        enum class Kind { NoteOn, NoteOff, Control } kind { Kind::NoteOn };
        int pitch {};
        int velocity {};
        int controller {};
        std::uint64_t noteId {};
    };

    PlayOutcome start(const PatternData& pattern, int leadInSteps, bool recording,
                      Clock::time_point now);
    void scheduleLoop();
    void sendOffsAndAllNotesOff(bool allSoundOff);
    void abortWithoutSending(StopReason reason);
    [[nodiscard]] double elapsedMs(Clock::time_point now) const;

    engine::Tb3Engine& engine_;
    std::uint8_t channel_;
    PlaybackProfile profile_;
    bool released_ { false };
    bool playing_ { false };
    bool recordingPass_ { false };
    bool recordingPassComplete_ { false };
    StopReason lastStopReason_ { StopReason::None };
    PatternData current_;
    std::optional<PatternData> nextPattern_;
    Clock::time_point startedAt_ {};
    std::uint64_t generation_ { 0 };
    std::uint64_t nextLoop_ { 0 };
    double nextLoopStartMs_ { 0.0 };
    double lastElapsedMs_ { 0.0 };
    std::uint64_t sequence_ { 0 };
    std::map<Key, Event> queue_;
    std::map<int, int> sounding_; // pitch -> open Note On count
    std::uint64_t droppedOnDisconnect_ { 0 };
    std::uint64_t notesOn_ { 0 };
    std::uint64_t notesOff_ { 0 };
    std::uint64_t skippedLate_ { 0 };
    std::uint64_t nextNoteId_ { 1 };
    std::vector<std::uint64_t> skippedNotes_;
    bool cleanupPending_ { false };
};

} // namespace tb3::pattern
