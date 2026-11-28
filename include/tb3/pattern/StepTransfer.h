#pragma once

#include "tb3/pattern/PrmFile.h"
#include "tb3/protocol/RolandCodec.h"

#include <array>

namespace tb3::pattern {

enum class PatternBlock : std::size_t { Settings = 0, Pitch = 1, Slide = 2, Gate = 3, Accent = 4 };
inline constexpr std::size_t patternBlockCount = 5;
using PatternFrames = std::array<std::vector<std::uint8_t>, patternBlockCount>;

[[nodiscard]] std::size_t patternBlockIndex(PatternBlock block);
[[nodiscard]] protocol::Address patternBlockAddress(PatternBlock block);
[[nodiscard]] std::size_t patternPayloadSize(PatternBlock block);
[[nodiscard]] std::vector<std::uint8_t> encodePatternRq1(PatternBlock block);
[[nodiscard]] PatternFrames encodePatternDump(const PrmDocument& document);
[[nodiscard]] PrmDocument decodePatternDump(const PatternFrames& frames);
[[nodiscard]] std::vector<std::uint8_t> encodePatternStepDt1(PatternBlock block, int stepIndex, int value);

struct StepTransferPackage {
    PrmDocument document;
    std::string prmText;
    std::string manifestText;
};

std::string prepareStepGuide(const PatternData& pattern, int slot, const std::string& source);
std::string exportStepGuide(const PatternData& pattern, int slot, const std::string& source,
                            const std::filesystem::path& outputFile);
StepTransferPackage prepareStepTransfer(const PatternData& pattern, const PrmDocument& targetTemplate,
                                        int slot, const std::string& source);
StepTransferPackage exportStepTransfer(const PatternData& pattern, int slot, const std::string& source,
                                       const std::filesystem::path& backupDirectory,
                                       const std::filesystem::path& outputDirectory);
PatternData patternFromPrm(const PrmDocument& document);
std::string stepTable(const PatternData& pattern);
std::string stepTable(const PrmDocument& document);

} // namespace tb3::pattern
