#pragma once

#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

// UX-001/UX-002: the three main preset actions and how saved presets are told apart.
//   Receive = take over the sound of the TB-3 into the editor only (no file; proposed name of its
//             own, never that of a preset loaded before, see UX-002 root cause in docs/state-model.md).
//   Load    = make a saved preset the working state (asks first over unsaved changes) and, where the
//             whole-patch transfer is released, transfer it deliberately to the TB-3 (confirmation,
//             verify, EFFECT target).
//   Save    = store the working state locally (Replace needs confirmation, Save As creates a new id;
//             a received sound has no reference, so its first Save always creates a new preset).
// UI-only helpers: no MIDI, no file access.
namespace tb3::ui {

// ------------------------------------------------------------------ UX-002 names

inline bool receivedOrigin(const library::PatchMetadata& metadata) {
    return metadata.origin.rfind("Received", 0) == 0;
}

// Short origin for the library list; the full origin stays in the file.
inline std::string originLabel(const library::PatchMetadata& metadata) {
    if (receivedOrigin(metadata)) return "Receive";
    if (metadata.origin.empty()) return "Datei";
    return "Editor";
}

// Base name of a received preset: independent of the working state's name.
inline std::string receiveBaseName(std::time_t now) {
    std::tm local {};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[32] {};
    std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M", &local);
    return std::string("TB-3 Receive ") + buffer;
}

inline bool patchNameTaken(const std::string& name, const std::vector<library::LibraryEntry>& entries,
                           const std::filesystem::path& except = {}) {
    return std::any_of(entries.begin(), entries.end(), [&](const library::LibraryEntry& entry) {
        return entry.patch.metadata.name == name && (except.empty() || entry.sourcePath != except);
    });
}

// "<base>", or "<base> (2)", "<base> (3)" ... whichever is not used yet.
inline std::string uniquePatchName(const std::string& base, const std::vector<library::LibraryEntry>& entries) {
    if (!patchNameTaken(base, entries)) return base;
    for (int n = 2;; ++n) {
        auto candidate = base + " (" + std::to_string(n) + ")";
        if (!patchNameTaken(candidate, entries)) return candidate;
    }
}

// The list shows the bare name; presets that share a name get origin, date and id tail,
// so deliberate duplicates stay distinguishable and nothing looks like one preset twice.
inline std::vector<std::string> libraryDisplayNames(const std::vector<library::LibraryEntry>& entries) {
    std::map<std::string, int> count;
    for (const auto& entry : entries) ++count[entry.patch.metadata.name];
    std::vector<std::string> names;
    names.reserve(entries.size());
    for (const auto& entry : entries) {
        const auto& metadata = entry.patch.metadata;
        if (count[metadata.name] < 2) { names.push_back(metadata.name); continue; }
        auto name = metadata.name + " \xC2\xB7 " + originLabel(metadata);
        if (metadata.createdAt.size() >= 10) name += " " + metadata.createdAt.substr(0, 10);
        const auto& id = metadata.id;
        name += " \xC2\xB7 " + (id.size() > 6 ? id.substr(id.size() - 6) : id);
        names.push_back(name);
    }
    return names;
}

inline std::string duplicateNameQuestion(const std::string& name) {
    return "In der Library gibt es bereits ein Preset \"" + name + "\".\n\n"
           "Trotzdem als weiteres Preset mit gleichem Namen speichern? Beide Dateien bleiben erhalten; "
           "die Liste unterscheidet sie nach Herkunft, Datum und ID. Abbrechen \xC3\xA4ndert nichts.";
}

inline std::string receiveReplacesWorkingQuestion(const std::string& workingName) {
    return "Receive \xC3\xBC" "bernimmt den aktuellen Sound der TB-3 in den Editor und ersetzt damit den "
           "Arbeitsstand. Ein Preset entsteht erst mit Save oder Save As.\n\nUngespeicherte \xC3\x84nderungen an \""
        + workingName + "\" gehen dabei im Editor verloren. Gespeicherte Presets bleiben unver\xC3\xA4ndert.";
}

// Load replaces the working state with the saved preset; asked only when unsaved changes would be lost.
inline std::string loadReplacesWorkingQuestion(const std::string& workingName, const std::string& presetName) {
    return "Load ersetzt den Arbeitsstand im Editor durch das gespeicherte Preset \"" + presetName + "\".\n\n"
           "Ungespeicherte \xC3\x84nderungen an \"" + workingName + "\" gehen dabei verloren. "
           "Vorher sichern: Abbrechen, dann Save oder Save As. Gespeicherte Presets bleiben unver\xC3\xA4ndert.";
}

// ------------------------------------------------------------------ UX-001 Load

enum class LoadTransfer {
    Locked,   // whole-patch transfer not released in this build: local only
    Offline,  // no connection or no confirmed TB-3 in this session: local only
    Busy,     // pattern playback or another large transfer: local only
    Transfer  // confirm, then transfer to the TB-3
};

inline LoadTransfer loadTransfer(const engine::Tb3Engine& engine, bool connected) {
    if (!engine.patchSendReleased()) return LoadTransfer::Locked;
    if (!connected || !engine.writesAllowed()) return LoadTransfer::Offline;
    if (engine.patternPlaybackActive() || engine.largeTransferActive()
        || engine.connectionState() != studio::core::ConnectionState::Connected)
        return LoadTransfer::Busy;
    return LoadTransfer::Transfer;
}

inline std::string partialNote(const library::Patch& patch) {
    return patch.completeness == library::Completeness::Partial
        ? " \xC2\xB7 Teil-Preset: Werte au\xC3\x9F" "erhalb bleiben unver\xC3\xA4ndert" : std::string();
}

// Status after Load when nothing was sent: the working state is the target, the TB-3 is unchanged.
inline std::string loadLocalStatusText(LoadTransfer mode, const std::string& name) {
    const auto head = "Geladen als Sollzustand \xC2\xB7 " + name + " \xC2\xB7 TB-3 unver\xC3\xA4ndert";
    switch (mode) {
        case LoadTransfer::Locked: return head + " (\xC3\x9C" "bertragung erst nach Hardware-Abnahme freigegeben)";
        case LoadTransfer::Offline: return head + " (keine best\xC3\xA4tigte TB-3 verbunden)";
        case LoadTransfer::Busy: return head + " (Wiedergabe oder Transfer l\xC3\xA4uft)";
        case LoadTransfer::Transfer: return head + " (\xC3\x9C" "bertragung abgebrochen)";
    }
    return head;
}

inline std::string loadLocalDetailText(LoadTransfer mode, const library::Patch& patch) {
    std::string detail = "Die Werte des Presets sind der Arbeitsstand (Sollzustand, ASSUMED). "
                         "Es wurde kein MIDI gesendet; die TB-3 spielt weiter ihren bisherigen Sound.";
    if (mode == LoadTransfer::Locked)
        detail += "\nDas \xC3\x9C" "bertragen eines ganzen Presets ist in diesem Build gesperrt. "
                  "Einzelne Regler schreiben nur mit Live-Edit.";
    if (patch.completeness == library::Completeness::Partial)
        detail += "\nTeil-Preset: Werte, die nicht im Preset stehen, behalten ihren bisherigen Wert.";
    detail += patch.deviceData.effectAssignment ? "\nEFFECT-Ziel im Preset: ja" : "\nEFFECT-Ziel im Preset: nein (\xC3\xA4lteres Preset)";
    return detail;
}

inline std::string loadConfirmText(const library::Patch& patch) {
    std::string text = "\"" + patch.metadata.name + "\" auf die TB-3 \xC3\xBC" "bertragen?\n\n"
                       "Der aktive Sound-Puffer der TB-3 wird \xC3\xBC" "berschrieben. Gespeicherte Sounds am Ger\xC3\xA4t "
                       "\xC3\xA4ndern sich erst, wenn du am Ger\xC3\xA4t speicherst. Jeder Block wird danach "
                       "zur\xC3\xBC" "ckgelesen und verglichen.";
    text += patch.deviceData.effectAssignment
        ? "\n\nDas gespeicherte EFFECT-Ziel wird nach der \xC3\x9C" "bertragung gepr\xC3\xBC" "ft und bei Bedarf wiederhergestellt."
        : "\n\n\xC3\x84lteres Preset ohne EFFECT-Ziel: Die EFFECT-Zuordnung am Ger\xC3\xA4t bleibt unver\xC3\xA4ndert.";
    if (patch.completeness == library::Completeness::Partial)
        text += "\n\nTeil-Preset: Nur die enthaltenen Werte werden gesendet.";
    return text;
}

// EFFECT target after a Load transfer: confirmed by read-back, still open, or not part of the preset.
inline std::string loadEffectTargetText(const library::Patch& patch, const engine::Tb3Engine& engine, bool transferDone) {
    if (!patch.deviceData.effectAssignment) return "EFFECT-Ziel unver\xC3\xA4ndert (nicht im Preset)";
    // Hardware acceptance 12.12.2026: an incomplete transfer never restores the target, so an
    // older matching observation must not read as "confirmed".
    if (engine.sendProgress().incomplete) return "EFFECT-Ziel NICHT \xC3\xBC" "bertragen (Transfer unvollst\xC3\xA4ndig)";
    const auto target = *patch.deviceData.effectAssignment;
    const auto assignment = engine.effectAssignment();
    if (assignment.status == engine::EffectAssignmentStatus::Observed && assignment.parameterId == target)
        return "EFFECT-Ziel best\xC3\xA4tigt";
    if (!transferDone || engine.effectAssignmentRestorePending()) return "EFFECT-Ziel folgt";
    switch (assignment.status) {
        case engine::EffectAssignmentStatus::Reading:
        case engine::EffectAssignmentStatus::Checking:
        case engine::EffectAssignmentStatus::Verifying:
            return "EFFECT-Ziel wird gepr\xC3\xBC" "ft";
        default:
            return "EFFECT-Ziel NICHT best\xC3\xA4tigt";
    }
}

} // namespace tb3::ui
