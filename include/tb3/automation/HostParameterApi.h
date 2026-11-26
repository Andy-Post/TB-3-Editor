#pragma once

#include "studio/core/Types.h"

#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace tb3::engine { class Tb3Engine; }

namespace tb3::automation {

struct HostParameterInfo {
    std::string id;
    studio::core::ParameterId logicalId;
    std::string name;
    int minimum {};
    int maximum {};
    int stepCount {};
};

struct HostAutomationPolicy {
    std::chrono::milliseconds coalescingWindow { 25 };
};

enum class HostParameterResult {
    Queued,
    StoredLocally,
    InvalidId,
    InvalidValue
};

class HostParameterApi {
public:
    explicit HostParameterApi(engine::Tb3Engine& engine, HostAutomationPolicy policy = {});

    [[nodiscard]] const std::vector<HostParameterInfo>& parameters() const;
    [[nodiscard]] const HostParameterInfo* find(std::string_view id) const;
    [[nodiscard]] std::optional<int> denormalize(std::string_view id, double normalized) const;
    [[nodiscard]] std::optional<double> normalize(std::string_view id, int value) const;

    HostParameterResult setNormalized(
        std::string_view id,
        double normalized,
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    HostParameterResult setRaw(
        std::string_view id,
        int value,
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    std::size_t tick(
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

    bool beginAutomation(std::string_view id);
    bool endAutomation(std::string_view id);
    [[nodiscard]] bool isAutomationActive(std::string_view id) const;
    [[nodiscard]] bool isLogicalParameterAutomated(const studio::core::ParameterId& logicalId) const;
    [[nodiscard]] std::size_t pendingCount() const;
    [[nodiscard]] const HostAutomationPolicy& policy() const;

private:
    struct PendingChange {
        int value {};
        std::chrono::steady_clock::time_point due;
        std::uint64_t connectionGeneration {};
    };

    [[nodiscard]] static std::string stableId(const studio::core::ParameterId& logicalId);
    void discardStaleChanges();

    engine::Tb3Engine& engine_;
    HostAutomationPolicy policy_;
    std::vector<HostParameterInfo> parameters_;
    std::map<std::string, std::size_t, std::less<>> byId_;
    std::map<studio::core::ParameterId, PendingChange> pending_;
    std::set<studio::core::ParameterId> active_;
    std::uint64_t observedConnectionGeneration_ {};
};

} // namespace tb3::automation
