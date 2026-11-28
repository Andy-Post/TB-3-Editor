#pragma once

#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"

#include <string>

// Explicit "Save" of the working state into the library (R2 F07/F09).
// Order matters: the file must be committed before the UI says "Saved" and
// before the saved values become the new comparison basis. On any save error
// nothing in the state or the reference changes.
namespace tb3::ui {

struct SaveOutcome {
    bool saved { false };
    std::string error;
    std::optional<library::LibraryEntry> entry;
};

inline SaveOutcome savePatchAndAdoptReference(engine::Tb3Engine& engine, library::PatchLibrary& library,
                                              const library::Patch& patch) {
    SaveOutcome outcome;
    try {
        library.save(patch);
    } catch (const std::exception& error) {
        outcome.error = error.what();
        return outcome;
    }
    engine.adoptSavedReference(patch);
    outcome.saved = true;
    return outcome;
}

inline SaveOutcome createPatchAndAdoptReference(engine::Tb3Engine& engine, library::PatchLibrary& library,
                                                const library::Patch& patch) {
    SaveOutcome outcome;
    try {
        outcome.entry = library.create(patch);
    } catch (const std::exception& error) {
        outcome.error = error.what();
        return outcome;
    }
    engine.adoptSavedReference(outcome.entry->patch);
    outcome.saved = true;
    return outcome;
}

inline SaveOutcome replacePatchAndAdoptReference(engine::Tb3Engine& engine, library::PatchLibrary& library,
                                                 const library::LibraryEntry& expected, const library::Patch& patch) {
    SaveOutcome outcome;
    try {
        outcome.entry = library.replace(expected, patch);
    } catch (const std::exception& error) {
        outcome.error = error.what();
        return outcome;
    }
    engine.adoptSavedReference(outcome.entry->patch);
    outcome.saved = true;
    return outcome;
}

inline std::string saveStatusText(const SaveOutcome& outcome, const std::string& name) {
    return outcome.saved ? "Saved \xC2\xB7 " + name
                         : "Save failed \xC2\xB7 nothing saved, previous file unchanged";
}

} // namespace tb3::ui
