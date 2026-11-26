#pragma once

#include "studio/core/Types.h"
#include "studio/midi/IMidiTransport.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace tb3::diagnostics {

enum class RestoreMode {
    KnownInitial,
    ReadableInitial,
    UserSuppliedInitial,
    WrittenTestBaseline,
    NoSafeRestore
};
enum class CcTestStatus {
    Completed,
    RefusedNoSafeRestore,
    InvalidConfiguration,
    OpenFailed,
    SendFailed,
    RestoreFailed,
    FinalBaselineFailed
};

struct CcTestConfig {
    std::string testId;
    std::string outputPort;
    std::vector<std::string> inputPorts;
    std::uint8_t channel { 2 }; // one-based
    std::uint8_t controller {};
    std::vector<std::uint8_t> values;
    std::chrono::milliseconds hold { 1000 };
    RestoreMode restoreMode { RestoreMode::NoSafeRestore };
    std::optional<std::uint8_t> initialValue;
    std::optional<std::uint8_t> baselineValue;
};

struct CapturedMidiMessage {
    std::string inputPort;
    studio::core::TimePoint timestamp;
    studio::midi::IMidiTransport::Bytes bytes;
};

struct SentCcMessage {
    studio::core::TimePoint timestamp;
    studio::midi::IMidiTransport::Bytes bytes;
    std::uint8_t value {};
    bool restore { false };
};

struct ReceivedCcTestMessage : CapturedMidiMessage {
    std::string decodedType;
    bool matchingTargetCc { false };
    bool echo { false };
    bool unexpectedRelevant { false };
    std::optional<std::int64_t> latencyMs;
};

struct InputCcTestSummary {
    std::string inputPort;
    bool echoFound { false };
    std::size_t unexpectedRelevantCount {};
};

struct CcTestResult {
    CcTestConfig config;
    CcTestStatus status { CcTestStatus::InvalidConfiguration };
    studio::core::TimePoint startedAt;
    studio::core::TimePoint finishedAt;
    std::optional<std::uint8_t> resolvedInitialValue;
    bool restoreSent { false };
    bool restoreVerified { false };
    bool baselineWritten { false };
    bool finalWriteIsBaseline { false };
    bool originalStateKnown { false };
    bool originalStateRestored { false };
    bool capabilitiesUpdated { false };
    std::string detail;
    std::vector<SentCcMessage> sent;
    std::vector<ReceivedCcTestMessage> received;
    std::vector<InputCcTestSummary> inputs;
};

class ICcTestIo {
public:
    virtual ~ICcTestIo() = default;
    virtual bool open(const std::string& outputPort, std::span<const std::string> inputPorts) = 0;
    virtual void close() = 0;
    virtual bool send(std::span<const std::uint8_t> bytes) = 0;
    virtual void wait(std::chrono::milliseconds duration) = 0;
    [[nodiscard]] virtual std::vector<CapturedMidiMessage> captured() const = 0;
    [[nodiscard]] virtual std::optional<std::uint8_t> readValidatedInitial(std::uint8_t channel,
                                                                          std::uint8_t controller) = 0;
};

[[nodiscard]] CcTestResult runCcTest(const CcTestConfig& config, ICcTestIo& io);
[[nodiscard]] std::string toJson(const CcTestResult& result);
[[nodiscard]] std::string toString(RestoreMode mode);
[[nodiscard]] std::string toString(CcTestStatus status);

} // namespace tb3::diagnostics
