#pragma once

#include "studio/core/StateStore.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/protocol/ProtocolMap.h"

#include <exception>
#include <string>

// R2 F12: user edits from UI callbacks (mouse, wheel, XY pad) must never let an
// engine exception escape into the JUCE message loop. A rejected edit changes
// nothing and is reported to the control instead.
namespace tb3::ui {

struct EditOutcome {
    // userSet returned true: a write was dispatched.
    bool written { false };
    // The engine refused the value (unknown EFX type, unused slot, range); state unchanged.
    bool rejected { false };
    std::string reason;
};

inline EditOutcome applyUserEdit(engine::Tb3Engine& engine, const studio::core::ParameterId& id, int value) {
    EditOutcome outcome;
    try {
        outcome.written = engine.userSet(id, value);
    } catch (const std::exception& error) {
        outcome.rejected = true;
        outcome.reason = error.what();
    } catch (...) {
        outcome.rejected = true;
        outcome.reason = "unknown error";
    }
    return outcome;
}

inline std::string rejectionText(const EditOutcome& outcome) {
    return "Abgelehnt, nichts gesendet: " + outcome.reason;
}

// How a control presents itself. For dynamic EFX slots the name and range come
// from the selected type; an unknown type or an unused slot is not editable.
struct SlotView {
    bool dynamicEffectSlot { false };
    bool usable { true };
    bool unused { false };
    std::string name;
    int minimum {};
    int maximum {};
};

inline SlotView slotView(const engine::Tb3Engine& engine, const studio::core::StateStore& state,
                         const protocol::ParameterDefinition& definition) {
    SlotView view;
    view.name = definition.technicalName;
    view.minimum = definition.liveEndpoint ? definition.liveEndpoint->minimum : definition.rawMin;
    view.maximum = definition.liveEndpoint ? definition.liveEndpoint->maximum : definition.rawMax;
    if (!definition.block
        || (*definition.block != protocol::BlockId::Efx1 && *definition.block != protocol::BlockId::Efx2))
        return view;
    const auto marker = definition.id.find("-parameter-");
    if (marker == std::string::npos) return view;
    view.dynamicEffectSlot = true;
    int slot = 0;
    try {
        slot = std::stoi(definition.id.substr(marker + 11));
    } catch (const std::exception&) {
        view.usable = false;
        view.name = "Invalid effect slot";
        return view;
    }
    const auto typeId = *definition.block == protocol::BlockId::Efx1 ? "efx1-type" : "efx2-type";
    const auto type = state.get(typeId).workingValue;
    if (!type) {
        view.usable = false;
        view.name = "EFX type unknown \xC2\xB7 read the device first";
        return view;
    }
    if (!engine.registry().effectTypeName(*definition.block, *type)) {
        view.usable = false;
        view.name = "Unknown EFX type";
        return view;
    }
    if (const auto* meaning = engine.registry().effectMeaning(*definition.block, *type, slot)) {
        view.name = meaning->name;
        view.minimum = meaning->rawMin;
        view.maximum = meaning->rawMax;
    } else {
        view.usable = false;
        view.unused = true;
        view.name = "Unused for selected type";
    }
    return view;
}

} // namespace tb3::ui
