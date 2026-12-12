#include "studio/core/StateStore.h"

#include <stdexcept>

namespace studio::core {
namespace {
template <typename E> std::string unknownEnum(E) { return "UNKNOWN"; }
}

std::string toString(ValueSource v) {
    switch (v) {
        case ValueSource::Device: return "DEVICE";
        case ValueSource::Application: return "APPLICATION";
        case ValueSource::Preset: return "PRESET";
        case ValueSource::Host: return "HOST";
    }
    return unknownEnum(v);
}
std::string toString(Confidence v) {
    switch (v) {
        case Confidence::Observed: return "OBSERVED";
        case Confidence::Written: return "WRITTEN";
        case Confidence::Assumed: return "ASSUMED";
        case Confidence::Unknown: return "UNKNOWN";
    }
    return unknownEnum(v);
}
std::string toString(ValueProvenance v) {
    switch (v) {
        case ValueProvenance::Unknown: return "UNKNOWN";
        case ValueProvenance::DeviceCc: return "DEVICE_CC";
        case ValueProvenance::DeviceDt1: return "DEVICE_DT1";
        case ValueProvenance::EditorCc: return "EDITOR_CC";
        case ValueProvenance::EditorDt1: return "EDITOR_DT1";
        case ValueProvenance::Preset: return "PRESET";
        case ValueProvenance::Host: return "HOST";
    }
    return unknownEnum(v);
}
std::string toString(ObservationScope v) {
    switch (v) {
        case ObservationScope::None: return "NONE";
        case ObservationScope::Live: return "LIVE";
        case ObservationScope::Stored: return "STORED";
    }
    return unknownEnum(v);
}
std::string toString(ProtocolClass v) {
    switch (v) {
        case ProtocolClass::Official: return "OFFICIAL";
        case ProtocolClass::ReVerified: return "RE_VERIFIED";
        case ProtocolClass::ReExperimental: return "RE_EXPERIMENTAL";
    }
    return unknownEnum(v);
}
std::string toString(ConnectionState v) {
    switch (v) {
        case ConnectionState::Disconnected: return "DISCONNECTED";
        case ConnectionState::Connecting: return "CONNECTING";
        case ConnectionState::Connected: return "CONNECTED";
        case ConnectionState::Reading: return "READING";
        case ConnectionState::Sending: return "SENDING";
        case ConnectionState::Error: return "ERROR";
    }
    return unknownEnum(v);
}
std::string toString(CapabilityStatus v) {
    switch (v) {
        case CapabilityStatus::Available: return "AVAILABLE";
        case CapabilityStatus::Unavailable: return "UNAVAILABLE";
        case CapabilityStatus::Untested: return "UNTESTED";
        case CapabilityStatus::Experimental: return "EXPERIMENTAL";
    }
    return unknownEnum(v);
}
std::string toString(CapabilityPresentation v) {
    switch (v) {
        case CapabilityPresentation::Hidden: return "HIDDEN";
        case CapabilityPresentation::Experimental: return "EXPERIMENTAL";
        case CapabilityPresentation::Normal: return "NORMAL";
    }
    return unknownEnum(v);
}

CapabilityPresentation capabilityPresentation(ProtocolClass protocol,
                                                CapabilityStatus capability,
                                                bool extendedLayerEnabled) {
    if (protocol == ProtocolClass::Official) return CapabilityPresentation::Normal;
    if (!extendedLayerEnabled) return CapabilityPresentation::Hidden;
    if (protocol == ProtocolClass::ReVerified && capability == CapabilityStatus::Available)
        return CapabilityPresentation::Normal;
    if ((protocol == ProtocolClass::ReExperimental || protocol == ProtocolClass::ReVerified)
        && capability == CapabilityStatus::Experimental)
        return CapabilityPresentation::Experimental;
    return CapabilityPresentation::Hidden;
}

void StateStore::registerParameter(const ParameterId& id, ProtocolClass protocol) {
    std::lock_guard lock(mutex_);
    auto [it, inserted] = states_.try_emplace(id);
    if (inserted) it->second.protocol = protocol;
}

bool StateStore::contains(const ParameterId& id) const {
    std::lock_guard lock(mutex_);
    return states_.contains(id);
}

ParameterState StateStore::get(const ParameterId& id) const {
    std::lock_guard lock(mutex_);
    return require(id);
}

std::map<ParameterId, ParameterState> StateStore::snapshot() const {
    std::lock_guard lock(mutex_);
    return states_;
}

void StateStore::setFromPreset(const ParameterId& id, int value, TimePoint at) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.restoredUnconfirmed = false;
    state.workingValue = value;
    state.presetReferenceValue = value;
    state.intendedValue = value;
    state.source = ValueSource::Preset;
    state.confidence = Confidence::Assumed;
    state.provenance = ValueProvenance::Preset;
    state.intendedProvenance = ValueProvenance::Preset;
    state.dirty = false;
    state.pending = false;
    state.conflict = false;
    state.outsideReference = false;
    state.lastChangedAt = at;
    pushHistory(state, { value, ValueSource::Preset, Confidence::Assumed, at,
                         "Preset loaded locally; no MIDI sent", ValueProvenance::Preset, ObservationScope::None });
    notify(id, state);
}

