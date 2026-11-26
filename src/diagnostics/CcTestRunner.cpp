#include "tb3/diagnostics/CcTestRunner.h"

#include "tb3/protocol/MidiMessageRouter.h"
#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <iomanip>
#include <map>
#include <sstream>
#include <string_view>

namespace tb3::diagnostics {
namespace {

using Bytes = studio::midi::IMidiTransport::Bytes;

Bytes ccMessage(std::uint8_t channel, std::uint8_t controller, std::uint8_t value) {
    return {static_cast<std::uint8_t>(0xb0 | (channel - 1)), controller, value};
}

std::int64_t epochMillis(studio::core::TimePoint value) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(value.time_since_epoch()).count();
}

std::string escapeJson(std::string_view value) {
    std::ostringstream out;
    for (const auto c : value) {
        switch (c) {
            case '\\': out << "\\\\"; break;
            case '"': out << "\\\""; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20)
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
                else
                    out << c;
        }
    }
    return out.str();
}

std::string midiType(std::span<const std::uint8_t> bytes) {
    using protocol::MidiMessageKind;
    switch (protocol::routeMidiMessage(bytes).kind) {
        case MidiMessageKind::Clock: return "CLOCK";
        case MidiMessageKind::Realtime: return "REALTIME";
        case MidiMessageKind::ControlChange: return "CC";
        case MidiMessageKind::NoteOn: return "NOTE_ON";
        case MidiMessageKind::NoteOff: return "NOTE_OFF";
        case MidiMessageKind::SysEx: return "SYSEX";
        case MidiMessageKind::Other: return "OTHER";
    }
    return "OTHER";
}

void classifyMessages(CcTestResult& result, std::vector<CapturedMidiMessage> captured) {
    std::map<std::string, InputCcTestSummary> summaries;
    for (const auto& port : result.config.inputPorts) summaries.emplace(port, InputCcTestSummary {port});

    for (auto& message : captured) {
        ReceivedCcTestMessage received;
        received.inputPort = std::move(message.inputPort);
        received.timestamp = message.timestamp;
        received.bytes = std::move(message.bytes);
        received.decodedType = midiType(received.bytes);
        const auto routed = protocol::routeMidiMessage(received.bytes);
        received.matchingTargetCc = routed.kind == protocol::MidiMessageKind::ControlChange
            && routed.channel == result.config.channel && routed.number == result.config.controller;

        if (received.matchingTargetCc) {
            const auto sent = std::find_if(result.sent.rbegin(), result.sent.rend(), [&](const auto& candidate) {
                return candidate.value == routed.value && candidate.timestamp <= received.timestamp;
            });
            if (sent != result.sent.rend()) {
                received.echo = true;
                received.latencyMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                    received.timestamp - sent->timestamp).count();
            }
        }
        received.unexpectedRelevant = routed.kind == protocol::MidiMessageKind::ControlChange && !received.echo;
        auto& summary = summaries.try_emplace(received.inputPort, InputCcTestSummary {received.inputPort}).first->second;
        summary.echoFound = summary.echoFound || received.echo;
        if (received.unexpectedRelevant) ++summary.unexpectedRelevantCount;
        result.received.push_back(std::move(received));
    }
    for (auto& [_, summary] : summaries) result.inputs.push_back(std::move(summary));
}

bool configurationValid(const CcTestConfig& config) {
    if (config.testId.empty() || config.outputPort.empty() || config.inputPorts.empty() || config.values.empty()) return false;
    if (config.channel < 1 || config.channel > 16 || config.controller > 127 || config.hold.count() < 0) return false;
    return true;
}

} // namespace

std::string toString(RestoreMode mode) {
    switch (mode) {
        case RestoreMode::KnownInitial: return "KNOWN_INITIAL";
        case RestoreMode::ReadableInitial: return "READABLE_INITIAL";
        case RestoreMode::UserSuppliedInitial: return "USER_SUPPLIED_INITIAL";
        case RestoreMode::WrittenTestBaseline: return "WRITTEN_TEST_BASELINE";
        case RestoreMode::NoSafeRestore: return "NO_SAFE_RESTORE";
    }
    return "NO_SAFE_RESTORE";
}

std::string toString(CcTestStatus status) {
    switch (status) {
        case CcTestStatus::Completed: return "COMPLETED";
        case CcTestStatus::RefusedNoSafeRestore: return "REFUSED_NO_SAFE_RESTORE";
        case CcTestStatus::InvalidConfiguration: return "INVALID_CONFIGURATION";
        case CcTestStatus::OpenFailed: return "OPEN_FAILED";
        case CcTestStatus::SendFailed: return "SEND_FAILED";
        case CcTestStatus::RestoreFailed: return "RESTORE_FAILED";
        case CcTestStatus::FinalBaselineFailed: return "FINAL_BASELINE_FAILED";
    }
    return "INVALID_CONFIGURATION";
}

