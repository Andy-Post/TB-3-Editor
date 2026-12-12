#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace studio::core {

using ParameterId = std::string;
using Clock = std::chrono::system_clock;
using TimePoint = Clock::time_point;

enum class ValueSource { Device, Application, Preset, Host };
enum class Confidence { Observed, Written, Assumed, Unknown };
enum class ValueProvenance { Unknown, DeviceCc, DeviceDt1, EditorCc, EditorDt1, Preset, Host };
enum class ObservationScope { None, Live, Stored };
enum class ProtocolClass { Official, ReVerified, ReExperimental };
enum class ConnectionState { Disconnected, Connecting, Connected, Reading, Sending, Error };
enum class CapabilityStatus { Available, Unavailable, Untested, Experimental };
enum class CapabilityPresentation { Hidden, Experimental, Normal };

struct HistoryEntry {
    std::optional<int> value;
    ValueSource source { ValueSource::Application };
    Confidence confidence { Confidence::Unknown };
    TimePoint timestamp {};
    std::string detail;
    ValueProvenance provenance { ValueProvenance::Unknown };
    ObservationScope observationScope { ObservationScope::None };
};

struct ParameterState {
    std::optional<int> workingValue;
    std::optional<int> observedDeviceValue;
    std::optional<int> intendedValue;
    std::optional<int> presetReferenceValue;
    ValueSource source { ValueSource::Application };
    Confidence confidence { Confidence::Unknown };
    ValueProvenance provenance { ValueProvenance::Unknown };
    std::optional<ValueProvenance> observedDeviceProvenance;
    std::optional<ValueProvenance> intendedProvenance;
    ObservationScope observedDeviceScope { ObservationScope::None };
    ProtocolClass protocol { ProtocolClass::Official };
    bool dirty { false };
    bool pending { false };
    bool conflict { false };
    // AC5/R08 (decision A): the value was not part of the last loaded patch. It
    // has no reference and is not dirty until it is changed locally again.
    bool outsideReference { false };
    // UX-001: the value comes only from the recovery file; neither the device nor the editor has
    // confirmed or written it since. Cleared by any preset load, edit, write or device observation.
    bool restoredUnconfirmed { false };
    TimePoint lastChangedAt {};
    std::vector<HistoryEntry> history;
};

std::string toString(ValueSource value);
std::string toString(Confidence value);
std::string toString(ValueProvenance value);
std::string toString(ObservationScope value);
std::string toString(ProtocolClass value);
std::string toString(ConnectionState value);
std::string toString(CapabilityStatus value);
std::string toString(CapabilityPresentation value);
[[nodiscard]] CapabilityPresentation capabilityPresentation(ProtocolClass protocol,
                                                             CapabilityStatus capability,
                                                             bool extendedLayerEnabled);

} // namespace studio::core
