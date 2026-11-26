#include "studio/core/StateStore.h"
#include "studio/diagnostics/Diagnostics.h"
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/automation/HostParameterApi.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/vst3/Vst3HostAdapter.h"

#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Test = std::pair<const char*, std::function<void()>>;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const char* message) {
    if (!(actual == expected)) throw std::runtime_error(message);
}

// Universal Identity Reply of a real TB-3 (family 7B 02, member 00 00).
std::vector<std::uint8_t> tb3IdentityReply() {
    return {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
}

struct Rig {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    tb3::automation::HostParameterApi hostParameters {engine};
    tb3::vst3::Vst3HostAdapter adapter {hostParameters, state, transport};

    std::size_t indexOf(const std::string& id) const {
        const auto& parameters = adapter.parameters();
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            if (parameters[i].id == id) return i;
        }
        throw std::runtime_error("missing adapter parameter: " + id);
    }
};

std::vector<Test> tests() {
    using namespace std::chrono_literals;
    using studio::core::Confidence;
    using studio::core::ValueSource;
    using tb3::vst3::TransportPath;
    return {
        {"VST3 adapter exposes the canonical deterministic host parameter sequence", [] {
            Rig first;
            Rig second;
            const auto& a = first.adapter.parameters();
            const auto& b = second.adapter.parameters();
            require(&a == &first.hostParameters.parameters(), "adapter copied the host parameter database");
            checkEqual(a.size(), b.size(), "adapter parameter count is not deterministic");
            std::set<std::string> ids;
            for (std::size_t i = 0; i < a.size(); ++i) {
                checkEqual(a[i].id, b[i].id, "adapter changed enumeration order");
                checkEqual(a[i].id, std::string("tb3.") + a[i].logicalId, "canonical stable ID changed");
                checkEqual(a[i].name, first.engine.registry().byId(a[i].logicalId).technicalName,
                           "adapter name did not come from the registry");
                require(ids.insert(a[i].id).second, "adapter exposed duplicate IDs");
            }
            require(!ids.contains("tb3.modulation") && !ids.contains("tb3.expression"),
                    "adapter exposed an unapproved parameter");
        }},
        {"VST3 set delegates to the Slice-10 host API and canonical state", [] {
            Rig rig;
            const auto cutoff = rig.indexOf("tb3.cutoff");
            require(rig.adapter.submitNormalized(cutoff, 0.75), "valid VST3 value was rejected");
            const auto result = rig.adapter.tick(std::chrono::steady_clock::time_point {});
            checkEqual(result.acceptedHostValues, std::size_t(1), "VST3 value was not delegated");
            const auto state = rig.state.get("cutoff");
            checkEqual(state.workingValue, std::optional(95), "VST3 normalization did not use the host API");
            checkEqual(state.source, ValueSource::Host, "VST3 source was not HOST");
            checkEqual(state.confidence, Confidence::Assumed, "offline VST3 value did not remain ASSUMED");
            require(state.pending, "offline VST3 value did not remain pending");
        }},
        {"VST3 reads reflect Core state instead of an adapter-owned value", [] {
            Rig rig;
            const auto cutoff = rig.indexOf("tb3.cutoff");
            rig.engine.userSet("cutoff", 33, ValueSource::Application);
            (void) rig.adapter.tick(std::chrono::steady_clock::time_point {});
            const auto expected = rig.hostParameters.normalize("tb3.cutoff", 33);
            checkEqual(rig.adapter.currentNormalized(cutoff), expected,
                       "adapter did not read the canonical Core state");
        }},
        {"VST3 callback mailbox retains the final burst value and Core coalescing remains active", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "fake connect failed");
            rig.transport.inject(tb3IdentityReply()); // C1/F11: writes need a confirmed TB-3
            rig.transport.clearSent();
            const auto cutoff = rig.indexOf("tb3.cutoff");
            for (int value = 0; value <= 100; ++value) {
                const auto normalized = rig.adapter.normalize(cutoff, value);
                require(normalized && rig.adapter.submitNormalized(cutoff, *normalized),
                        "burst value was rejected");
            }
            const auto start = std::chrono::steady_clock::time_point {};
            checkEqual(rig.adapter.tick(start).acceptedHostValues, std::size_t(1),
                       "mailbox did not collapse the callback burst");
            checkEqual(rig.adapter.tick(start + 24ms).appliedCoreValues, std::size_t(0),
                       "Slice-10 coalescing was bypassed");
            checkEqual(rig.adapter.tick(start + 25ms).appliedCoreValues, std::size_t(1),
                       "final callback value did not reach the Core");
            checkEqual(rig.state.get("cutoff").workingValue, std::optional(100),
                       "final callback value was lost");
            checkEqual(rig.transport.writeCount(), std::size_t(1), "burst emitted more than one device write");
        }},
        {"VST3 parameters remain independently coalesced", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "fake connect failed");
            rig.transport.inject(tb3IdentityReply()); // C1/F11: writes need a confirmed TB-3
            rig.transport.clearSent();
            const auto cutoff = rig.indexOf("tb3.cutoff");
            const auto resonance = rig.indexOf("tb3.resonance");
            require(rig.adapter.submitNormalized(cutoff, 1.0), "cutoff submission failed");
            require(rig.adapter.submitNormalized(resonance, 0.5), "resonance submission failed");
            const auto start = std::chrono::steady_clock::time_point {};
            checkEqual(rig.adapter.tick(start).acceptedHostValues, std::size_t(2),
                       "independent parameters were collapsed together");
            checkEqual(rig.adapter.tick(start + 25ms).appliedCoreValues, std::size_t(2),
                       "independent parameters were not applied");
            checkEqual(rig.state.get("cutoff").workingValue, std::optional(127), "cutoff value is wrong");
            checkEqual(rig.state.get("resonance").workingValue, std::optional(64), "resonance value is wrong");
        }},
        {"VST3 queued values do not cross a connection generation", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "fake connect failed");
            rig.transport.inject(tb3IdentityReply()); // C1/F11: writes need a confirmed TB-3
            const auto cutoff = rig.indexOf("tb3.cutoff");
            require(rig.adapter.submitNormalized(cutoff, 0.5), "submission failed");
            const auto start = std::chrono::steady_clock::time_point {};
            (void) rig.adapter.tick(start);
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "fake reconnect failed");
            rig.transport.clearSent();
            checkEqual(rig.adapter.tick(start + 1s).appliedCoreValues, std::size_t(0),
                       "stale VST3 value crossed a connection generation");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "stale VST3 value replayed to transport");
        }},
        {"automation marker follows adapter activity and expires", [] {
            Rig rig;
            const auto cutoff = rig.indexOf("tb3.cutoff");
            const auto start = std::chrono::steady_clock::time_point {};
            require(rig.adapter.submitNormalized(cutoff, 0.5), "submission failed");
            (void) rig.adapter.tick(start);
            require(rig.adapter.isAutomationActive(cutoff), "adapter did not activate Core marker");
            (void) rig.adapter.tick(start + 249ms);
            require(rig.adapter.isAutomationActive(cutoff), "marker expired too early");
            (void) rig.adapter.tick(start + 250ms);
            require(!rig.adapter.isAutomationActive(cutoff), "marker did not expire");
        }},
        {"transport display reports only the actual adapter state", [] {
            Rig rig;
            checkEqual(rig.adapter.transportPath(), TransportPath::None,
                       "closed transport was reported as active");
            checkEqual(tb3::vst3::Vst3HostAdapter::transportPathName(rig.adapter.transportPath()),
                       std::string_view("No active transport"), "closed transport label is wrong");
            require(rig.transport.open("fake-in", "fake-out"), "fake transport did not open");
            checkEqual(rig.adapter.transportPath(), TransportPath::DirectDevice,
                       "open direct transport was not reported");
            checkEqual(tb3::vst3::Vst3HostAdapter::transportPathName(rig.adapter.transportPath()),
                       std::string_view("Direct Device"), "direct transport label is wrong");
        }},
        {"callback boundary rejects invalid indices and normalized values", [] {
            Rig rig;
            require(!rig.adapter.submitNormalized(rig.adapter.parameters().size(), 0.5),
                    "invalid parameter index was accepted");
            require(!rig.adapter.submitNormalized(0, -0.01), "negative normalized value was accepted");
            require(!rig.adapter.submitNormalized(0, 1.01), "normalized value above one was accepted");
            require(!rig.adapter.submitNormalized(0, std::numeric_limits<double>::quiet_NaN()),
                    "NaN normalized value was accepted");
        }}
    };
}

} // namespace

int main() {
    int failed = 0;
    for (const auto& [name, test] : tests()) {
        try {
            test();
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception& error) {
            ++failed;
            std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        }
    }
    return failed == 0 ? 0 : 1;
}
