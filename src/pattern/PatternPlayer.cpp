#include "tb3/pattern/PatternPlayer.h"

#include <algorithm>
#include <array>

namespace tb3::pattern {

std::string toString(StopReason reason) {
    switch (reason) {
        case StopReason::None: return "none";
        case StopReason::User: return "stop";
        case StopReason::Panic: return "panic";
        case StopReason::Disconnected: return "disconnected";
        case StopReason::Shutdown: return "shutdown";
        case StopReason::Locked: return "playback switch locked";
    }
    return "unknown";
}

PatternPlayer::PatternPlayer(engine::Tb3Engine& engine, std::uint8_t oneBasedChannel, PlaybackProfile profile)
    : engine_(engine), channel_(static_cast<std::uint8_t>(std::clamp<int>(oneBasedChannel, 1, 16))),
      profile_(profile) {}

PatternPlayer::~PatternPlayer() { stop(StopReason::Shutdown); }

std::size_t PatternPlayer::soundingNotes() const {
    std::size_t count = 0;
    for (const auto& [pitch, open] : sounding_) count += static_cast<std::size_t>(open);
    return count;
}

void PatternPlayer::setHardwarePlaybackReleased(bool released, Clock::time_point) {
    released_ = released;
    if (!released_) {
        cleanupPending_ = false;
        if (playing_) stop(StopReason::Locked);
    }
}

double PatternPlayer::elapsedMs(Clock::time_point now) const {
    return std::chrono::duration<double, std::milli>(now - startedAt_).count();
}

PlayOutcome PatternPlayer::play(const PatternData& pattern, Clock::time_point now) {
    return start(pattern, 0, false, now);
}

PlayOutcome PatternPlayer::playRecordingPass(const PatternData& pattern, int leadInSteps, Clock::time_point now) {
    if (pattern.steps.size() > 32)
        return {false, PlayRefusal::InvalidPattern, "Externe MIDI-Aufnahme ist auf 32 Steps begrenzt"};
    if (pattern.stepsPerBeat != 3 && pattern.stepsPerBeat != 4)
        return {false, PlayRefusal::InvalidPattern, "Externe MIDI-Aufnahme verlangt 3 oder 4 Steps pro Viertelnote"};
    if (leadInSteps < 0 || leadInSteps > 16)
        return {false, PlayRefusal::InvalidPattern, "Vorzähler außerhalb 0..16 Steps"};
    return start(pattern, leadInSteps, true, now);
}

PlayOutcome PatternPlayer::start(const PatternData& pattern, int leadInSteps, bool recording, Clock::time_point now) {
    if (!released_)
        return {false, PlayRefusal::NotReleased,
                "Hardware-Playback ist gesperrt (Freigabe nur f\xC3\xBCr diese Sitzung)"};
    if (pattern.steps.empty()) return {false, PlayRefusal::NoPattern, "kein Pattern vorhanden"};
    if (const auto problem = validate(pattern)) return {false, PlayRefusal::InvalidPattern, *problem};
    if (playing_) stop(StopReason::User);
    if (const auto refusal = engine_.beginPatternPlayback())
        return {false, PlayRefusal::EngineRefused, *refusal};
    current_ = pattern;
    nextPattern_.reset();
    playing_ = true;
    recordingPass_ = recording;
    recordingPassComplete_ = false;
    lastStopReason_ = StopReason::None;
    cleanupPending_ = false;
    startedAt_ = now;
    generation_ = engine_.connectionGeneration();
    nextLoop_ = 0;
    nextLoopStartMs_ = static_cast<double>(leadInSteps) * stepMilliseconds(current_);
    lastElapsedMs_ = 0.0;
    queue_.clear();
    skippedNotes_.clear();
    scheduleLoop();
    if (!recording) tick(now);
    return {playing_, playing_ ? PlayRefusal::None : PlayRefusal::EngineRefused, playing_ ? "" : "Playback abgebrochen"};
}

void PatternPlayer::updatePattern(const PatternData& pattern) {
    if (recordingPass_ || validate(pattern)) return;
    if (!playing_) {
        current_ = pattern;
        return;
    }
    nextPattern_ = pattern;
    const double loopMs = static_cast<double>(current_.steps.size()) * stepMilliseconds(current_);
    const double boundary = nextLoopStartMs_ - loopMs;
    if (boundary < lastElapsedMs_) return;
    std::set<std::uint64_t> replacedNotes;
    for (const auto& [key, event] : queue_)
        if (event.kind == Event::Kind::NoteOn && key.timeMs >= boundary) replacedNotes.insert(event.noteId);
    for (auto it = queue_.begin(); it != queue_.end();) {
        if ((it->second.kind == Event::Kind::NoteOn && it->first.timeMs >= boundary)
            || (it->second.kind == Event::Kind::NoteOff && replacedNotes.contains(it->second.noteId)))
            it = queue_.erase(it);
        else
            ++it;
    }
    nextLoopStartMs_ = boundary;
    --nextLoop_;
}

void PatternPlayer::scheduleLoop() {
    if (recordingPass_ && nextLoop_ > 0) return;
    if (nextPattern_) {
        current_ = *nextPattern_;
        nextPattern_.reset();
    }
    const double tickMs = stepMilliseconds(current_) / static_cast<double>(ticksPerStep(profile_));
    const double loopStart = nextLoopStartMs_;
    if (recordingPass_) {
        const auto stepMs = stepMilliseconds(current_);
        for (std::size_t i = 0; i < current_.steps.size(); ++i) {
            const auto& step = current_.steps[i];
            const auto at = loopStart + static_cast<double>(i) * stepMs;
            queue_.emplace(Key {at, 0, sequence_++},
                           Event {Event::Kind::Control, 0, step.s ? 127 : 0, 102, 0});
            queue_.emplace(Key {at, 0, sequence_++},
                           Event {Event::Kind::Control, 0, step.a ? 127 : 0, 103, 0});
        }
    }
    for (const auto& note : buildLoopNotes(current_, profile_)) {
        const auto id = nextNoteId_++;
        const auto velocity = recordingPass_ ? profile_.velocityNormal : note.velocity;
        queue_.emplace(Key {loopStart + note.onTick * tickMs, 1, sequence_++},
                       Event {Event::Kind::NoteOn, note.pitch, velocity, 0, id});
        queue_.emplace(Key {loopStart + note.offTick * tickMs, 2, sequence_++},
                       Event {Event::Kind::NoteOff, note.pitch, 0, 0, id});
    }
    nextLoopStartMs_ = loopStart + static_cast<double>(current_.steps.size()) * stepMilliseconds(current_);
    ++nextLoop_;
}

void PatternPlayer::abortWithoutSending(StopReason reason) {
    // The connection is gone or replaced: nothing may be sent into it, and
    // nothing of this playback is kept for a later session.
    droppedOnDisconnect_ += queue_.size();
    if (soundingNotes() > 0) cleanupPending_ = true;
    queue_.clear();
    sounding_.clear();
    skippedNotes_.clear();
    nextPattern_.reset();
    playing_ = false;
    recordingPass_ = false;
    recordingPassComplete_ = false;
    lastStopReason_ = reason;
    engine_.endPatternPlayback();
}

void PatternPlayer::tick(Clock::time_point now) {
    if (!playing_) {
        // One cleanup All Notes Off in a later session, never a Note On.
        if (cleanupPending_ && released_ && engine_.writesAllowed()) {
            const std::array<std::uint8_t, 3> allNotesOff {static_cast<std::uint8_t>(0xb0 | (channel_ - 1)), 123, 0};
            if (engine_.sendPatternMessage(allNotesOff)) cleanupPending_ = false;
        }
        return;
    }
    if (engine_.connectionGeneration() != generation_ || !engine_.writesAllowed() || !engine_.patternPlaybackActive()) {
        abortWithoutSending(StopReason::Disconnected);
        return;
    }
    const double elapsed = elapsedMs(now);
    lastElapsedMs_ = elapsed;
    const double loopMs = static_cast<double>(current_.steps.size()) * stepMilliseconds(current_);
    if (!recordingPass_) {
        // Fell behind by more than a loop (stalled thread): skip whole loops instead of a burst.
        while (nextLoopStartMs_ + loopMs <= elapsed) {
            nextLoopStartMs_ += loopMs;
            ++nextLoop_;
        }
        while (nextLoopStartMs_ <= elapsed + loopMs) scheduleLoop();
    }

    while (!queue_.empty() && queue_.begin()->first.timeMs <= elapsed) {
        const auto [key, event] = *queue_.begin();
        queue_.erase(queue_.begin());
        if (event.kind == Event::Kind::Control) {
            const std::array<std::uint8_t, 3> message {static_cast<std::uint8_t>(0xb0 | (channel_ - 1)),
                                                       static_cast<std::uint8_t>(event.controller),
                                                       static_cast<std::uint8_t>(event.velocity)};
            if (!engine_.sendPatternMessage(message)) {
                abortWithoutSending(StopReason::Disconnected);
                return;
            }
            continue;
        }
        const auto status = static_cast<std::uint8_t>((event.kind == Event::Kind::NoteOn ? 0x90 : 0x80) | (channel_ - 1));
        if (event.kind == Event::Kind::NoteOn) {
            if (elapsed - key.timeMs > lateLimitMs) {
                ++skippedLate_;
                skippedNotes_.push_back(event.noteId);
                continue;
            }
            const std::array<std::uint8_t, 3> message {status, static_cast<std::uint8_t>(event.pitch),
                                                       static_cast<std::uint8_t>(std::clamp(event.velocity, 1, 127))};
            if (!engine_.sendPatternMessage(message)) {
                abortWithoutSending(StopReason::Disconnected);
                return;
            }
            ++sounding_[event.pitch];
            ++notesOn_;
        } else {
            if (const auto skipped = std::find(skippedNotes_.begin(), skippedNotes_.end(), event.noteId);
                skipped != skippedNotes_.end()) {
                skippedNotes_.erase(skipped);
                continue;
            }
            const auto open = sounding_.find(event.pitch);
            if (open == sounding_.end()) continue;
            const std::array<std::uint8_t, 3> message {status, static_cast<std::uint8_t>(event.pitch), 0};
            if (!engine_.sendPatternMessage(message)) {
                abortWithoutSending(StopReason::Disconnected);
                return;
            }
            if (--open->second <= 0) sounding_.erase(open);
            ++notesOff_;
        }
    }
    if (recordingPass_ && elapsed >= nextLoopStartMs_) {
        recordingPassComplete_ = true;
        stop(StopReason::User);
        recordingPassComplete_ = true;
    }
}

void PatternPlayer::sendOffsAndAllNotesOff(bool allSoundOff) {
    const auto ch = static_cast<std::uint8_t>(channel_ - 1);
    for (const auto& [pitch, open] : sounding_) {
        for (int i = 0; i < open; ++i) {
            const std::array<std::uint8_t, 3> off {static_cast<std::uint8_t>(0x80 | ch), static_cast<std::uint8_t>(pitch), 0};
            if (engine_.sendPatternMessage(off)) ++notesOff_;
        }
    }
    sounding_.clear();
    const std::array<std::uint8_t, 3> allNotesOff {static_cast<std::uint8_t>(0xb0 | ch), 123, 0};
    engine_.sendPatternMessage(allNotesOff);
    if (allSoundOff) {
        const std::array<std::uint8_t, 3> soundOff {static_cast<std::uint8_t>(0xb0 | ch), 120, 0};
        engine_.sendPatternMessage(soundOff);
    }
}

void PatternPlayer::stop(StopReason reason) {
    if (!playing_) return;
    if (engine_.connectionGeneration() != generation_ || !engine_.writesAllowed()) {
        abortWithoutSending(StopReason::Disconnected);
        return;
    }
    sendOffsAndAllNotesOff(reason == StopReason::Panic);
    queue_.clear();
    skippedNotes_.clear();
    nextPattern_.reset();
    playing_ = false;
    recordingPass_ = false;
    recordingPassComplete_ = false;
    lastStopReason_ = reason;
    engine_.endPatternPlayback();
}

void PatternPlayer::panic() {
    if (playing_) {
        stop(StopReason::Panic);
        return;
    }
    // Not playing: still allowed as a manual "all off" when writes are allowed.
    if (released_ && engine_.writesAllowed()) sendOffsAndAllNotesOff(true);
    lastStopReason_ = StopReason::Panic;
}

} // namespace tb3::pattern
