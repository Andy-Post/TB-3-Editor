#pragma once

#include "tb3/diagnostics/CcTestRunner.h"
#include "tb3/diagnostics/HarnessResult.h"
#include "tb3/diagnostics/PortHoldRunner.h"

namespace tb3::diagnostics {

[[nodiscard]] HarnessRunResult makePortHoldHarnessResult(
    const PortHoldConfig& config,
    const PortHoldResult& result,
    studio::core::TimePoint startedAt,
    studio::core::TimePoint finishedAt,
    std::vector<studio::midi::MidiPort> availablePorts = {},
    std::string harnessVersion = {});

[[nodiscard]] HarnessRunResult makeCcTestHarnessResult(
    const CcTestResult& result,
    std::vector<studio::midi::MidiPort> availablePorts = {},
    std::string harnessVersion = {});

} // namespace tb3::diagnostics
