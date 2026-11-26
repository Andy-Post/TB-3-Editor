#include "tb3/automation/HostParameterApi.h"

#include "tb3/engine/Tb3Engine.h"

#include <cmath>
#include <stdexcept>

namespace tb3::automation {

HostParameterApi::HostParameterApi(engine::Tb3Engine& engine, HostAutomationPolicy policy)
    : engine_(engine), policy_(policy), observedConnectionGeneration_(engine.connectionGeneration()) {
    if (policy_.coalescingWindow.count() < 0)
        throw std::invalid_argument("Host automation coalescing window must not be negative");

    for (const auto& parameter : engine_.registry().all()) {
        if (parameter.protocol != studio::core::ProtocolClass::Official) continue;
        if (!parameter.liveEndpoint && !parameter.storedEndpoint) continue;
        if (!engine_.canUserSet(parameter.id)) continue;

        const int minimum = parameter.liveEndpoint ? parameter.liveEndpoint->minimum : parameter.rawMin;
        const int maximum = parameter.liveEndpoint ? parameter.liveEndpoint->maximum : parameter.rawMax;
        HostParameterInfo info {stableId(parameter.id), parameter.id, parameter.technicalName,
                                minimum, maximum, maximum - minimum + 1};
        const auto index = parameters_.size();
        if (!byId_.emplace(info.id, index).second)
            throw std::logic_error("Duplicate stable host parameter ID: " + info.id);
        parameters_.push_back(std::move(info));
    }
}

const std::vector<HostParameterInfo>& HostParameterApi::parameters() const { return parameters_; }

const HostParameterInfo* HostParameterApi::find(std::string_view id) const {
    const auto it = byId_.find(id);
    return it == byId_.end() ? nullptr : &parameters_[it->second];
}

std::optional<int> HostParameterApi::denormalize(std::string_view id, double normalized) const {
    const auto* parameter = find(id);
    if (!parameter || !std::isfinite(normalized) || normalized < 0.0 || normalized > 1.0)
        return std::nullopt;
    if (parameter->minimum == parameter->maximum) return parameter->minimum;
    const auto span = static_cast<double>(parameter->maximum - parameter->minimum);
    return parameter->minimum + static_cast<int>(std::llround(normalized * span));
}

std::optional<double> HostParameterApi::normalize(std::string_view id, int value) const {
    const auto* parameter = find(id);
    if (!parameter || value < parameter->minimum || value > parameter->maximum)
        return std::nullopt;
    if (parameter->minimum == parameter->maximum) return 0.0;
    return static_cast<double>(value - parameter->minimum)
        / static_cast<double>(parameter->maximum - parameter->minimum);
}

HostParameterResult HostParameterApi::setNormalized(
    std::string_view id, double normalized, std::chrono::steady_clock::time_point now) {
    const auto* parameter = find(id);
    if (!parameter) return HostParameterResult::InvalidId;
    const auto value = denormalize(id, normalized);
    if (!value) return HostParameterResult::InvalidValue;
    return setRaw(id, *value, now);
}

HostParameterResult HostParameterApi::setRaw(
    std::string_view id, int value, std::chrono::steady_clock::time_point now) {
    discardStaleChanges();
    const auto* parameter = find(id);
    if (!parameter) return HostParameterResult::InvalidId;
    if (value < parameter->minimum || value > parameter->maximum)
        return HostParameterResult::InvalidValue;

    if (engine_.connectionState() == studio::core::ConnectionState::Disconnected
        || engine_.connectionState() == studio::core::ConnectionState::Error) {
        pending_.erase(parameter->logicalId);
        try {
            engine_.userSet(parameter->logicalId, value, studio::core::ValueSource::Host);
        } catch (const std::exception&) {
            // R2 F12: e.g. a dynamic EFX slot under an unknown type; nothing stored.
            return HostParameterResult::InvalidValue;
        }
        return HostParameterResult::StoredLocally;
    }

    pending_[parameter->logicalId] = {
        value, now + policy_.coalescingWindow, engine_.connectionGeneration()};
    return HostParameterResult::Queued;
}

std::size_t HostParameterApi::tick(std::chrono::steady_clock::time_point now) {
    discardStaleChanges();
    if (engine_.connectionState() == studio::core::ConnectionState::Disconnected
        || engine_.connectionState() == studio::core::ConnectionState::Error) {
        pending_.clear();
        return 0;
    }

    const auto generation = engine_.connectionGeneration();
    std::size_t applied = 0;
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (it->second.connectionGeneration != generation) {
            it = pending_.erase(it);
            continue;
        }
        if (now < it->second.due) {
            ++it;
            continue;
        }
        const auto id = it->first;
        const auto value = it->second.value;
        it = pending_.erase(it);
        try {
            if (engine_.userSet(id, value, studio::core::ValueSource::Host)) ++applied;
        } catch (const std::exception&) {
            // R2 F12: a rejected host value is dropped; the remaining queue still runs.
        }
        if (engine_.connectionGeneration() != generation) {
            pending_.clear();
            observedConnectionGeneration_ = engine_.connectionGeneration();
            break;
        }
    }
    return applied;
}

bool HostParameterApi::beginAutomation(std::string_view id) {
    const auto* parameter = find(id);
    if (!parameter) return false;
    active_.insert(parameter->logicalId);
    return true;
}

bool HostParameterApi::endAutomation(std::string_view id) {
    const auto* parameter = find(id);
    if (!parameter) return false;
    active_.erase(parameter->logicalId);
    return true;
}

bool HostParameterApi::isAutomationActive(std::string_view id) const {
    const auto* parameter = find(id);
    return parameter && active_.contains(parameter->logicalId);
}

bool HostParameterApi::isLogicalParameterAutomated(const studio::core::ParameterId& logicalId) const {
    return active_.contains(logicalId);
}

std::size_t HostParameterApi::pendingCount() const { return pending_.size(); }
const HostAutomationPolicy& HostParameterApi::policy() const { return policy_; }

std::string HostParameterApi::stableId(const studio::core::ParameterId& logicalId) {
    return "tb3." + logicalId;
}

void HostParameterApi::discardStaleChanges() {
    const auto generation = engine_.connectionGeneration();
    if (generation == observedConnectionGeneration_) return;
    pending_.clear();
    observedConnectionGeneration_ = generation;
}

} // namespace tb3::automation
