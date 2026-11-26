#pragma once

// I1: software pattern model for the embedded Pattern Lab (generator V5).
// This is a SOFTWARE pattern editor model. Nothing here addresses the TB-3's
// internal pattern memory: no SysEx, no DT1/RQ1, no pattern addresses.
// The wire form is the Pattern-DTO v1 (apl-pattern v1, contract K0); the
// JSON conversion lives in the app layer (juce::JSON). This header is pure C++.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tb3::pattern {

// Contract v1 limits (K0 REVIEW E4).
inline constexpr int minPatternLength = 1;
inline constexpr int maxPatternLength = 64;
inline constexpr int minStepsPerBeat = 1;
inline constexpr int maxStepsPerBeat = 16;
inline constexpr double maxTempoBpm = 1000.0;
inline constexpr double defaultTempoBpm = 130.0;

struct PatternStep {
    char e { 'r' };   // 'n' note, 't' tie, 'r' rest
    int p { 36 };     // MIDI note 0..127 (kept latently on ties and rests)
    bool a { false }; // accent
    bool s { false }; // slide at the source step
};

struct PatternData {
    std::vector<PatternStep> steps;
    int stepsPerBeat { 4 };
    double tempoBpm { defaultTempoBpm };
};

// Same rules as validatePatternDto (generator src/bridge/dto.ts). Returns the
// first problem or nullopt.
[[nodiscard]] std::optional<std::string> validate(const PatternData& pattern);

// A sounding note derived from the step array (port of core/events.ts).
struct NoteEvent {
    int on {};    // onset step
    int dur {};   // 1 + following ties
    int pitch {};
    bool acc {};
    bool sl {};   // effective slide: slide flag in the tie chain AND next sounding step is a note
};
[[nodiscard]] std::vector<NoteEvent> events(const PatternData& pattern);

// Playback profile. Defaults follow the generator's "tb03" SMF profile
// (64/127, gate 50 %, slide overlap 10 %, 96 ppq) WITHOUT the slide CC#102:
// native playback emits Note On/Off only (slide = legato overlap).
struct PlaybackProfile {
    int ppq { 96 };
    int velocityNormal { 64 };
    int velocityAccent { 127 };
    double gate { 0.5 };
    double slideOverlap { 0.1 };
};

struct ScheduledNote {
    int onTick {};
    int offTick {};
    int pitch {};
    int velocity {};
};

// Notes of ONE loop for continuous looping playback, ticks relative to the
// loop start (offTick may exceed the loop length for a slide into the next
// loop). Port of buildNotes(p, prof, 2) from io/midiExport.ts, loop 0 only.
[[nodiscard]] std::vector<ScheduledNote> buildLoopNotes(const PatternData& pattern,
                                                        const PlaybackProfile& profile = {});
[[nodiscard]] int ticksPerStep(const PlaybackProfile& profile = {});
// Step duration in milliseconds from the DTO tempo and stepsPerBeat.
[[nodiscard]] double stepMilliseconds(const PatternData& pattern);

} // namespace tb3::pattern
