#pragma once

#include "PresetWorkflow.h"
#include "ReadAllFeedback.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"

#include <optional>
#include <string>
#include <vector>

// Global "Receive": runs the existing "Read all readable" path (Tb3Engine::startInitialRead)
// exactly once and waits for it to finish. There is no second read implementation and no write:
// the engine sends the RQ1s of startInitialRead, including the Tremolo Level reference when
// applicable. After a complete read it also reads the EFFECT knob target once (RQ1 only), so the
// working state carries it; if that read is unavailable or unanswered, it carries none.
// Then it reads Cutoff, Resonance, Env Mod X and Accent from the active sound buffer (RQ1 only).
// Other controller values cannot be read and are no part of the received sound.
// UX-001/UX-002 (review): Receive only takes the hardware sound into the editor. It never writes
// a library file; only Save / Save As create a preset. The received working state gets its own
// proposed name (the given base name, made unique against the library) and no saved reference,
// so a later Save always creates a new preset and never replaces the preset loaded before.
namespace tb3::ui {

enum class ReceiveResult { Received, Incomplete, Aborted };

struct ReceiveOutcome {
    ReceiveResult result { ReceiveResult::Aborted };
    ReadAllSummary summary;
    std::optional<library::Patch> patch; // in memory only: the received sound with its proposed name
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
        controllerPhase_ = false;
        generation_ = engine.connectionGeneration();
        engine.startInitialRead();
        active_ = engine.connectionState() == studio::core::ConnectionState::Reading;
        return active_;
    }

    // Call once per UI tick. Returns an outcome only on the tick the receive ends. `baseName` is
    // made unique against the library names (e.g. "TB-3 Receive 2026-12-12 15:03 (2)"); the
    // library is only listed, never written.
    std::optional<ReceiveOutcome> poll(engine::Tb3Engine& engine, const studio::core::StateStore& state,
                                       const library::PatchLibrary& library, bool connected,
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
        if (controllerPhase_ && engine.receiveControllerStatus() == engine::ReceiveControllerStatus::Reading)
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
        if (!controllerPhase_) {
            controllerPhase_ = true;
            if (engine.requestReceiveControllers()) {
                active_ = true;
                return std::nullopt;
            }
        }
        assignmentPhase_ = false;
        controllerPhase_ = false;
        std::vector<library::LibraryEntry> entries;
        try {
            entries = library.searchReport("").entries;
        } catch (const std::exception&) {
            // An unreadable listing only weakens the name proposal; Save As still asks on duplicates.
        }
        const auto name = uniquePatchName(baseName.empty() ? std::string("TB-3 Receive") : baseName, entries);
        // The working state now is the device sound, including its EFFECT target.
        engine.adoptObservedEffectAssignment();
        engine.adoptReceivedControllers();
        outcome.patch = engine.receiveAsPatch(name);
        outcome.result = ReceiveResult::Received;
        return outcome;
    }

private:
    bool active_ { false };
    bool assignmentPhase_ { false };
    bool controllerPhase_ { false };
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
    case ReceiveResult::Received:
        return "Receive OK \xC2\xB7 " + blocks + " \xC2\xB7 im Editor, noch nicht gespeichert";
    case ReceiveResult::Incomplete:
        return "Receive unvollst\xC3\xA4ndig \xC2\xB7 " + blocks + " \xC2\xB7 nichts gespeichert";
    case ReceiveResult::Aborted: break;
    }
    return "Receive abgebrochen \xC2\xB7 nichts gespeichert";
}

// Detail text for the completion dialog and tooltip; reuses the "Read all readable" wording.
inline std::string receiveDetailText(const ReceiveOutcome& outcome) {
    switch (outcome.result) {
    case ReceiveResult::Received:
        return readAllResultText(outcome.summary) + "\n\nDer Sound der TB-3 ist jetzt der Arbeitsstand im Editor, "
            "vorgeschlagen als \"" + (outcome.patch ? outcome.patch->metadata.name : std::string()) + "\"."
            "\nEr ist noch nicht gespeichert: Save oder Save As legt ein neues Preset an. "
            "Die Library und zuvor geladene Presets bleiben unver\xC3\xA4ndert.";
    case ReceiveResult::Incomplete:
        return readAllResultText(outcome.summary) + "\n\nLesen unvollst\xC3\xA4ndig: Bereits gelesene Werte stehen wie bei "
            "\"Read all readable\" im Editor, der Rest bleibt unbekannt. Nichts gespeichert, die Library bleibt unver\xC3\xA4ndert.";
    case ReceiveResult::Aborted: break;
    }
    return readAllAbortedText() + "\n\nNichts gespeichert, die Library bleibt unver\xC3\xA4ndert.";
}

} // namespace tb3::ui
