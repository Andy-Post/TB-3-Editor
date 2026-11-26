#pragma once

#include "studio/midi/IMidiTransport.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <string>
#include <vector>

// UI-only port list for one direction (input or output). Refreshing the list never changes
// which port the user chose: the choice is kept by the port identifier (the stable device path
// JUCE reports), not by list position. It never opens, closes or re-targets the transport.
namespace tb3::ui {

struct MidiPortSelection {
    bool input { true };
    juce::String prefix;
    // Identifiers of the ComboBox items, index i <-> item id i + 1.
    std::vector<std::string> ids;
    // The port the user (or the first population) chose; kept while the port is absent so it
    // is re-selected, and never replaced by another port, when it comes back.
    std::optional<std::string> chosenId;
    std::string chosenName;
};

inline juce::String unavailablePortText(const MidiPortSelection& selection) {
    return selection.prefix + juce::String::fromUTF8(selection.chosenName.c_str())
         + juce::String::fromUTF8(" (nicht verf\xC3\xBCgbar)");
}

// The identifier of the selected, currently listed port; empty when nothing usable is selected.
inline std::optional<std::string> selectedPortId(const MidiPortSelection& selection, const juce::ComboBox& combo) {
    const int index = combo.getSelectedItemIndex();
    if (index < 0 || index >= static_cast<int>(selection.ids.size())) return std::nullopt;
    return selection.ids[static_cast<std::size_t>(index)];
}

// Called from ComboBox::onChange: an explicit user pick becomes the remembered choice.
inline void rememberPortChoice(MidiPortSelection& selection, const juce::ComboBox& combo) {
    const int index = combo.getSelectedItemIndex();
    if (index < 0 || index >= static_cast<int>(selection.ids.size())) return;
    selection.chosenId = selection.ids[static_cast<std::size_t>(index)];
    selection.chosenName = combo.getItemText(index).fromFirstOccurrenceOf(selection.prefix, false, false).toStdString();
}

// Rebuilds the list from a fresh enumeration. The remembered port is re-selected by identifier
// wherever it now sits; if it is gone nothing is selected and the box says it is unavailable.
// Only when no port was ever chosen does the first listed port become the initial choice.
inline void refreshPortSelection(MidiPortSelection& selection, juce::ComboBox& combo,
                                 const std::vector<studio::midi::MidiPort>& ports) {
    combo.clear(juce::dontSendNotification);
    selection.ids.clear();
    std::vector<std::string> names;
    for (const auto& port : ports) {
        if (selection.input ? !port.input : !port.output) continue;
        selection.ids.push_back(port.identifier);
        names.push_back(port.name);
        combo.addItem(selection.prefix + juce::String::fromUTF8(port.name.c_str()), static_cast<int>(selection.ids.size()));
    }
    if (!selection.chosenId && !selection.ids.empty()) {
        selection.chosenId = selection.ids.front();
        selection.chosenName = names.front();
    }
    combo.setTextWhenNothingSelected({});
    if (!selection.chosenId) return;
    for (std::size_t index = 0; index < selection.ids.size(); ++index) {
        if (selection.ids[index] == *selection.chosenId) {
            selection.chosenName = names[index];
            combo.setSelectedItemIndex(static_cast<int>(index), juce::dontSendNotification);
            return;
        }
    }
    combo.setTextWhenNothingSelected(unavailablePortText(selection));
}

} // namespace tb3::ui
