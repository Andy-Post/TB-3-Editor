#include "tb3/pattern/PatternModel.h"

#include <cmath>

namespace tb3::pattern {

std::optional<std::string> validate(const PatternData& pattern) {
    const auto n = static_cast<int>(pattern.steps.size());
    if (n < minPatternLength || n > maxPatternLength)
        return "steps: " + std::to_string(n) + " ausserhalb 1..64";
    if (pattern.stepsPerBeat < minStepsPerBeat || pattern.stepsPerBeat > maxStepsPerBeat)
        return "stepsPerBeat ausserhalb 1..16";
    if (!(pattern.tempoBpm > 0.0) || pattern.tempoBpm > maxTempoBpm || !std::isfinite(pattern.tempoBpm))
        return "tempo muss in (0, 1000] liegen";
    for (int i = 0; i < n; ++i) {
        const auto& step = pattern.steps[static_cast<std::size_t>(i)];
        if (step.e != 'n' && step.e != 't' && step.e != 'r')
            return "Step " + std::to_string(i + 1) + ": e muss n/t/r sein";
        if (step.p < 0 || step.p > 127)
            return "Step " + std::to_string(i + 1) + ": p (Note) ausserhalb 0..127";
    }
    return std::nullopt;
}

std::vector<NoteEvent> events(const PatternData& pattern) {
    std::vector<NoteEvent> out;
    const auto n = static_cast<int>(pattern.steps.size());
    int i = 0;
    while (i < n) {
        const auto& s = pattern.steps[static_cast<std::size_t>(i)];
        if (s.e == 'n') {
            int j = i + 1;
            while (j < n && pattern.steps[static_cast<std::size_t>(j)].e == 't') ++j;
            const auto& next = pattern.steps[static_cast<std::size_t>(j % n)];
            bool anySlide = false;
            for (int k = i; k < j; ++k)
                if (pattern.steps[static_cast<std::size_t>(k)].s) anySlide = true;
            out.push_back({i, j - i, s.p, s.a, anySlide && next.e == 'n'});
            i = j;
        } else {
            ++i;
        }
    }
    return out;
}

int ticksPerStep(const PlaybackProfile& profile) { return profile.ppq / 4; }

double stepMilliseconds(const PatternData& pattern) {
    return 60000.0 / (pattern.tempoBpm * static_cast<double>(pattern.stepsPerBeat));
}

std::vector<ScheduledNote> buildLoopNotes(const PatternData& pattern, const PlaybackProfile& profile) {
    // Faithful port of buildNotes(p, prof, loops = 2) (generator io/midiExport.ts);
    // only notes starting in loop 0 are returned, so a slide on the last event
    // overlaps into the following loop exactly as in a two-loop export.
    const int step = ticksPerStep(profile);
    const auto evs = events(pattern);
    const int n = static_cast<int>(pattern.steps.size());
    const int loops = 2;
    std::vector<ScheduledNote> out;
    std::size_t carryIndex = 0;
    bool hasCarry = false;
    const auto round = [](double x) { return static_cast<int>(std::lround(x)); };
    for (int loop = 0; loop < loops; ++loop) {
        const int t0 = loop * n * step;
        for (std::size_t k = 0; k < evs.size(); ++k) {
            const auto& e = evs[k];
            const bool isLast = k == evs.size() - 1;
            const auto& next = evs[(k + 1) % evs.size()];
            const int on = t0 + e.on * step;
            const int gateOff = on + (e.dur - 1) * step + round(step * profile.gate);
            const int slideOff = on + (e.dur - 1) * step + round(step * (1.0 + profile.slideOverlap));
            const bool anotherLoopFollows = loop < loops - 1;
            const bool slideEffective = e.sl && (!isLast || anotherLoopFollows);
            const int nextOn = isLast ? t0 + n * step + next.on * step : t0 + next.on * step;
            const int velocity = e.acc ? profile.velocityAccent : profile.velocityNormal;
            const bool samePitchSlide = slideEffective && next.pitch == e.pitch && !isLast;
            if (isLast && e.sl && next.pitch == e.pitch) {
                if (hasCarry) {
                    out[carryIndex].offTick = gateOff;
                    hasCarry = false;
                } else {
                    out.push_back({on, gateOff, e.pitch, velocity});
                }
                continue;
            }
            if (hasCarry) {
                out[carryIndex].offTick = samePitchSlide ? nextOn : slideEffective ? slideOff : gateOff;
                if (!samePitchSlide) hasCarry = false;
                continue;
            }
            ScheduledNote note {on, gateOff, e.pitch, velocity};
            if (samePitchSlide) {
                note.offTick = nextOn;
                out.push_back(note);
                carryIndex = out.size() - 1;
                hasCarry = true;
            } else {
                if (slideEffective) note.offTick = slideOff;
                out.push_back(note);
            }
        }
    }
    const int loopTicks = n * step;
    std::vector<ScheduledNote> firstLoop;
    for (const auto& note : out)
        if (note.onTick < loopTicks) firstLoop.push_back(note);
    return firstLoop;
}

} // namespace tb3::pattern
