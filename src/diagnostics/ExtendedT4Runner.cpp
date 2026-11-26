#include "tb3/diagnostics/ExtendedT4Runner.h"

#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <stdexcept>

namespace tb3::diagnostics {
namespace {

using Bytes = studio::midi::IMidiTransport::Bytes;

struct Context {
    ExtendedT4Result& result;
    studio::core::TimePoint startedAt;
};

void recordMidi(Context& context, MidiDirection direction, const Bytes& bytes,
                std::string label, const std::string& stepId) {
    context.result.midi.push_back({direction,
        std::chrono::duration_cast<std::chrono::milliseconds>(studio::core::Clock::now() - context.startedAt),
        bytes, std::move(label), stepId});
}

bool validatePayload(const protocol::BlockDefinition& block, const Bytes& payload,
                     const protocol::ParameterRegistry& registry, std::string& failure) {
    for (const auto* parameter : registry.parametersIn(block.id)) {
        if (!parameter->address) continue;
        const auto offset = parameter->address->linear() - block.start.linear();
        if (offset + parameter->byteLength() > payload.size()) {
            failure = "parameter outside returned block: " + parameter->id;
            return false;
        }
        try {
            const auto decoded = parameter->decodeValue(
                std::span<const std::uint8_t>(payload).subspan(offset, parameter->byteLength()));
            (void)decoded;
        } catch (const std::exception& error) {
            failure = "invalid " + parameter->id + ": " + error.what();
            return false;
        }
    }
    return true;
}

std::optional<Bytes> readBlock(Context& context, IExtendedT4Io& io,
                               const protocol::ParameterRegistry& registry,
                               const protocol::BlockDefinition& block,
                               std::chrono::milliseconds timeout,
                               const std::string& stepId, std::string& failure) {
    io.clearInput();
    const auto request = protocol::encodeRq1(protocol::defaultDeviceId, block.start, block.size);
    if (!io.send(request)) {
        failure = "RQ1 send failed";
        return std::nullopt;
    }
    recordMidi(context, MidiDirection::Tx, request, "RQ1 " + block.name, stepId);

    const auto response = io.waitForSysEx(timeout);
    if (!response) {
        failure = "timed out waiting for DT1";
        return std::nullopt;
    }
    recordMidi(context, MidiDirection::Rx, *response, "DT1 candidate " + block.name, stepId);
    const auto decoded = protocol::decodeDt1(*response, protocol::defaultDeviceId, registry, true);
    if (!decoded.message) {
        failure = "DT1 rejected by RolandCodec: " + protocol::toString(decoded.error);
        return std::nullopt;
    }
    if (decoded.message->address != block.start) {
        failure = "wrong DT1 address: expected " + block.start.hex() + ", received "
            + decoded.message->address.hex();
        return std::nullopt;
    }
    if (decoded.message->data.size() != block.size) {
        failure = "wrong DT1 payload size: expected " + std::to_string(block.size) + ", received "
            + std::to_string(decoded.message->data.size());
        return std::nullopt;
    }
    if (!validatePayload(block, decoded.message->data, registry, failure)) return std::nullopt;
    return decoded.message->data;
}

TestStepResult readStep(Context& context, IExtendedT4Io& io,
                        const protocol::ParameterRegistry& registry,
                        protocol::BlockId blockId, std::chrono::milliseconds timeout,
                        std::string id, std::string description, std::optional<Bytes>& payload) {
    TestStepResult step;
    step.id = std::move(id);
    step.description = std::move(description);
    const auto started = studio::core::Clock::now();
    const auto& block = registry.block(blockId);
    std::string failure;
    payload = readBlock(context, io, registry, block, timeout, step.id, failure);
    step.duration = std::chrono::duration_cast<std::chrono::milliseconds>(studio::core::Clock::now() - started);
    step.details["protocol"] = "RE/Extended (unofficial)";
    step.details["source"] = block.source;
    step.details["expectedAddress"] = block.start.hex();
    step.details["expectedPayloadBytes"] = std::to_string(block.size);
    if (!payload) {
        step.status = ResultStatus::Fail;
        step.reason = failure;
        return step;
    }
    step.status = ResultStatus::Pass;
    step.details["payload"] = protocol::hex(*payload);
    return step;
}

void finish(ExtendedT4Result& result) {
    result.status = aggregateStatus(result.steps);
}

} // namespace

ExtendedT4Result runExtendedT4(const ExtendedT4Config& config, IExtendedT4Io& io,
                               const protocol::ParameterRegistry& registry) {
    ExtendedT4Result result;
    Context context {result, studio::core::Clock::now()};
    std::optional<Bytes> lfoPayload;
    result.steps.push_back(readStep(context, io, registry, protocol::BlockId::ExtendedLfo,
                                    config.responseTimeout, "T4.extended.lfo.read",
                                    "Read and validate the complete unofficial LFO block", lfoPayload));
    if (!lfoPayload) {
        finish(result);
        return result;
    }

    std::optional<Bytes> vcfPayload;
    result.steps.push_back(readStep(context, io, registry, protocol::BlockId::ExtendedVcf,
                                    config.responseTimeout, "T4.extended.vcf.read",
                                    "Read and validate the complete unofficial VCF block", vcfPayload));
    if (!vcfPayload || !config.allowWrite) {
        finish(result);
        return result;
    }

    TestStepResult step;
    step.id = "T4.extended.lfo-retrigger.write-roundtrip-restore";
    step.description = "Toggle only LFO Retrigger, verify, restore, and byte-compare the full LFO block";
    const auto started = studio::core::Clock::now();
    const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
    const auto& retrigger = registry.byId("extended-lfo-retrigger");
    const auto retriggerOffset = retrigger.address->linear() - lfo.start.linear();
    const auto original = (*lfoPayload)[retriggerOffset];
    if (original > 1) {
        step.status = ResultStatus::Fail;
        step.reason = "baseline LFO Retrigger is outside the proven 0|1 range";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }

    result.baseline = ExtendedT4Baseline {lfo.start, *lfoPayload, original, lfo.source};
    if (!io.persistBaseline(*result.baseline)) {
        step.status = ResultStatus::Error;
        step.reason = "baseline persistence failed; no write was sent";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }

    const auto testValue = static_cast<std::uint8_t>(original == 0 ? 1 : 0);
    const auto testWrite = protocol::encodeDt1(protocol::defaultDeviceId, *retrigger.address,
                                               std::array<std::uint8_t, 1> {testValue});
    if (!io.send(testWrite)) {
        step.status = ResultStatus::Fail;
        step.reason = "test DT1 send failed; no further write was attempted";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }
    result.testWriteSent = true;
    recordMidi(context, MidiDirection::Tx, testWrite, "DT1 test write: LFO Retrigger", step.id);

    std::string failure;
    const auto changed = readBlock(context, io, registry, lfo, config.responseTimeout, step.id, failure);
    if (!changed) {
        step.status = ResultStatus::Fail;
        step.reason = "post-write validation failed: " + failure + "; restore was not attempted";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }
    auto expectedChanged = *lfoPayload;
    expectedChanged[retriggerOffset] = testValue;
    if (*changed != expectedChanged) {
        step.status = ResultStatus::Fail;
        step.reason = "post-write LFO block changed outside the single expected byte; restore was not attempted";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }

    const auto restoreWrite = protocol::encodeDt1(protocol::defaultDeviceId, *retrigger.address,
                                                  std::array<std::uint8_t, 1> {original});
    if (!io.send(restoreWrite)) {
        step.status = ResultStatus::Fail;
        step.reason = "restore DT1 send failed; device state may still contain the test value";
        result.steps.push_back(std::move(step));
        finish(result);
        return result;
    }
    result.restoreWriteSent = true;
    recordMidi(context, MidiDirection::Tx, restoreWrite, "DT1 restore: LFO Retrigger", step.id);

    failure.clear();
    const auto restored = readBlock(context, io, registry, lfo, config.responseTimeout, step.id, failure);
    if (!restored) {
        step.status = ResultStatus::Fail;
        step.reason = "restore confirmation failed: " + failure;
    } else if (*restored != *lfoPayload) {
        step.status = ResultStatus::Fail;
        step.reason = "final LFO payload differs byte-for-byte from the persisted baseline";
    } else {
        result.restoreConfirmed = true;
        step.status = ResultStatus::Pass;
        step.details["address"] = retrigger.address->hex();
        step.details["allowedValues"] = "0|1";
        step.details["originalValue"] = std::to_string(original);
        step.details["testValue"] = std::to_string(testValue);
        step.details["baselinePayload"] = protocol::hex(*lfoPayload);
        step.details["finalPayload"] = protocol::hex(*restored);
        step.details["restore"] = "confirmed by exact full-block byte comparison";
    }
    step.duration = std::chrono::duration_cast<std::chrono::milliseconds>(studio::core::Clock::now() - started);
    result.steps.push_back(std::move(step));
    finish(result);
    return result;
}

} // namespace tb3::diagnostics
