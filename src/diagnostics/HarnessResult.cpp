#include "tb3/diagnostics/HarnessResult.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace tb3::diagnostics {
namespace {

std::int64_t epochMillis(studio::core::TimePoint value) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(value.time_since_epoch()).count();
}

std::string jsonEscape(std::string_view value) {
    std::ostringstream out;
    for (const unsigned char c : value) {
        switch (c) {
            case '\\': out << "\\\\"; break;
            case '"': out << "\\\""; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
                } else {
                    out << static_cast<char>(c);
                }
        }
    }
    return out.str();
}

std::string jsonQuote(std::string_view value) {
    return '"' + jsonEscape(value) + '"';
}

const char* jsonBool(bool value) { return value ? "true" : "false"; }

std::string rawHex(const studio::midi::IMidiTransport::Bytes& bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i) out << ' ';
        out << std::setw(2) << static_cast<int>(bytes[i]);
    }
    return out.str();
}

std::string errorJson(const std::optional<StructuredError>& error) {
    if (!error) return "null";
    return "{\"code\":" + jsonQuote(error->code) + ",\"message\":" + jsonQuote(error->message) + '}';
}

ResultStatus portStatus(const PortDiagnostic& port) {
    switch (port.openResult) {
        case PortOpenOutcome::Opened:
            return port.closeResult == PortCloseOutcome::CloseFailed ? ResultStatus::Error : ResultStatus::Pass;
        case PortOpenOutcome::NotAttempted: return ResultStatus::Skip;
        case PortOpenOutcome::NotFound:
        case PortOpenOutcome::OpenFailed: return ResultStatus::Error;
    }
    return ResultStatus::Error;
}

std::string portJson(const PortDiagnostic& port) {
    std::ostringstream out;
    out << "{\"direction\":" << jsonQuote(toString(port.direction))
        << ",\"status\":" << jsonQuote(toString(portStatus(port)))
        << ",\"requested\":" << jsonQuote(port.requested)
        << ",\"openedName\":" << (port.openedName.empty() ? "null" : jsonQuote(port.openedName))
        << ",\"openedIdentifier\":" << (port.openedIdentifier.empty() ? "null" : jsonQuote(port.openedIdentifier))
        << ",\"openResult\":" << jsonQuote(toString(port.openResult))
        << ",\"closeResult\":" << jsonQuote(toString(port.closeResult))
        << ",\"error\":" << errorJson(port.error) << '}';
    return out.str();
}

std::string availablePortJson(const studio::midi::MidiPort& port) {
    std::ostringstream out;
    out << "{\"identifier\":" << jsonQuote(port.identifier)
        << ",\"name\":" << jsonQuote(port.name)
        << ",\"input\":" << jsonBool(port.input)
        << ",\"output\":" << jsonBool(port.output) << '}';
    return out.str();
}

std::string identityJson(const IdentityDiagnostic& identity) {
    std::ostringstream out;
    out << "{\"status\":" << jsonQuote(toString(identity.status))
        << ",\"requested\":" << jsonBool(identity.requested)
        << ",\"requestSent\":" << jsonBool(identity.requestSent)
        << ",\"responseReceived\":" << jsonBool(identity.responseReceived)
        << ",\"timedOut\":" << jsonBool(identity.timedOut)
        << ",\"timeoutMs\":" << identity.timeout.count()
        << ",\"deviceName\":" << (identity.deviceName.empty() ? "null" : jsonQuote(identity.deviceName))
        << ",\"manufacturer\":" << (identity.manufacturer.empty() ? "null" : jsonQuote(identity.manufacturer))
        << ",\"familyCode\":" << (identity.familyCode.empty() ? "null" : jsonQuote(identity.familyCode))
        << ",\"familyMemberCode\":" << (identity.familyMemberCode.empty() ? "null" : jsonQuote(identity.familyMemberCode))
        << ",\"softwareRevisionBytes\":"
        << (identity.softwareRevisionBytes.empty() ? "null" : jsonQuote(identity.softwareRevisionBytes))
        << ",\"rawResponse\":" << (identity.rawResponse.empty() ? "null" : jsonQuote(rawHex(identity.rawResponse)))
        << ",\"error\":" << errorJson(identity.error) << '}';
    return out.str();
}