void StateStore::setIntended(const ParameterId& id, int value, ValueSource source, bool connected,
                             ValueProvenance provenance, TimePoint at) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.restoredUnconfirmed = false;
    state.workingValue = value;
    state.intendedValue = value;
    state.source = source;
    state.confidence = connected ? Confidence::Written : Confidence::Assumed;
    state.provenance = provenance;
    state.intendedProvenance = provenance;
    state.pending = !connected;
    state.conflict = false;
    state.dirty = !state.presetReferenceValue || *state.presetReferenceValue != value;
    state.lastChangedAt = at;
    pushHistory(state, { value, source, state.confidence, at,
                         connected ? "Intended value awaiting device verification" : "Local edit pending while disconnected",
                         provenance, ObservationScope::None });
    notify(id, state);
}

void StateStore::markWriteSent(const ParameterId& id, int value, ValueSource source,
                               ValueProvenance provenance, TimePoint at) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.restoredUnconfirmed = false;
    state.workingValue = value;
    state.intendedValue = value;
    state.source = source;
    state.confidence = Confidence::Written;
    state.provenance = provenance;
    state.intendedProvenance = provenance;
    state.pending = false;
    state.conflict = false;
    state.dirty = !state.presetReferenceValue || *state.presetReferenceValue != value;
    state.lastChangedAt = at;
    pushHistory(state, { value, source, Confidence::Written, at, "MIDI write sent",
                         provenance, ObservationScope::None });
    notify(id, state);
}

void StateStore::observe(const ParameterId& id, int value, ValueProvenance provenance,
                         ObservationScope scope, TimePoint at) {
    if (provenance != ValueProvenance::DeviceCc && provenance != ValueProvenance::DeviceDt1)
        throw std::invalid_argument("OBSERVED requires device provenance");
    if (scope == ObservationScope::None)
        throw std::invalid_argument("OBSERVED requires LIVE or STORED scope");
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    if (state.observedDeviceValue == std::optional<int>(value)
        && state.confidence == Confidence::Observed && state.provenance == provenance
        && state.observedDeviceScope == scope && !state.intendedValue) {
        return;
    }
    state.restoredUnconfirmed = false;
    const auto oldIntended = state.intendedValue;
    state.observedDeviceValue = value;
    state.workingValue = value;
    state.source = ValueSource::Device;
    state.confidence = Confidence::Observed;
    state.provenance = provenance;
    state.observedDeviceProvenance = provenance;
    state.observedDeviceScope = scope;
    state.pending = false;
    state.conflict = oldIntended.has_value() && *oldIntended != value;
    if (!state.conflict) {
        state.intendedValue.reset();
        state.intendedProvenance.reset();
    }
    // AC5/R08: a device observation is no local change; outside the loaded patch
    // it leaves dirty as it was (only a local edit makes such a value dirty).
    if (!state.outsideReference) state.dirty = !state.presetReferenceValue || *state.presetReferenceValue != value;
    state.lastChangedAt = at;
    // AC04: the replacement is named with both values.
    const auto detail = state.conflict
        ? "Ger\xC3\xA4t hat " + std::to_string(*oldIntended) + " durch " + std::to_string(value)
              + " ersetzt; beide Werte bleiben erhalten"
        : std::string("Device value observed");
    pushHistory(state, { value, ValueSource::Device, Confidence::Observed, at, detail,
                         provenance, scope });
    notify(id, state);
}

void StateStore::clearObservation(const ParameterId& id, TimePoint at) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    if (state.confidence != Confidence::Observed) return;
    state.workingValue = state.intendedValue;
    state.observedDeviceValue.reset();
    state.observedDeviceProvenance.reset();
    state.observedDeviceScope = ObservationScope::None;
    state.confidence = state.workingValue ? Confidence::Assumed : Confidence::Unknown;
    state.provenance = state.intendedProvenance.value_or(ValueProvenance::Unknown);
    state.pending = state.intendedValue.has_value();
    state.conflict = false;
    state.lastChangedAt = at;
    notify(id, state);
}

