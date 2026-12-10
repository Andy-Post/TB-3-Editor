#include "tb3/protocol/MidiMessageRouter.h"

namespace tb3::protocol {

RoutedMidiMessage routeMidiMessage(std::span<const std::uint8_t> bytes) {
    if (bytes.empty()) return {};
    if (bytes.front() == 0xf0) return {MidiMessageKind::SysEx};
    if (bytes.size() == 1 && bytes.front() >= 0xf8)
        return {bytes.front() == 0xf8 ? MidiMessageKind::Clock : MidiMessageKind::Realtime};
    const auto channel = static_cast<std::uint8_t>((bytes[0] & 0x0f) + 1);
    if (bytes.size() == 2 && (bytes[0] & 0xf0) == 0xc0 && bytes[1] <= 0x7f)
        return {MidiMessageKind::ProgramChange, channel, bytes[1]};
    if (bytes.size() != 3 || bytes[1] > 0x7f || bytes[2] > 0x7f) return {};

    switch (bytes[0] & 0xf0) {
        case 0xb0: return {MidiMessageKind::ControlChange, channel, bytes[1], bytes[2]};
        case 0x90:
            return {bytes[2] == 0 ? MidiMessageKind::NoteOff : MidiMessageKind::NoteOn,
                    channel, bytes[1], bytes[2]};
        case 0x80: return {MidiMessageKind::NoteOff, channel, bytes[1], bytes[2]};
        default: return {};
    }
}

} // namespace tb3::protocol
