#pragma once

#include "PresetWorkflow.h"
#include "ReadAllFeedback.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"

#include <optional>
#include <string>

// Global "Receive" (V1): runs the existing "Read all readable" path (Tb3Engine::startInitialRead)
// exactly once, waits for it to finish and only then stores exactly one Library patch from the
// freshly read device state. There is no second read implementation and no write: the engine
// sends the RQ1s of startInitialRead, including the Tremolo Level reference when applicable.
// After a complete read it also reads the EFFECT knob target once (RQ1 only) so the patch can
// carry it; if that read is unavailable or unanswered, the patch is saved without it.
// An incomplete or aborted read stores
// nothing. Values that are not readable via official RQ1 (CC-only performance values) may stay
// unknown, exactly as for "Read all readable".
// UX-002: the new patch never takes the name of the working state (that is the name of a preset
// that may only have been loaded locally, while the TB-3 still plays another sound). It gets the
// given base name, made unique against the library, and becomes the new comparison basis, so a
// later Save targets this received preset and never the previously loaded one.
namespace tb3::ui {

enum class ReceiveResult { Saved, Incomplete, Aborted, SaveFailed };

struct ReceiveOutcome {
    ReceiveResult result { ReceiveResult::Aborted };
    ReadAllSummary summary;
    std::optional<library::Patch> patch;
    std::optional<library::LibraryEntry> entry;
    std::string saveError; // set for SaveFailed
};

// Same completeness rule as the "Read all readable" status: every official block answered
// and no RQ1-readable value left unknown.
inline bool readAllComplete(const ReadAllSummary& summary) {
    return summary.blocksRead == summary.blocksTotal && summary.unknownRq1Readable == 0;
}

class ReceiveFlow {
public:
    [[nodiscard]] bool active() const { return active_; }

    // A running read (Connect, Reconnect, "Read all readable" or an earlier Receive) blocks a new Receive.
    [[nodiscard]] static bool canStart(const engine::Tb3Engine& engine, bool connected) {
        // I1: no Receive while a software pattern plays (large transfer lock).
        return connected && engine.connectionState() == studio::core::ConnectionState::Connected
            && !engine.patternPlaybackActive();
    }

    bool start(engine::Tb3Engine& engine, bool connected) {
        if (active_ || !canStart(engine, connected)) return false;
        startedAt_ = studio::core::Clock::now();
        assignmentPhase_ = false;
        generation_ = engine.connectionGeneration();
        engine.startInitialRead();
        active_ = engine.connectionState() == studio::core::ConnectionState::Reading;
        return active_;
    }

    // Call once per UI tick. Returns an outcome only on the tick the receive ends; the patch is
    // saved to the library only then, and only when the read completed. `baseName` is made unique
    // against the library names (e.g. "TB-3 Receive 2026-12-12 15:03 (2)").
    std::optional<ReceiveOutcome> poll(engine::Tb3Engine& engine, const studio::core::StateStore& state,
                                       library::PatchLibrary& library, bool connected,
                                       const std::string& baseName) {
        if (!active_) return std::nullopt;
        ReceiveOutcome outcome;
        if (!connected || engine.connectionGeneration() != generation_) {
            active_ = false;
            outcome.result = ReceiveResult::Aborted;
            return outcome;
        }
        if (engine.connectionState() == studio::core::ConnectionState::Reading) return std::nullopt;
        if (assignmentPhase_ && engine.effectAssignment().status == engine::EffectAssignmentStatus::Reading)
            return std::nullopt;
        active_ = false;
        outcome.summary = summarizeReadAll(engine.registry(), state, engine.extendedLayerEnabled(), startedAt_);
        // R2 F05: completeness is bound to this read cycle. Every official block
        // must have been answered validly in this cycle; older Assumed values
        // never fill the gap.
        const bool cycleComplete = engine.readCycleFailedBlocks().empty()
            && static_cast<int>(engine.readCycleValidBlocks().size()) == officialBlockCount(engine.registry());
        if (!cycleComplete || !readAllComplete(outcome.summary)) {
            outcome.result = ReceiveResult::Incomplete;
            return outcome;
        }
        if (!assignmentPhase_) {
            assignmentPhase_ = true;
            if (engine.requestEffectAssignment()) {
                active_ = true;
                return std::nullopt;
            }
        }
        assignmentPhase_ = false;
        try {
            const auto name = uniquePatchName(baseName.empty() ? std::string("TB-3 Receive") : baseName,
                                              library.searchReport("").entries);
            const auto saved = library.create(engine.receiveAsPatch(name));
            outcome.patch = saved.patch;
            outcome.entry = saved;
            // The working state now is the device sound; the received file is its reference.
            engine.adoptSavedReference(saved.patch);
        } catch (const std::exception& error) {
            outcome.result = ReceiveResult::SaveFailed;
            outcome.saveError = error.what();
            return outcome;
        }
        outcome.result = ReceiveResult::Saved;
        return outcome;
    }

private:
    bool active_ { false };
    bool assignmentPhase_ { false };
    studio::core::TimePoint startedAt_ {};
    std::uint64_t generation_ { 0 };
};

inline std::string receiveRunningText(int blocks) {
    return "Receive: lese " + std::to_string(blocks) + " Bl\xC3\xB6" "cke\xE2\x80\xA6";
}

// Short text for the top bar.
inline std::string receiveStatusText(const ReceiveOutcome& outcome) {
    const auto blocks = std::to_string(outcome.summary.blocksRead) + "/" + std::to_string(outcome.summary.blocksTotal);
    switch (outcome.result) {
    case ReceiveResult::Saved: return "Receive OK \xC2\xB7 " + blocks + " \xC2\xB7 gespeichert";
    case ReceiveResult::Incomplete: return "Receive unvollst\xC3\xA4ndig \xC2\xB7 " + blocks + " \xC2\xB7 nicht gespeichert";
    case ReceiveResult::SaveFailed: return "Receive gelesen \xC2\xB7 " + blocks + " \xC2\xB7 Speichern fehlgeschlagen, nicht gespeichert";
    case ReceiveResult::Aborted: break;
    }
    return "Receive abgebrochen \xC2\xB7 nicht gespeichert";
}

// Detail text for the completion dialog and tooltip; reuses the "Read all readable" wording.
inline std::string receiveDetailText(const ReceiveOutcome& outcome) {
    switch (outcome.result) {
    case ReceiveResult::Saved:
        return readAllResultText(outcome.summary) + "\n\nNeues Preset in der Library: \""
            + (outcome.patch ? outcome.patch->metadata.name + "\" (" + outcome.patch->metadata.id + ")" : std::string("\""))
            + "\nEs ist jetzt der Arbeitsstand; Save aktualisiert dieses Preset. Andere Presets bleiben unver\xC3\xA4ndert.";
    case ReceiveResult::Incomplete:
        return readAllResultText(outcome.summary) + "\n\nKein Patch gespeichert \xE2\x80\x93 Lesen unvollst\xC3\xA4ndig.";
    case ReceiveResult::SaveFailed:
        return readAllResultText(outcome.summary) + "\n\nKein Patch gespeichert \xE2\x80\x93 Speicherfehler: " + outcome.saveError
            + "\nEine vorhandene Datei bleibt unver\xC3\xA4ndert.";
    case ReceiveResult::Aborted: break;
    }
    return readAllAbortedText() + "\n\nKein Patch gespeichert.";
}

} // namespace tb3::ui