void StateStore::restoreRecovered(const ParameterId& id, int working, std::optional<int> intended,
                                  std::optional<int> reference, bool pending, TimePoint at,
                                  bool outsideReference, bool outsideDirty) {
    if (pending && !intended) throw std::invalid_argument("Recovered pending value needs an intended value");
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.restoredUnconfirmed = true;
    state.workingValue = working;
    state.observedDeviceValue.reset();
    state.observedDeviceProvenance.reset();
    state.observedDeviceScope = ObservationScope::None;
    state.presetReferenceValue = reference;
    state.intendedValue = pending ? intended : std::nullopt;
    state.intendedProvenance = pending ? std::optional(ValueProvenance::Unknown) : std::nullopt;
    state.source = ValueSource::Application;
    state.confidence = Confidence::Assumed;
    state.provenance = ValueProvenance::Unknown;
    state.pending = pending;
    state.conflict = false;
    state.outsideReference = outsideReference && !reference;
    // Outside the loaded patch there is no reference to compare with: the stored flag counts.
    state.dirty = state.outsideReference ? outsideDirty : (!reference || *reference != working);
    state.lastChangedAt = at;
    pushHistory(state, { working, ValueSource::Application, Confidence::Assumed, at,
                         pending ? "Restored after restart; local change still pending, no MIDI sent"
                                 : "Restored after restart; unconfirmed, no MIDI sent",
                         ValueProvenance::Unknown, ObservationScope::None });
    notify(id, state);
}

void StateStore::adoptReference(const ParameterId& id, int value) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.presetReferenceValue = value;
    state.outsideReference = false;
    state.dirty = !state.workingValue || *state.workingValue != value;
    notify(id, state);
}

void StateStore::markOutsideReference(const ParameterId& id) {
    std::lock_guard lock(mutex_);
    auto& state = require(id);
    state.presetReferenceValue.reset();
    state.outsideReference = true;
    state.dirty = false;
    notify(id, state);
}

void StateStore::markDisconnected(TimePoint at) {
    std::lock_guard lock(mutex_);
    for (auto& [id, state] : states_) {
        if (state.intendedValue || state.confidence == Confidence::Written) {
            state.pending = true;
            if (state.workingValue) state.intendedValue = state.workingValue;
        }
        if (state.workingValue && state.confidence != Confidence::Unknown) {
            state.confidence = Confidence::Assumed;
            state.lastChangedAt = at;
            pushHistory(state, { state.workingValue, state.source, Confidence::Assumed, at,
                                 "Connection lost; last value retained locally", state.provenance,
                                 ObservationScope::None });
            notify(id, state);
        }
    }
}

void StateStore::markReconnectReadStarted(TimePoint at) {
    std::lock_guard lock(mutex_);
    for (auto& [id, state] : states_) {
        if (state.workingValue && state.confidence != Confidence::Unknown) {
            state.confidence = Confidence::Assumed;
            state.lastChangedAt = at;
            pushHistory(state, { state.workingValue, state.source, Confidence::Assumed, at,
                                 "Reconnect: value retained until device read", state.provenance,
                                 ObservationScope::None });
            notify(id, state);
        }
    }
}

void StateStore::clearConflict(const ParameterId& id) {
    std::lock_guard lock(mutex_);
    require(id).conflict = false;
}

void StateStore::setObserver(Observer observer) {
    std::lock_guard lock(mutex_);
    observer_ = std::move(observer);
}

std::size_t StateStore::unknownCount() const {
    std::lock_guard lock(mutex_);
    std::size_t count = 0;
    for (const auto& [_, state] : states_) if (state.confidence == Confidence::Unknown) ++count;
    return count;
}

std::size_t StateStore::pendingCount() const {
    std::lock_guard lock(mutex_);
    std::size_t count = 0;
    for (const auto& [_, state] : states_) if (state.pending) ++count;
    return count;
}

bool StateStore::hasConflict() const {
    std::lock_guard lock(mutex_);
    for (const auto& [_, state] : states_) if (state.conflict) return true;
    return false;
}

ParameterState& StateStore::require(const ParameterId& id) {
    const auto it = states_.find(id);
    if (it == states_.end()) throw std::out_of_range("Unknown parameter: " + id);
    return it->second;
}

const ParameterState& StateStore::require(const ParameterId& id) const {
    const auto it = states_.find(id);
    if (it == states_.end()) throw std::out_of_range("Unknown parameter: " + id);
    return it->second;
}

void StateStore::pushHistory(ParameterState& state, HistoryEntry entry) {
    state.history.push_back(std::move(entry));
    if (state.history.size() > 5) state.history.erase(state.history.begin());
}

void StateStore::notify(const ParameterId& id, const ParameterState& state) const {
    if (observer_) observer_(id, state);
}

} // namespace studio::core
