#pragma once

#include "tb3/engine/Tb3Engine.h"

#include <cstddef>
#include <sstream>
#include <string>

namespace tb3::ui {

// R2 F10-UI: a disconnect the user clicked is a deliberate mode. Auto-reconnect
// only restores a connection that was lost, only to the ports of the earlier
// session, and never to a different, not yet confirmed combobox selection.
class AutoReconnectPolicy {
public:
    void noteConnected() { everConnected_ = true; manualDisconnect_ = false; }
    void noteUserDisconnect() { manualDisconnect_ = true; }
    void noteUserConnect() { manualDisconnect_ = false; }

    [[nodiscard]] bool everConnected() const { return everConnected_; }
    [[nodiscard]] bool manualDisconnect() const { return manualDisconnect_; }

    // selectionMatchesSession: the chosen input/output ids equal the ports of the
    // earlier session. A different choice needs an explicit Connect.
    [[nodiscard]] bool shouldAttempt(bool autoEnabled, bool transportOpen, bool selectionMatchesSession,
                                     double nowMs, double intervalMs) {
        if (!autoEnabled || transportOpen || !everConnected_ || manualDisconnect_ || !selectionMatchesSession)
            return false;
        if (nowMs - lastAttemptMs_ < intervalMs) return false;
        lastAttemptMs_ = nowMs;
        return true;
    }

private:
    bool everConnected_ { false };
    bool manualDisconnect_ { false };
    double lastAttemptMs_ { -1.0e12 };
};

[[nodiscard]] inline std::string connectionSheetText(const AutoReconnectPolicy& policy, bool autoEnabled,
                                                     bool selectionMatchesSession) {
    if (policy.manualDisconnect())
        return "Disconnected by you \xC2\xB7 auto reconnect paused \xC2\xB7 changes remain local";
    if (!autoEnabled)
        return "Connection lost \xC2\xB7 changes remain local \xC2\xB7 press Connect to read the device";
    if (!selectionMatchesSession)
        return "Connection lost \xC2\xB7 other ports selected \xC2\xB7 press Connect to use them";
    return "Connection lost \xE2\x80\x94 changes remain local. Reconnect will read, never resend.";
}

// Read-only summary of the reconnect comparison; offers no send action.
[[nodiscard]] inline std::string reconnectDiffText(const engine::ReconnectDiff& diff,
                                                   const protocol::ParameterRegistry& registry,
                                                   std::size_t maxEntries = 6) {
    if (!diff.active) return {};
    if (diff.collecting && diff.entries.empty()) return "Reconnect: reading device \xE2\x80\xA6 comparison pending";
    if (diff.entries.empty()) return "Reconnect: device matches the interrupted session \xC2\xB7 nothing sent";
    std::ostringstream out;
    out << "Device changed while disconnected: " << diff.entries.size() << " value(s)"
        << (diff.collecting ? " so far" : "") << " \xC2\xB7 read-only, nothing sent";
    std::size_t shown = 0;
    for (const auto& entry : diff.entries) {
        if (shown++ == maxEntries) {
            out << "\n\xE2\x80\xA6 " << (diff.entries.size() - maxEntries) << " more";
            break;
        }
        std::string name = entry.id;
        for (const auto& parameter : registry.all())
            if (parameter.id == entry.id) { name = parameter.technicalName; break; }
        out << '\n' << name << ": " << (entry.before ? std::to_string(*entry.before) : std::string("\xE2\x80\x93"))
            << " \xE2\x86\x92 " << entry.after;
        if (entry.keptIntent) out << " (your " << *entry.keptIntent << " kept, not resent)";
    }
    return out.str();
}

} // namespace tb3::ui