CcTestResult runCcTest(const CcTestConfig& config, ICcTestIo& io) {
    CcTestResult result;
    result.config = config;
    result.startedAt = studio::core::Clock::now();
    result.detail = "MIDI transmission and echo evidence do not prove audible or parameter effect";

    if (!configurationValid(config)) {
        result.status = CcTestStatus::InvalidConfiguration;
        result.finishedAt = studio::core::Clock::now();
        return result;
    }
    const bool usesWrittenBaseline = config.restoreMode == RestoreMode::WrittenTestBaseline;
    if (config.restoreMode == RestoreMode::NoSafeRestore
        || ((config.restoreMode == RestoreMode::KnownInitial
             || config.restoreMode == RestoreMode::UserSuppliedInitial) && !config.initialValue)
        || (usesWrittenBaseline && !config.baselineValue)) {
        result.status = CcTestStatus::RefusedNoSafeRestore;
        result.detail = usesWrittenBaseline
            ? "Test not started: WRITTEN_TEST_BASELINE requires an explicit baseline value"
            : "Test not started: no defensible initial value is available for restore";
        result.finishedAt = studio::core::Clock::now();
        return result;
    }
    if (!io.open(config.outputPort, config.inputPorts)) {
        result.status = CcTestStatus::OpenFailed;
        result.detail = "Could not open output and all requested capture inputs";
        result.finishedAt = studio::core::Clock::now();
        return result;
    }

    result.resolvedInitialValue = config.initialValue;
    result.originalStateKnown = config.restoreMode == RestoreMode::KnownInitial
        || config.restoreMode == RestoreMode::UserSuppliedInitial;
    if (config.restoreMode == RestoreMode::ReadableInitial) {
        result.resolvedInitialValue = io.readValidatedInitial(config.channel, config.controller);
        if (!result.resolvedInitialValue) {
            result.status = CcTestStatus::RefusedNoSafeRestore;
            result.detail = "Test not started: no validated hardware read is available for the initial value";
            classifyMessages(result, io.captured());
            io.close();
            result.finishedAt = studio::core::Clock::now();
            return result;
        }
        result.originalStateKnown = true;
    }

    if (usesWrittenBaseline) {
        const auto baselineBytes = ccMessage(config.channel, config.controller, *config.baselineValue);
        const auto baselineTimestamp = studio::core::Clock::now();
        if (!io.send(baselineBytes)) {
            result.status = CcTestStatus::SendFailed;
            result.detail = "Test baseline send failed; test values were not sent";
            classifyMessages(result, io.captured());
            io.close();
            result.finishedAt = studio::core::Clock::now();
            return result;
        }
        result.baselineWritten = true;
        result.sent.push_back({baselineTimestamp, baselineBytes, *config.baselineValue, false});
        io.wait(config.hold);
    }

    bool sendFailed = false;
    for (const auto value : config.values) {
        const auto bytes = ccMessage(config.channel, config.controller, value);
        const auto timestamp = studio::core::Clock::now();
        if (!io.send(bytes)) {
            sendFailed = true;
            break;
        }
        result.sent.push_back({timestamp, bytes, value, false});
        io.wait(config.hold);
    }

    const auto finalValue = usesWrittenBaseline ? config.baselineValue : result.resolvedInitialValue;
    const auto finalBytes = ccMessage(config.channel, config.controller, *finalValue);
    const auto finalTimestamp = studio::core::Clock::now();
    if (io.send(finalBytes)) {
        result.restoreSent = !usesWrittenBaseline;
        result.finalWriteIsBaseline = usesWrittenBaseline;
        result.sent.push_back({finalTimestamp, finalBytes, *finalValue, !usesWrittenBaseline});
        io.wait(config.hold);
    }

    classifyMessages(result, io.captured());
    io.close();
    if (usesWrittenBaseline && !result.finalWriteIsBaseline) {
        result.status = CcTestStatus::FinalBaselineFailed;
        result.detail = "Final test-baseline send failed; device state may be unknown";
    } else if (!usesWrittenBaseline && !result.restoreSent) {
        result.status = CcTestStatus::RestoreFailed;
        result.detail = "Restore send failed; device state may be unknown";
    } else if (sendFailed) {
        result.status = CcTestStatus::SendFailed;
        result.detail = usesWrittenBaseline
            ? "A test-value send failed; final test baseline was attempted"
            : "A test-value send failed; restore was attempted";
    } else {
        result.status = CcTestStatus::Completed;
        if (usesWrittenBaseline)
            result.detail = "Original device state was unknown and was not restored; final write is the WRITTEN test baseline";
    }
    result.finishedAt = studio::core::Clock::now();
    return result;
}

