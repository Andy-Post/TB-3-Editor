#include "tb3/diagnostics/HarnessAdapters.h"

#include "tb3/protocol/RolandCodec.h"

#include <algorithm>

namespace tb3::diagnostics {
namespace {

PortDiagnostic adaptPort(PortDirection direction, const PortOpenResult& opened) {
    PortDiagnostic port;
    port.direction = direction;
    port.requested = opened.requested;
    port.openedName = opened.name;
    port.openedIdentifier = opened.identifier;
    switch (opened.status) {
        case PortOpenStatus::Opened:
            port.openResult = PortOpenOutcome::Opened;
            port.closeResult = PortCloseOutcome::AttemptedResultUnknown;
            break;
        case PortOpenStatus::NotFound:
            port.openResult = PortOpenOutcome::NotFound;
            port.error = StructuredError {"PORT_NOT_FOUND", "Requested MIDI endpoint was not found"};
            break;
        case PortOpenStatus::OpenFailed:
            port.openResult = PortOpenOutcome::OpenFailed;
            port.error = StructuredError {"PORT_OPEN_FAILED", "Endpoint exists but could not be opened"};
            break;
    }
    return port;
}

ResultStatus ccStatus(CcTestStatus status) {
    switch (status) {
        case CcTestStatus::Completed: return ResultStatus::Pass;
        case CcTestStatus::RefusedNoSafeRestore: return ResultStatus::Skip;
        case CcTestStatus::InvalidConfiguration:
        case CcTestStatus::OpenFailed:
        case CcTestStatus::SendFailed:
        case CcTestStatus::RestoreFailed:
        case CcTestStatus::FinalBaselineFailed: return ResultStatus::Error;
    }
    return ResultStatus::Error;
}

std::chrono::milliseconds elapsed(studio::core::TimePoint startedAt, studio::core::TimePoint finishedAt) {
    if (finishedAt < startedAt) return {};
    return std::chrono::duration_cast<std::chrono::milliseconds>(finishedAt - startedAt);
}

} // namespace

HarnessRunResult makePortHoldHarnessResult(const PortHoldConfig& config,
                                           const PortHoldResult& result,
                                           studio::core::TimePoint startedAt,
                                           studio::core::TimePoint finishedAt,
                                           std::vector<studio::midi::MidiPort> availablePorts,
                                           std::string harnessVersion) {
    HarnessRunResult run;
    run.timestamp = startedAt;
    run.runId = makeRunId("port-hold", startedAt);
    run.harnessVersion = std::move(harnessVersion);
    run.command = "port-hold";
    run.duration = elapsed(startedAt, finishedAt);
    run.availablePorts = std::move(availablePorts);
    run.ports.push_back(adaptPort(PortDirection::Input, result.input));
    run.ports.push_back(adaptPort(PortDirection::Output, result.output));

    for (const auto& port : run.ports) {
        TestStepResult step;
        step.id = port.direction == PortDirection::Input ? "midi.input.open" : "midi.output.open";
        step.description = port.direction == PortDirection::Input ? "Open selected MIDI input" : "Open selected MIDI output";
        step.status = port.openResult == PortOpenOutcome::Opened ? ResultStatus::Pass : ResultStatus::Error;
        step.details["requested"] = port.requested;
        step.details["openResult"] = toString(port.openResult);
        step.details["closeResult"] = toString(port.closeResult);
        step.details["heldMs"] = std::to_string(result.held.count());
        if (port.error) step.error = port.error;
        run.steps.push_back(std::move(step));
    }

    IdentityDiagnostic identity;
    identity.requested = config.probeIdentity;
    identity.timeout = config.identityTimeout;
    identity.responseReceived = result.identityReply.has_value();
    if (result.identityReply) identity.rawResponse = *result.identityReply;
    TestStepResult identityStep;
    identityStep.id = "T1.identity";
    identityStep.description = "Universal Identity Request and TB-3 recognition";
    switch (result.identity) {
        case IdentityProbeStatus::NotRequested:
            identity.status = ResultStatus::Skip;
            identityStep.status = ResultStatus::Skip;
            identityStep.reason = config.probeIdentity
                ? "identity probe not attempted because both MIDI ports were not open"
                : "identity probe not requested";
            break;
        case IdentityProbeStatus::SendFailed:
            identity.status = ResultStatus::Error;
            identity.error = StructuredError {"IDENTITY_SEND_FAILED", "Universal Identity Request could not be sent"};
            identityStep.status = ResultStatus::Error;
            identityStep.error = identity.error;
            break;
        case IdentityProbeStatus::NoReply:
            identity.requestSent = true;
            identity.timedOut = true;
            identity.status = ResultStatus::Fail;
            identity.error = StructuredError {"IDENTITY_TIMEOUT", "No Identity Reply was received before the timeout"};
            identityStep.status = ResultStatus::Fail;
            identityStep.reason = "identity response timeout";
            identityStep.error = identity.error;
            break;
        case IdentityProbeStatus::InvalidReply:
            identity.requestSent = true;
            identity.status = ResultStatus::Fail;
            identity.error = StructuredError {"IDENTITY_INVALID_REPLY", "Identity Reply did not identify a Roland TB-3"};
            identityStep.status = ResultStatus::Fail;
            identityStep.reason = "identity response was not a valid TB-3 identity";
            identityStep.error = identity.error;
            break;
        case IdentityProbeStatus::ValidTb3:
            identity.requestSent = true;
            identity.status = ResultStatus::Pass;
            identityStep.status = ResultStatus::Pass;
            break;
    }
    if (result.identityReply) {
        if (const auto decoded = protocol::decodeIdentityReply(*result.identityReply)) {
            identity.deviceName = decoded->deviceName;
            identity.manufacturer = "Roland (41)";
            identity.familyCode = protocol::hex(decoded->familyCode);
            identity.familyMemberCode = protocol::hex(decoded->familyMemberCode);
            identity.softwareRevisionBytes = protocol::hex(decoded->softwareRevisionBytes);
        }
    }
    run.identity = identity;
    run.steps.push_back(std::move(identityStep));

    TestStepResult ownership;
    ownership.id = "T1.port-ownership";
    ownership.description = "Physical multi-host MIDI port ownership test";
    ownership.status = ResultStatus::Untested;
    ownership.reason = "physical multi-host ownership test pending";
    run.steps.push_back(std::move(ownership));

    if (identity.requestSent)
        run.midi.push_back({MidiDirection::Tx, {}, protocol::encodeIdentityRequest(), "Universal Identity Request", "T1.identity"});
    if (result.identityReply)
        run.midi.push_back({MidiDirection::Rx, {}, *result.identityReply, "Universal Identity Reply", "T1.identity"});

    run.status = aggregateStatus(run.steps);
    return run;
}

HarnessRunResult makeCcTestHarnessResult(const CcTestResult& result,
                                         std::vector<studio::midi::MidiPort> availablePorts,
                                         std::string harnessVersion) {
    HarnessRunResult run;
    run.timestamp = result.startedAt;
    run.runId = makeRunId(result.config.testId.empty() ? "cc-test" : result.config.testId, result.startedAt);
    run.harnessVersion = std::move(harnessVersion);
    run.command = "cc-test";
    run.duration = elapsed(result.startedAt, result.finishedAt);
    run.availablePorts = std::move(availablePorts);

    TestStepResult step;
    step.id = result.config.testId.empty() ? "cc-test.execution" : result.config.testId;
    step.description = "Controlled host-to-device CC test with restore policy";
    step.status = ccStatus(result.status);
    step.details["runnerStatus"] = toString(result.status);
    step.details["capabilitiesUpdated"] = result.capabilitiesUpdated ? "true" : "false";
    step.details["restoreMode"] = toString(result.config.restoreMode);
    step.details["outputPort"] = result.config.outputPort;
    std::string inputPorts;
    for (const auto& input : result.config.inputPorts) {
        if (!inputPorts.empty()) inputPorts += ',';
        inputPorts += input;
    }
    step.details["inputPorts"] = std::move(inputPorts);
    for (std::size_t i = 0; i < result.config.inputPorts.size(); ++i)
        step.details["inputPort." + std::to_string(i)] = result.config.inputPorts[i];
    step.details["channel"] = std::to_string(result.config.channel);
    step.details["controller"] = std::to_string(result.config.controller);
    step.details["holdMs"] = std::to_string(result.config.hold.count());
    for (std::size_t i = 0; i < result.config.values.size(); ++i)
        step.details["value." + std::to_string(i)] = std::to_string(result.config.values[i]);
    if (result.config.initialValue)
        step.details["configuredInitialValue"] = std::to_string(*result.config.initialValue);
    if (result.config.baselineValue)
        step.details["configuredBaselineValue"] = std::to_string(*result.config.baselineValue);
    step.details["originalStateKnown"] = result.originalStateKnown ? "true" : "false";
    step.details["restoreSent"] = result.restoreSent ? "true" : "false";
    step.details["restoreVerified"] = result.restoreVerified ? "true" : "false";
    step.details["baselineWritten"] = result.baselineWritten ? "true" : "false";
    step.details["finalWriteIsBaseline"] = result.finalWriteIsBaseline ? "true" : "false";
    step.details["originalStateRestored"] = result.originalStateRestored ? "true" : "false";
    if (result.resolvedInitialValue)
        step.details["resolvedInitialValue"] = std::to_string(*result.resolvedInitialValue);
    for (const auto& input : result.inputs) {
        const auto prefix = "input." + input.inputPort + '.';
        step.details[prefix + "echoFound"] = input.echoFound ? "true" : "false";
        step.details[prefix + "unexpectedRelevantCount"] = std::to_string(input.unexpectedRelevantCount);
    }
    if (!result.detail.empty()) step.reason = result.detail;
    if (step.status == ResultStatus::Error)
        step.error = StructuredError {toString(result.status), result.detail};
    run.steps.push_back(std::move(step));

    for (const auto& sent : result.sent) {
        const auto relative = elapsed(result.startedAt, sent.timestamp);
        run.midi.push_back({MidiDirection::Tx, relative, sent.bytes,
                            sent.restore ? "CC restore" : "CC test value", run.steps.front().id});
    }
    for (const auto& received : result.received) {
        const auto relative = elapsed(result.startedAt, received.timestamp);
        std::string context = "Capture input " + received.inputPort + " (" + received.decodedType + ')';
        context += received.matchingTargetCc ? "; matchingTargetCc=true" : "; matchingTargetCc=false";
        context += received.echo ? "; echo=true" : "; echo=false";
        context += received.unexpectedRelevant ? "; unexpectedRelevant=true" : "; unexpectedRelevant=false";
        if (received.latencyMs) context += "; latencyMs=" + std::to_string(*received.latencyMs);
        run.midi.push_back({MidiDirection::Rx, relative, received.bytes,
                            std::move(context), run.steps.front().id});
    }
    run.status = aggregateStatus(run.steps);
    return run;
}

} // namespace tb3::diagnostics
