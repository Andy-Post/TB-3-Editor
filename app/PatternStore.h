#pragma once

// I1: native Pattern Lab persistence, separate from PatchLibrary (own folder
// <data>/PatternLab, TB3EDITOR_DATA_DIR-aware like the Library). The native
// side owns the pattern (contract §1); the WebView's storage is never the truth.
//
// File current.tb3pattern = {"format":"tb3-pattern-project","version":2,
// "savedAt":..., "pattern": A, "candidatePattern": B|null, "slot": "A"|"B",
// "source": "TB3"|"A"|"B"}. Version 1 files remain readable. Written with
// the F07 routine (writeFileAtomically). Before a save replaces a valid current
// file, that file is kept as previous.tb3pattern. Load: a defective current
// file is moved aside (.bad) and the previous one is used (recovery).
//
// UX-006 named files are deliberately separate: one complete A or B DTO in a
// versioned {"format":"tb3-pattern","version":1} envelope, with no recovery,
// playback-selection or hardware-transfer side effects.

#include "tb3/library/PatchLibrary.h"
#include "tb3/pattern/PatternModel.h"

#include <juce_core/juce_core.h>

#include <filesystem>
#include <optional>
#include <string>

namespace tb3::patternlab {

// Pattern-DTO v1 checks (same rules as validatePatternDto in the generator).
[[nodiscard]] std::optional<juce::String> validateDto(const juce::var& dto);
// Requires validateDto(dto) == nullopt.
[[nodiscard]] tb3::pattern::PatternData toPatternData(const juce::var& dto);

enum class LoadStatus { None, Loaded, RecoveredFromPrevious, Corrupt };

struct LoadResult {
    LoadStatus status { LoadStatus::None };
    juce::var dto;
    juce::var candidateDto;
    juce::String playbackSlot { "A" };
    juce::String playbackSource { "A" };
    juce::String problem;
    std::filesystem::path quarantinedAs;
};

struct NamedPattern {
    juce::var dto;
    juce::String slot;
};

class PatternStore {
public:
    explicit PatternStore(std::filesystem::path directory);

    [[nodiscard]] LoadResult load();
    // Validates first (throws BridgeError-free std::invalid_argument on a bad
    // DTO, nothing written), then writes atomically; throws library::SaveError
    // when the write did not commit (the previous file stays valid).
    void save(const juce::var& dto);
    void save(const juce::var& dto, const juce::var& candidate, const juce::String& slot, const juce::String& source);

    // Named single-pattern files. overwrite must be explicitly granted by the UI;
    // false uses an atomic no-clobber commit. Recovery targets are always reserved.
    // loadNamed validates the complete document without quarantining it.
    void saveNamed(const std::filesystem::path& target, const juce::var& dto,
                   const juce::String& slot, bool overwrite);
    [[nodiscard]] NamedPattern loadNamed(const std::filesystem::path& source) const;

    [[nodiscard]] const std::filesystem::path& directory() const { return directory_; }
    [[nodiscard]] std::filesystem::path currentPath() const { return directory_ / "current.tb3pattern"; }
    [[nodiscard]] std::filesystem::path previousPath() const { return directory_ / "previous.tb3pattern"; }
    void setFaultInjectorForTesting(tb3::library::SaveFaultInjector injector) { injector_ = std::move(injector); }

    [[nodiscard]] static juce::String encode(const juce::var& dto);
    [[nodiscard]] static juce::String encode(const juce::var& dto, const juce::var& candidate, const juce::String& slot, const juce::String& source);
    // Returns the DTO or throws std::runtime_error.
    [[nodiscard]] static juce::var decode(const juce::String& text);
    [[nodiscard]] static LoadResult decodeProject(const juce::String& text);
    [[nodiscard]] static juce::String encodeNamed(const juce::var& dto, const juce::String& slot);
    [[nodiscard]] static NamedPattern decodeNamed(const juce::String& text);

private:
    std::filesystem::path directory_;
    tb3::library::SaveFaultInjector injector_;
};

} // namespace tb3::patternlab
