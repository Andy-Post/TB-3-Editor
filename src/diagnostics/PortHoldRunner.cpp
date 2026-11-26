#include "tb3/diagnostics/PortHoldRunner.h"

#include "tb3/protocol/RolandCodec.h"

namespace tb3::diagnostics {

PortHoldResult runPortHold(const PortHoldConfig& config, IPortHoldIo& io) {
    PortHoldResult result;
    result.input = io.openInput(config.inputPort);
    result.output = io.openOutput(config.outputPort);

    if (config.probeIdentity && result.input.opened() && result.output.opened()) {
        const auto request = protocol::encodeIdentityRequest();
        if (!io.send(request)) {
            result.identity = IdentityProbeStatus::SendFailed;
        } else if (auto reply = io.waitForIdentity(config.identityTimeout)) {
            result.identityReply = *reply;
            const auto decoded = protocol::decodeIdentityReply(*reply);
            result.identity = decoded && decoded->isTb3
                ? IdentityProbeStatus::ValidTb3
                : IdentityProbeStatus::InvalidReply;
        } else {
            result.identity = IdentityProbeStatus::NoReply;
        }
    }

    if ((result.input.opened() || result.output.opened()) && config.hold.count() > 0) {
        io.wait(config.hold);
        result.held = config.hold;
    }
    io.close();
    return result;
}

const char* toString(PortOpenStatus status) {
    switch (status) {
        case PortOpenStatus::Opened: return "OPEN";
        case PortOpenStatus::NotFound: return "NOT_FOUND";
        case PortOpenStatus::OpenFailed: return "OPEN_FAILED";
    }
    return "UNKNOWN";
}

const char* toString(IdentityProbeStatus status) {
    switch (status) {
        case IdentityProbeStatus::NotRequested: return "NOT_REQUESTED";
        case IdentityProbeStatus::SendFailed: return "SEND_FAILED";
        case IdentityProbeStatus::NoReply: return "NO_REPLY";
        case IdentityProbeStatus::InvalidReply: return "INVALID_REPLY";
        case IdentityProbeStatus::ValidTb3: return "VALID_TB3";
    }
    return "UNKNOWN";
}

} // namespace tb3::diagnostics
