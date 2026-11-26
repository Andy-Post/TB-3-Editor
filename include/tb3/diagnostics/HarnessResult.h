#pragma once

#include "studio/core/Types.h"
#include "studio/midi/IMidiTransport.h"

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tb3::diagnostics {

inline constexpr int harnessResultSchemaVersion = 1;

enum class ResultStatus { Pass, Fail, Skip, Untested, Error };
enum class OutputFormat { Text, Json, Jsonl };
enum class PortDirection { Input, Output };
enum class PortOpenOutcome { NotAttempted, Opened, NotFound, OpenFailed };
enum class PortCloseOutcome { NotApplicable, AttemptedResultUnknown, Closed, CloseFailed };
enum class MidiDirection { Tx, Rx };

struct StructuredError {
    std::string code;
    std::string message;
};

struct PortDiagnostic {
    PortDirection direction { PortDirection::Input };
    std::string requested;
    std::string openedName;
    std::string openedIdentifier;
    PortOpenOutcome openResult { PortOpenOutcome::NotAttempted };
    PortCloseOutcome closeResult { PortCloseOutcome::NotApplicable };
    std::optional<StructuredError> error;
};

struct IdentityDiagnostic {
    bool requested { false };
    bool requestSent { false };
    bool responseReceived { false };
    bool timedOut { false };
    std::chrono::milliseconds timeout {};
    ResultStatus status { ResultStatus::Skip };
    std::string deviceName;
    std::string manufacturer;
    std::string familyCode;
    std::string familyMemberCode;
    std::string softwareRevisionBytes;
    studio::midi::IMidiTransport::Bytes rawResponse;
    std::optional<StructuredError> error;
};

struct TestStepResult {
    std::string id;
    std::string description;
    ResultStatus status { ResultStatus::Untested };
    std::optional<std::chrono::milliseconds> duration;
    std::map<std::string, std::string> details;
    std::optional<std::string> reason;
    std::optional<StructuredError> error;
};

struct MidiDiagnostic {
    MidiDirection direction { MidiDirection::Tx };
    std::chrono::milliseconds relativeTime {};
    studio::midi::IMidiTransport::Bytes bytes;
    std::string context;
    std::string stepId;
};

struct HarnessRunResult {
    int schemaVersion { harnessResultSchemaVersion };
    std::string runId;
    studio::core::TimePoint timestamp;
    std::string harnessVersion;
    std::string command;
    std::chrono::milliseconds duration {};
    ResultStatus status { ResultStatus::Untested };
    std::vector<studio::midi::MidiPort> availablePorts;
    std::vector<PortDiagnostic> ports;
    std::optional<IdentityDiagnostic> identity;
    std::vector<TestStepResult> steps;
    std::vector<MidiDiagnostic> midi;
    std::optional<StructuredError> error;
};

[[nodiscard]] const char* toString(ResultStatus status);
[[nodiscard]] const char* toString(OutputFormat format);
[[nodiscard]] const char* toString(PortDirection direction);
[[nodiscard]] const char* toString(PortOpenOutcome outcome);
[[nodiscard]] const char* toString(PortCloseOutcome outcome);
[[nodiscard]] const char* toString(MidiDirection direction);
[[nodiscard]] std::optional<OutputFormat> parseOutputFormat(const std::string& value);
[[nodiscard]] ResultStatus aggregateStatus(const std::vector<TestStepResult>& steps);
[[nodiscard]] std::string makeRunId(const std::string& command, studio::core::TimePoint timestamp);
[[nodiscard]] std::string formatHarnessTimestamp(studio::core::TimePoint timestamp);
[[nodiscard]] std::string renderText(const HarnessRunResult& result);
[[nodiscard]] std::string renderJson(const HarnessRunResult& result);
[[nodiscard]] std::string renderJsonl(const HarnessRunResult& result);
[[nodiscard]] std::string render(const HarnessRunResult& result, OutputFormat format);

} // namespace tb3::diagnostics
