#pragma once

#include "tb3/diagnostics/HarnessResult.h"
#include "tb3/protocol/ProtocolMap.h"

#include <chrono>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace tb3::diagnostics {

struct ExtendedT4Config {
    bool allowWrite { false };
    std::chrono::milliseconds responseTimeout { 2000 };
};

struct ExtendedT4Baseline {
    protocol::Address address;
    studio::midi::IMidiTransport::Bytes payload;
    std::uint8_t originalRetrigger {};
    std::string source;
};

class IExtendedT4Io {
public:
    virtual ~IExtendedT4Io() = default;
    virtual void clearInput() = 0;
    virtual bool send(std::span<const std::uint8_t> bytes) = 0;
    [[nodiscard]] virtual std::optional<studio::midi::IMidiTransport::Bytes>
        waitForSysEx(std::chrono::milliseconds timeout) = 0;
    virtual bool persistBaseline(const ExtendedT4Baseline& baseline) = 0;
};

struct ExtendedT4Result {
    ResultStatus status { ResultStatus::Untested };
    std::vector<TestStepResult> steps;
    std::vector<MidiDiagnostic> midi;
    std::optional<ExtendedT4Baseline> baseline;
    bool testWriteSent { false };
    bool restoreWriteSent { false };
    bool restoreConfirmed { false };
};

[[nodiscard]] ExtendedT4Result runExtendedT4(const ExtendedT4Config& config,
                                              IExtendedT4Io& io,
                                              const protocol::ParameterRegistry& registry);

} // namespace tb3::diagnostics
