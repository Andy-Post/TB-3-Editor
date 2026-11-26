#pragma once

#include "tb3/engine/Tb3Engine.h"

#include <string>

namespace tb3::ui {

// R2 F11/AC02: open ports are not a confirmed TB-3. The chip turns green only
// after the Identity Reply of the current session confirmed a Roland TB-3.
enum class ChipTone { Muted, Pending, Confirmed, Error };

struct DeviceChip {
    std::string text;
    ChipTone tone { ChipTone::Muted };
    std::string tooltip;
};

[[nodiscard]] inline DeviceChip deviceChip(bool portsOpen, engine::IdentityStatus identity) {
    if (!portsOpen) return {"\xE2\x97\x8F No device", ChipTone::Muted, "No MIDI ports open"};
    switch (identity) {
        case engine::IdentityStatus::ConfirmedTb3:
            return {"\xE2\x97\x8F TB-3", ChipTone::Confirmed, "Roland TB-3 identity confirmed in this session; writes allowed"};
        case engine::IdentityStatus::Rejected:
            return {"\xE2\x97\x8F Not a TB-3", ChipTone::Error, "The connected device is not a Roland TB-3; writes stay blocked"};
        case engine::IdentityStatus::Unconfirmed:
            break;
    }
    return {"\xE2\x97\x8F Ports open \xC2\xB7 identity pending", ChipTone::Pending,
            "MIDI ports are open, but no TB-3 identity reply yet; writes stay blocked"};
}

} // namespace tb3::ui