std::string toJson(const CcTestResult& result) {
    std::ostringstream out;
    out << "{\n"
        << "  \"schema\": \"tb3-cc-test-v1\",\n"
        << "  \"test_id\": \"" << escapeJson(result.config.testId) << "\",\n"
        << "  \"started_at_epoch_ms\": " << epochMillis(result.startedAt) << ",\n"
        << "  \"finished_at_epoch_ms\": " << epochMillis(result.finishedAt) << ",\n"
        << "  \"status\": \"" << toString(result.status) << "\",\n"
        << "  \"detail\": \"" << escapeJson(result.detail) << "\",\n"
        << "  \"output_port\": \"" << escapeJson(result.config.outputPort) << "\",\n"
        << "  \"channel\": " << static_cast<int>(result.config.channel) << ",\n"
        << "  \"cc\": " << static_cast<int>(result.config.controller) << ",\n"
        << "  \"hold_ms\": " << result.config.hold.count() << ",\n"
        << "  \"restore_mode\": \"" << toString(result.config.restoreMode) << "\",\n"
        << "  \"initial_value\": ";
    if (result.resolvedInitialValue) out << static_cast<int>(*result.resolvedInitialValue); else out << "null";
    out << ",\n  \"original_state_known\": " << (result.originalStateKnown ? "true" : "false")
        << ",\n  \"original_state\": \"" << (result.originalStateKnown ? "KNOWN" : "UNKNOWN") << "\""
        << ",\n  \"baseline_value\": ";
    if (result.config.baselineValue) out << static_cast<int>(*result.config.baselineValue); else out << "null";
    out << ",\n  \"baseline_written\": " << (result.baselineWritten ? "true" : "false")
        << ",\n  \"baseline_confidence\": ";
    if (result.config.restoreMode == RestoreMode::WrittenTestBaseline) out << "\"WRITTEN\""; else out << "null";
    out
        << ",\n  \"original_state_restored\": " << (result.originalStateRestored ? "true" : "false")
        << ",\n  \"final_write_is_test_baseline\": " << (result.finalWriteIsBaseline ? "true" : "false");
    out << ",\n  \"restore_sent\": " << (result.restoreSent ? "true" : "false")
        << ",\n  \"restore_verified\": " << (result.restoreVerified ? "true" : "false")
        << ",\n  \"restore_verification\": \""
        << (result.config.restoreMode == RestoreMode::WrittenTestBaseline
                ? "NOT_APPLICABLE; original state intentionally not restored"
                : "MIDI_SEND_ONLY; audible/parameter restore not automatically verified")
        << "\""
        << ",\n  \"capabilities_updated\": false,\n"
        << "  \"warning\": \"Successful MIDI send does not prove audible or parameter effect\",\n"
        << "  \"values\": [";
    for (std::size_t i = 0; i < result.config.values.size(); ++i) {
        if (i) out << ", ";
        out << static_cast<int>(result.config.values[i]);
    }
    out << "],\n  \"sent\": [";
    for (std::size_t i = 0; i < result.sent.size(); ++i) {
        const auto& message = result.sent[i];
        if (i) out << ',';
        out << "\n    {\"timestamp_epoch_ms\": " << epochMillis(message.timestamp)
            << ", \"value\": " << static_cast<int>(message.value)
            << ", \"restore\": " << (message.restore ? "true" : "false")
            << ", \"raw\": \"" << protocol::hex(message.bytes) << "\"}";
    }
    out << (result.sent.empty() ? "" : "\n  ") << "],\n  \"inputs\": [";
    for (std::size_t i = 0; i < result.inputs.size(); ++i) {
        const auto& input = result.inputs[i];
        if (i) out << ',';
        out << "\n    {\"port\": \"" << escapeJson(input.inputPort)
            << "\", \"echo_found\": " << (input.echoFound ? "true" : "false")
            << ", \"unexpected_relevant_count\": " << input.unexpectedRelevantCount << ", \"messages\": [";
        bool first = true;
        for (const auto& message : result.received) {
            if (message.inputPort != input.inputPort) continue;
            if (!first) out << ',';
            first = false;
            out << "\n      {\"timestamp_epoch_ms\": " << epochMillis(message.timestamp)
                << ", \"type\": \"" << message.decodedType
                << "\", \"target_cc\": " << (message.matchingTargetCc ? "true" : "false")
                << ", \"echo\": " << (message.echo ? "true" : "false")
                << ", \"unexpected_relevant\": " << (message.unexpectedRelevant ? "true" : "false")
                << ", \"latency_ms\": ";
            if (message.latencyMs) out << *message.latencyMs; else out << "null";
            out << ", \"raw\": \"" << protocol::hex(message.bytes) << "\"}";
        }
        if (!first) out << "\n    ";
        out << "]}";
    }
    out << (result.inputs.empty() ? "" : "\n  ") << "]\n}\n";
    return out.str();
}

} // namespace tb3::diagnostics
