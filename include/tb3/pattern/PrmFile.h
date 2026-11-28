#pragma once

#include "tb3/pattern/PatternModel.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace tb3::pattern {

struct PrmStep {
    int pitch {};
    int field2 {};
    int field3 {};
    int field4 {};
    bool operator==(const PrmStep&) const = default;
};

struct PrmDocument {
    int triplet {};
    int lastStep {};
    int gateWidth {};
    std::array<PrmStep, 32> steps {};
    int bank {};
    int patch {};
    std::string lineEnding { "\n" };
    bool trailingNewline { true };
    bool operator==(const PrmDocument&) const = default;
};

PrmDocument parsePrm(std::string_view text);
std::string serializePrm(const PrmDocument& document);
std::filesystem::path prmPath(const std::filesystem::path& directory, int slot);

struct RecordingEvidenceCheck {
    std::string id;
    bool passed {};
    std::string detail;
};

struct RecordingEvidence {
    bool passed {};
    std::vector<RecordingEvidenceCheck> checks;
};

RecordingEvidence evaluateRecordingEvidence(const std::filesystem::path& before,
                                            const std::filesystem::path& recorded,
                                            const std::filesystem::path& cold);
RecordingEvidence evaluateSysexPitchProbeEvidence(const std::filesystem::path& before,
                                                  const std::filesystem::path& live,
                                                  const std::filesystem::path& cold,
                                                  int targetPitch);
PatternData recordingProbePattern();

} // namespace tb3::pattern
