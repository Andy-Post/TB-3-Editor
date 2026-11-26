#pragma once

#include "studio/core/StateStore.h"
#include "studio/midi/IMidiTransport.h"
#include "tb3/automation/HostParameterApi.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace tb3::vst3 {

enum class TransportPath {
    None,
    DirectDevice
};

struct AdapterTickResult {
    std::size_t acceptedHostValues {};
    std::size_t rejectedHostValues {};
    std::size_t appliedCoreValues {};
};

class Vst3HostAdapter {
public:
    Vst3HostAdapter(automation::HostParameterApi& hostParameters,
                    studio::core::StateStore& state,
                    studio::midi::IMidiTransport& transport,
                    std::chrono::milliseconds activityWindow = std::chrono::milliseconds(250));
    ~Vst3HostAdapter();

    Vst3HostAdapter(const Vst3HostAdapter&) = delete;
    Vst3HostAdapter& operator=(const Vst3HostAdapter&) = delete;

    [[nodiscard]] const std::vector<automation::HostParameterInfo>& parameters() const;
    [[nodiscard]] bool submitNormalized(std::size_t parameterIndex, double normalized) noexcept;
    [[nodiscard]] AdapterTickResult tick(
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    [[nodiscard]] std::optional<double> currentNormalized(std::size_t parameterIndex) const;
    [[nodiscard]] std::optional<int> denormalize(std::size_t parameterIndex, double normalized) const;
    [[nodiscard]] std::optional<double> normalize(std::size_t parameterIndex, int value) const;
    [[nodiscard]] bool isAutomationActive(std::size_t parameterIndex) const;

    [[nodiscard]] TransportPath transportPath() const;
    [[nodiscard]] static std::string_view transportPathName(TransportPath path);

private:
    struct Slot {
        std::atomic<double> pendingValue {0.0};
        std::atomic<std::uint64_t> publishedSequence {0};
        // Read-only callback mirror, published only from the canonical Core state in tick().
        std::atomic<double> publishedCoreValue {0.0};
        std::atomic<bool> hasPublishedCoreValue {false};
        std::uint64_t consumedSequence {};
        std::optional<std::chrono::steady_clock::time_point> activeUntil;
    };

    automation::HostParameterApi& hostParameters_;
    studio::core::StateStore& state_;
    studio::midi::IMidiTransport& transport_;
    std::chrono::milliseconds activityWindow_;
    std::vector<std::unique_ptr<Slot>> slots_;
};

} // namespace tb3::vst3