std::string stepJson(const TestStepResult& step) {
    std::ostringstream out;
    out << "{\"id\":" << jsonQuote(step.id)
        << ",\"description\":" << jsonQuote(step.description)
        << ",\"status\":" << jsonQuote(toString(step.status))
        << ",\"durationMs\":";
    if (step.duration) out << step.duration->count(); else out << "null";
    out << ",\"details\":{";
    bool first = true;
    for (const auto& [key, value] : step.details) {
        if (!first) out << ',';
        first = false;
        out << jsonQuote(key) << ':' << jsonQuote(value);
    }
    out << "},\"reason\":" << (step.reason ? jsonQuote(*step.reason) : "null")
        << ",\"error\":" << errorJson(step.error) << '}';
    return out.str();
}

std::string midiJson(const MidiDiagnostic& event) {
    std::ostringstream out;
    out << "{\"direction\":" << jsonQuote(toString(event.direction))
        << ",\"relativeTimeMs\":" << event.relativeTime.count()
        << ",\"raw\":" << jsonQuote(rawHex(event.bytes))
        << ",\"context\":" << jsonQuote(event.context)
        << ",\"stepId\":" << (event.stepId.empty() ? "null" : jsonQuote(event.stepId)) << '}';
    return out.str();
}

int severity(ResultStatus status) {
    switch (status) {
        case ResultStatus::Pass: return 0;
        case ResultStatus::Skip: return 1;
        case ResultStatus::Untested: return 2;
        case ResultStatus::Fail: return 3;
        case ResultStatus::Error: return 4;
    }
    return 4;
}

} // namespace

const char* toString(ResultStatus status) {
    switch (status) {
        case ResultStatus::Pass: return "PASS";
        case ResultStatus::Fail: return "FAIL";
        case ResultStatus::Skip: return "SKIP";
        case ResultStatus::Untested: return "UNTESTED";
        case ResultStatus::Error: return "ERROR";
    }
    return "ERROR";
}

const char* toString(OutputFormat format) {
    switch (format) {
        case OutputFormat::Text: return "text";
        case OutputFormat::Json: return "json";
        case OutputFormat::Jsonl: return "jsonl";
    }
    return "text";
}

const char* toString(PortDirection direction) {
    return direction == PortDirection::Input ? "INPUT" : "OUTPUT";
}

const char* toString(PortOpenOutcome outcome) {
    switch (outcome) {
        case PortOpenOutcome::NotAttempted: return "NOT_ATTEMPTED";
        case PortOpenOutcome::Opened: return "OPENED";
        case PortOpenOutcome::NotFound: return "NOT_FOUND";
        case PortOpenOutcome::OpenFailed: return "OPEN_FAILED";
    }
    return "NOT_ATTEMPTED";
}

const char* toString(PortCloseOutcome outcome) {
    switch (outcome) {
        case PortCloseOutcome::NotApplicable: return "NOT_APPLICABLE";
        case PortCloseOutcome::AttemptedResultUnknown: return "ATTEMPTED_RESULT_UNKNOWN";
        case PortCloseOutcome::Closed: return "CLOSED";
        case PortCloseOutcome::CloseFailed: return "CLOSE_FAILED";
    }
    return "NOT_APPLICABLE";
}

const char* toString(MidiDirection direction) {
    return direction == MidiDirection::Tx ? "TX" : "RX";
}

std::optional<OutputFormat> parseOutputFormat(const std::string& value) {
    if (value == "text") return OutputFormat::Text;
    if (value == "json") return OutputFormat::Json;
    if (value == "jsonl") return OutputFormat::Jsonl;
    return std::nullopt;
}

ResultStatus aggregateStatus(const std::vector<TestStepResult>& steps) {
    if (steps.empty()) return ResultStatus::Skip;
    ResultStatus result = ResultStatus::Pass;
    for (const auto& step : steps)
        if (severity(step.status) > severity(result)) result = step.status;
    return result;
}

std::string makeRunId(const std::string& command, studio::core::TimePoint timestamp) {
    std::string safeCommand = command;
    std::replace_if(safeCommand.begin(), safeCommand.end(), [](unsigned char c) {
        return !std::isalnum(c) && c != '-' && c != '_';
    }, '-');
    return "tb3-" + safeCommand + '-' + std::to_string(epochMillis(timestamp));
}

