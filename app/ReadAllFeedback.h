#pragma once

#include "studio/core/StateStore.h"
#include "tb3/protocol/ProtocolMap.h"

#include <string>

// UI-only feedback for "Read all readable". Derives the outcome of a user-started
// read from the StateStore; it does not change engine, registry or read semantics.
namespace tb3::ui {

struct ReadAllSummary {
    int blocksTotal { 0 };
    int blocksRead { 0 };
    int unknownNotRq1Readable { 0 };
    int unknownRq1Readable { 0 };
};

inline bool readableViaRq1(const protocol::ParameterRegistry& registry,
                           const protocol::ParameterDefinition& parameter) {
    return parameter.read == protocol::ReadCapability::Supported && parameter.block
        && registry.block(*parameter.block).protocol == studio::core::ProtocolClass::Official;
}

inline int officialBlockCount(const protocol::ParameterRegistry& registry) {
    int count = 0;
    for (const auto& block : registry.blocks())
        if (block.protocol == studio::core::ProtocolClass::Official) ++count;
    return count;
}

// A block counts as read when at least one of its parameters was observed via DT1 after
// the read started (startInitialRead demotes every earlier observation to Assumed).
inline ReadAllSummary summarizeReadAll(const protocol::ParameterRegistry& registry,
                                       const studio::core::StateStore& state,
                                       bool extendedLayerEnabled,
                                       studio::core::TimePoint readStartedAt) {
    ReadAllSummary summary;
    for (const auto& block : registry.blocks()) {
        if (block.protocol != studio::core::ProtocolClass::Official) continue;
        ++summary.blocksTotal;
        for (const auto* parameter : registry.parametersIn(block.id)) {
            if (!state.contains(parameter->id)) continue;
            const auto current = state.get(parameter->id);
            if (current.confidence == studio::core::Confidence::Observed
                && current.provenance == studio::core::ValueProvenance::DeviceDt1
                && current.lastChangedAt >= readStartedAt) {
                ++summary.blocksRead;
                break;
            }
        }
    }
    for (const auto& parameter : registry.all()) {
        if (registry.presentation(parameter, extendedLayerEnabled) == studio::core::CapabilityPresentation::Hidden)
            continue;
        if (!state.contains(parameter.id)) continue;
        if (state.get(parameter.id).confidence != studio::core::Confidence::Unknown) continue;
        if (readableViaRq1(registry, parameter)) ++summary.unknownRq1Readable;
        else ++summary.unknownNotRq1Readable;
    }
    return summary;
}

inline std::string readAllRunningText(int blocks) {
    return "Lese " + std::to_string(blocks) + " Geräteblöcke…";
}

inline std::string readAllResultText(const ReadAllSummary& summary) {
    const bool complete = summary.blocksRead == summary.blocksTotal;
    std::string text = std::to_string(summary.blocksRead) + "/" + std::to_string(summary.blocksTotal)
        + (complete ? " Blöcke gelesen" : " Blöcke gelesen – Lesen unvollständig");
    if (summary.unknownRq1Readable > 0)
        text += " · " + std::to_string(summary.unknownRq1Readable) + " lesbare Werte ohne Antwort";
    if (summary.unknownNotRq1Readable > 0)
        text += " · " + std::to_string(summary.unknownNotRq1Readable) + " nur per CC / nicht per RQ1 lesbar";
    return text;
}

inline std::string readAllAbortedText() {
    return "Lesen abgebrochen – keine Verbindung";
}

// G2 5.3: after an aborted read the notice stayed red although the reconnect had read
// the device again. Blocks read since the abort replace it with what was read.
inline std::string readAllAfterReconnectText(const ReadAllSummary& summary) {
    return "Nach Reconnect: " + readAllResultText(summary);
}

} // namespace tb3::ui
