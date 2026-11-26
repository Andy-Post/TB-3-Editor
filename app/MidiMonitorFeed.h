#pragma once

#include "studio/diagnostics/Diagnostics.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>
#include <optional>

// UI-only refresh of the MIDI monitor TextEditor from the SessionLog tail. It does not
// change what is logged; it only decides when and how the visible monitor is re-rendered.
namespace tb3::ui {

inline constexpr std::size_t midiMonitorTailEvents = 200;

struct MidiMonitorFeed {
    std::optional<std::uint64_t> renderedRevision;
    bool renderedRaw { false };
};

// Returns true when the editor text was rebuilt. A multiline TextEditor keeps its old caret
// position across setText(), which left the view on the oldest line of the tail; under a CC
// burst that line is ~200 events old and kept scrolling past for seconds after the burst.
// The caret is therefore moved to the end so the newest event is always the visible one.
inline bool refreshMidiMonitor(juce::TextEditor& editor, const studio::diagnostics::SessionLog& log,
                               bool rawExpertMode, MidiMonitorFeed& feed,
                               std::size_t tailEvents = midiMonitorTailEvents) {
    // Read the revision before exporting: an event arriving in between only causes one extra rebuild.
    const auto revision = log.revision();
    if (feed.renderedRevision == revision && feed.renderedRaw == rawExpertMode) return false;
    editor.setText(log.exportText(rawExpertMode, tailEvents), false);
    editor.moveCaretToEnd();
    feed.renderedRevision = revision;
    feed.renderedRaw = rawExpertMode;
    return true;
}

} // namespace tb3::ui
