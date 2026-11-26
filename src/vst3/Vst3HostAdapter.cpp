#include "tb3/vst3/Vst3HostAdapter.h"

#include <cmath>
#include <stdexcept>

namespace tb3::vst3 {

static_assert(std::atomic<double>::is_always_lock_free);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

Vst3HostAdapter::Vst3HostAdapter(automation::HostParameterApi& hostParameters,
                                 studio::core::StateStore& state,
                                 studio::midi::IMidiTransport& transport,
                                 std::chrono::milliseconds activityWindow)
    : hostParameters_(hostParameters), state_(state), transport_(transport),
      activityWindow_(activityWindow) {
    if (activityWindow_.count() < 0)
        throw std::invalid_argument("VST3 host activity window must not be negative");
    slots_.reserve(hostParameters_.parameters().size());
    for (std::size_t i = 0; i < hostParameters_.parameters().size(); ++i)
        slots_.push_back(std::make_unique<Slot>());
}

Vst3HostAdapter::~Vst3HostAdapter() {
    const auto& exposed = hostParameters_.parameters();
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i]->activeUntil) hostParameters_.endAutomation(exposed[i].id);
    }
}

const std::vector<automation::HostParameterInfo>& Vst3HostAdapter::parameters() const {
    return hostParameters_.parameters();
}

bool Vst3HostAdapter::submitNormalized(std::size_t parameterIndex, double normalized) noexcept {
    if (parameterIndex >= slots_.size() || !std::isfinite(normalized)
        || normalized < 0.0 || normalized > 1.0)
        return false;
    auto& slot = *slots_[parameterIndex];
    slot.pendingValue.store(normalized, std::memory_order_relaxed);
    slot.publishedSequence.fetch_add(1, std::memory_order_release);
    return true;
}

AdapterTickResult Vst3HostAdapter::tick(std::chrono::steady_clock::time_point now) {
    AdapterTickResult result;
    const auto& exposed = hostParameters_.parameters();
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = *slots_[i];
        const auto sequence = slot.publishedSequence.load(std::memory_order_acquire);
        if (sequence != slot.consumedSequence) {
            const auto normalized = slot.pendingValue.load(std::memory_order_relaxed);
            slot.consumedSequence = sequence;
            const auto writeResult = hostParameters_.setNormalized(exposed[i].id, normalized, now);
            if (writeResult == automation::HostParameterResult::InvalidId
                || writeResult == automation::HostParameterResult::InvalidValue) {
                ++result.rejectedHostValues;
            } else {
                ++result.acceptedHostValues;
                hostParameters_.beginAutomation(exposed[i].id);
                slot.activeUntil = now + activityWindow_;
            }
        }
        if (slot.activeUntil && now >= *slot.activeUntil) {
            hostParameters_.endAutomation(exposed[i].id);
            slot.activeUntil.reset();
        }
    }
    result.appliedCoreValues = hostParameters_.tick(now);
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        const auto& parameter = exposed[i];
        const auto current = state_.get(parameter.logicalId);
        const auto normalized = current.workingValue
            ? hostParameters_.normalize(parameter.id, *current.workingValue)
            : std::nullopt;
        if (normalized) {
            slots_[i]->publishedCoreValue.store(*normalized, std::memory_order_relaxed);
            slots_[i]->hasPublishedCoreValue.store(true, std::memory_order_release);
        } else {
            slots_[i]->hasPublishedCoreValue.store(false, std::memory_order_release);
        }
    }
    return result;
}

std::optional<double> Vst3HostAdapter::currentNormalized(std::size_t parameterIndex) const {
    if (parameterIndex >= slots_.size()) return std::nullopt;
    const auto& slot = *slots_[parameterIndex];
    if (!slot.hasPublishedCoreValue.load(std::memory_order_acquire)) return std::nullopt;
    return slot.publishedCoreValue.load(std::memory_order_relaxed);
}

std::optional<int> Vst3HostAdapter::denormalize(std::size_t parameterIndex, double normalized) const {
    if (parameterIndex >= slots_.size()) return std::nullopt;
    return hostParameters_.denormalize(hostParameters_.parameters()[parameterIndex].id, normalized);
}

std::optional<double> Vst3HostAdapter::normalize(std::size_t parameterIndex, int value) const {
    if (parameterIndex >= slots_.size()) return std::nullopt;
    return hostParameters_.normalize(hostParameters_.parameters()[parameterIndex].id, value);
}

bool Vst3HostAdapter::isAutomationActive(std::size_t parameterIndex) const {
    if (parameterIndex >= slots_.size()) return false;
    return hostParameters_.isAutomationActive(hostParameters_.parameters()[parameterIndex].id);
}

TransportPath Vst3HostAdapter::transportPath() const {
    return transport_.isOpen() ? TransportPath::DirectDevice : TransportPath::None;
}

std::string_view Vst3HostAdapter::transportPathName(TransportPath path) {
    switch (path) {
        case TransportPath::None: return "No active transport";
        case TransportPath::DirectDevice: return "Direct Device";
    }
    return "Unknown / not checked";
}

} // namespace tb3::vst3