std::string formatHarnessTimestamp(studio::core::TimePoint timestamp) {
    if (timestamp == studio::core::TimePoint {}) return "1970-01-01T00:00:00Z";
    const auto value = studio::core::Clock::to_time_t(timestamp);
    std::tm tm {};
#ifdef _WIN32
    gmtime_s(&tm, &value);
#else
    gmtime_r(&value, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return out.str();
}

std::string renderText(const HarnessRunResult& result) {
    std::ostringstream out;
    out << "TB-3 Hardware Harness Result\n"
        << "Schema: " << result.schemaVersion << '\n'
        << "Run: " << result.runId << '\n'
        << "Timestamp: " << formatHarnessTimestamp(result.timestamp) << '\n'
        << "Harness version: " << (result.harnessVersion.empty() ? "-" : result.harnessVersion) << '\n'
        << "Command: " << result.command << '\n'
        << "Duration: " << result.duration.count() << " ms\n"
        << "Status: " << toString(result.status) << "\n";
    if (result.error) out << "Error: " << result.error->code << ": " << result.error->message << '\n';

    if (!result.availablePorts.empty()) {
        out << "\nAvailable MIDI ports:\n";
        for (const auto& port : result.availablePorts)
            out << "  " << (port.input ? "IN" : "OUT") << " id='" << port.identifier << "' name='" << port.name << "'\n";
    }
    if (!result.ports.empty()) {
        out << "\nPorts:\n";
        for (const auto& port : result.ports) {
            out << "  MIDI " << (port.direction == PortDirection::Input ? "Input" : "Output") << ": "
                << toString(portStatus(port)) << " (" << toString(port.openResult) << ")"
                << " requested='" << port.requested << "'";
            if (!port.openedName.empty()) out << " opened='" << port.openedName << "'";
            out << " close=" << toString(port.closeResult) << '\n';
            if (port.error) out << "    Error: " << port.error->code << ": " << port.error->message << '\n';
        }
    }
    if (result.identity) {
        const auto& identity = *result.identity;
        out << "\nIdentity: " << toString(identity.status)
            << " (requested=" << (identity.requested ? "yes" : "no")
            << ", sent=" << (identity.requestSent ? "yes" : "no")
            << ", response=" << (identity.responseReceived ? "yes" : "no")
            << ", timeout=" << (identity.timedOut ? "yes" : "no") << ")\n";
        if (!identity.deviceName.empty()) out << "  Device: " << identity.deviceName << '\n';
        if (!identity.rawResponse.empty()) out << "  Raw: " << rawHex(identity.rawResponse) << '\n';
        if (identity.error) out << "  Error: " << identity.error->code << ": " << identity.error->message << '\n';
    }
    if (!result.steps.empty()) {
        out << "\nSteps:\n";
        for (const auto& step : result.steps) {
            out << "  " << step.id << ": " << toString(step.status) << " - " << step.description << '\n';
            if (step.reason) out << "    Reason: " << *step.reason << '\n';
            if (step.duration) out << "    Duration: " << step.duration->count() << " ms\n";
            for (const auto& [key, value] : step.details) out << "    " << key << ": " << value << '\n';
            if (step.error) out << "    Error: " << step.error->code << ": " << step.error->message << '\n';
        }
    }
    if (!result.midi.empty()) {
        out << "\nMIDI diagnostics:\n";
        const auto shown = std::min<std::size_t>(result.midi.size(), 20);
        for (std::size_t i = 0; i < shown; ++i) {
            const auto& event = result.midi[i];
            out << "  +" << event.relativeTime.count() << " ms " << toString(event.direction)
                << " [" << rawHex(event.bytes) << "] context='" << event.context << "'"
                << (event.stepId.empty() ? "" : " step='" + event.stepId + "'") << '\n';
        }
        if (shown < result.midi.size())
            out << "  ... " << (result.midi.size() - shown) << " additional MIDI events omitted from text output\n";
    }
    return out.str();
}

std::string renderJson(const HarnessRunResult& result) {
    std::ostringstream out;
    out << "{\n"
        << "  \"schemaVersion\": " << result.schemaVersion << ",\n"
        << "  \"runId\": " << jsonQuote(result.runId) << ",\n"
        << "  \"timestamp\": " << jsonQuote(formatHarnessTimestamp(result.timestamp)) << ",\n"
        << "  \"timestampEpochMs\": " << epochMillis(result.timestamp) << ",\n"
        << "  \"harnessVersion\": " << (result.harnessVersion.empty() ? "null" : jsonQuote(result.harnessVersion)) << ",\n"
        << "  \"command\": " << jsonQuote(result.command) << ",\n"
        << "  \"durationMs\": " << result.duration.count() << ",\n"
        << "  \"status\": " << jsonQuote(toString(result.status)) << ",\n"
        << "  \"environment\": {\n    \"availablePorts\": [";
    for (std::size_t i = 0; i < result.availablePorts.size(); ++i) {
        if (i) out << ',';
        out << "\n      " << availablePortJson(result.availablePorts[i]);
    }
    if (!result.availablePorts.empty()) out << '\n' << "    ";
    out << "],\n    \"ports\": [";
    for (std::size_t i = 0; i < result.ports.size(); ++i) {
        if (i) out << ',';
        out << "\n      " << portJson(result.ports[i]);
    }
    if (!result.ports.empty()) out << '\n' << "    ";
    out << "]\n  },\n"
        << "  \"identity\": " << (result.identity ? identityJson(*result.identity) : "null") << ",\n"
        << "  \"steps\": [";
    for (std::size_t i = 0; i < result.steps.size(); ++i) {
        if (i) out << ',';
        out << "\n    " << stepJson(result.steps[i]);
    }
    if (!result.steps.empty()) out << '\n' << "  ";
    out << "],\n  \"midi\": [";
    for (std::size_t i = 0; i < result.midi.size(); ++i) {
        if (i) out << ',';
        out << "\n    " << midiJson(result.midi[i]);
    }
    if (!result.midi.empty()) out << '\n' << "  ";
    out << "],\n  \"error\": " << errorJson(result.error) << "\n}\n";
    return out.str();
}

std::string renderJsonl(const HarnessRunResult& result) {
    const auto prefix = "\"schemaVersion\":" + std::to_string(result.schemaVersion)
        + ",\"runId\":" + jsonQuote(result.runId);
    std::ostringstream out;
    out << '{' << prefix << ",\"event\":\"run_start\",\"timestamp\":"
        << jsonQuote(formatHarnessTimestamp(result.timestamp)) << ",\"timestampEpochMs\":" << epochMillis(result.timestamp)
        << ",\"harnessVersion\":" << (result.harnessVersion.empty() ? "null" : jsonQuote(result.harnessVersion))
        << ",\"command\":" << jsonQuote(result.command) << "}\n";
    for (const auto& port : result.availablePorts)
        out << '{' << prefix << ",\"event\":\"available_port\",\"port\":" << availablePortJson(port) << "}\n";
    for (const auto& port : result.ports)
        out << '{' << prefix << ",\"event\":\"port\",\"port\":" << portJson(port) << "}\n";
    if (result.identity)
        out << '{' << prefix << ",\"event\":\"identity\",\"identity\":" << identityJson(*result.identity) << "}\n";
    for (const auto& step : result.steps)
        out << '{' << prefix << ",\"event\":\"step\",\"step\":" << stepJson(step) << "}\n";
    for (const auto& event : result.midi)
        out << '{' << prefix << ",\"event\":\"midi\",\"midi\":" << midiJson(event) << "}\n";
    out << '{' << prefix << ",\"event\":\"run_complete\",\"durationMs\":" << result.duration.count()
        << ",\"status\":" << jsonQuote(toString(result.status))
        << ",\"error\":" << errorJson(result.error) << "}\n";
    return out.str();
}

std::string render(const HarnessRunResult& result, OutputFormat format) {
    switch (format) {
        case OutputFormat::Text: return renderText(result);
        case OutputFormat::Json: return renderJson(result);
        case OutputFormat::Jsonl: return renderJsonl(result);
    }
    return renderText(result);
}

} // namespace tb3::diagnostics
