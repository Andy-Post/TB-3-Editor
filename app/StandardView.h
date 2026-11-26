#pragma once

#include "studio/diagnostics/Diagnostics.h"

#include <regex>
#include <sstream>
#include <string>

// R2 F12/AC11: non-expert diagnostics hide protocol terms; raw expert mode shows them.
namespace tb3::ui {

[[nodiscard]] inline std::string redactProtocolTerms(std::string text) {
    static const std::regex address {R"(\s*address=([0-9A-Fa-f]{2}\s?){4})"};
    static const std::regex length {R"(\s*length=\d+)"};
    static const std::regex ccNumber {R"(\s*\bcc=\d+)", std::regex::icase};
    static const std::regex channel {R"(\s*\bchannel=\d+)"};
    static const std::regex hexBytes {R"(\b(F0|F7)(\s[0-9A-F]{2})+)"};
    static const std::regex rq1 {R"(\bRQ1\b)", std::regex::icase};
    static const std::regex dt1 {R"(\bDT1\b)", std::regex::icase};
    static const std::regex deviceCc {R"(\bDEVICE_CC\b)"};
    static const std::regex cc {R"(\bCC\b)"};
    static const std::regex sysex {R"(\bSysEx\b)", std::regex::icase};
    text = std::regex_replace(text, address, "");
    text = std::regex_replace(text, length, "");
    text = std::regex_replace(text, ccNumber, "");
    text = std::regex_replace(text, channel, "");
    text = std::regex_replace(text, hexBytes, "device message");
    text = std::regex_replace(text, rq1, "read request");
    text = std::regex_replace(text, dt1, "device data");
    text = std::regex_replace(text, deviceCc, "Device control");
    text = std::regex_replace(text, cc, "controller");
    text = std::regex_replace(text, sysex, "device message");
    return text;
}

// Standard Device view: counts and origin only. The full report (with protocol
// terms) is shown in expert mode and always written by "Export diagnostics".
[[nodiscard]] inline std::string capabilitySummaryText(const studio::diagnostics::CapabilityReport& report) {
    std::size_t available = 0, unavailable = 0, untested = 0, experimental = 0, historical = 0, session = 0;
    for (const auto& entry : report.entries()) {
        switch (entry.status) {
            case studio::core::CapabilityStatus::Available: ++available; break;
            case studio::core::CapabilityStatus::Unavailable: ++unavailable; break;
            case studio::core::CapabilityStatus::Untested: ++untested; break;
            case studio::core::CapabilityStatus::Experimental: ++experimental; break;
        }
        if (entry.context.origin == studio::diagnostics::EvidenceOrigin::HistoricalRecord) ++historical;
        if (entry.context.origin == studio::diagnostics::EvidenceOrigin::CurrentSession) ++session;
    }
    std::ostringstream out;
    out << "Device capabilities (summary)\n"
        << "Available: " << available << " \xC2\xB7 Not available: " << unavailable << " \xC2\xB7 Not tested: " << untested;
    if (experimental) out << " \xC2\xB7 Experimental: " << experimental;
    out << "\nFrom earlier recorded hardware tests: " << historical << " \xC2\xB7 measured in this session: " << session
        << "\nEarlier results were not re-measured with this device, port or build."
        << "\nTurn on expert mode for details; Export diagnostics writes the full report.";
    return out.str();
}

} // namespace tb3::ui
