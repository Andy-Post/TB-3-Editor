#pragma once

#include "studio/midi/IMidiTransport.h"

#include <chrono>
#include <optional>
#include <span>
#include <string>

namespace tb3::diagnostics {

enum class PortOpenStatus { Opened, NotFound, OpenFailed };

struct PortOpenResult {
    PortOpenStatus status { PortOpenStatus::NotFound };
    std::string requested;
    std::string name;
    std::string identifier;

    [[nodiscard]] bool opened() const { return status == PortOpenStatus::Opened; }
};

enum class IdentityProbeStatus { NotRequested, SendFailed, NoReply, InvalidReply, ValidTb3 };

struct PortHoldConfig {
    std::string inputPort;
    std::string outputPort;
    std::chrono::milliseconds hold { 30000 };
    bool probeIdentity { false };
    std::chrono::milliseconds identityTimeout { 1500 };
};

struct PortHoldResult {
    PortOpenResult input;
    PortOpenResult output;
    IdentityProbeStatus identity { IdentityProbeStatus::NotRequested };
    std::optional<studio::midi::IMidiTransport::Bytes> identityReply;
    std::chrono::milliseconds held {};
};

class IPortHoldIo {
public:
    using Bytes = studio::midi::IMidiTransport::Bytes;

    virtual ~IPortHoldIo() = default;
    virtual PortOpenResult openInput(const std::string& port) = 0;
    virtual PortOpenResult openOutput(const std::string& port) = 0;
    virtual bool send(std::span<const std::uint8_t> bytes) = 0;
    virtual std::optional<Bytes> waitForIdentity(std::chrono::milliseconds timeout) = 0;
    virtual void wait(std::chrono::milliseconds duration) = 0;
    virtual void close() = 0;
};

[[nodiscard]] PortHoldResult runPortHold(const PortHoldConfig& config, IPortHoldIo& io);
[[nodiscard]] const char* toString(PortOpenStatus status);
[[nodiscard]] const char* toString(IdentityProbeStatus status);

} // namespace tb3::diagnostics
