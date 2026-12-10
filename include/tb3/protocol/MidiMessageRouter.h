#pragma once

#include <cstdint>
#include <span>

namespace tb3::protocol {

enum class MidiMessageKind { Clock, Realtime, ControlChange, ProgramChange, NoteOn, NoteOff, SysEx, Other };

struct RoutedMidiMessage {
    MidiMessageKind kind { MidiMessageKind::Other };
    std::uint8_t channel {}; // one-based for channel messages, zero otherwise
    std::uint8_t number {};
    std::uint8_t value {};
};

[[nodiscard]] RoutedMidiMessage routeMidiMessage(std::span<const std::uint8_t> bytes);

} // namespace tb3::protocol
