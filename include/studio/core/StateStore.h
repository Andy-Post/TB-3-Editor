#pragma once

#include "studio/core/Types.h"

#include <functional>
#include <map>
#include <mutex>
#include <span>

namespace studio::core {

class StateStore {
public:
    using Observer = std::function<void(const ParameterId&, const ParameterState&)>;

    void registerParameter(const ParameterId& id, ProtocolClass protocol = ProtocolClass::Official);
    [[nodiscard]] bool contains(const ParameterId& id) const;
    [[nodiscard]] ParameterState get(const ParameterId& id) const;
    [[nodiscard]] std::map<ParameterId, ParameterState> snapshot() const;

    void setFromPreset(const ParameterId& id, int value, TimePoint at = Clock::now());
    void setIntended(const ParameterId& id, int value, ValueSource source,
                     bool connected, ValueProvenance provenance = ValueProvenance::Unknown,
                     TimePoint at = Clock::now());
    void markWriteSent(const ParameterId& id, int value, ValueSource source,
                       ValueProvenance provenance, TimePoint at = Clock::now());
    void observe(const ParameterId& id, int value, ValueProvenance provenance,
                 ObservationScope scope, TimePoint at = Clock::now());
    void clearObservation(const ParameterId& id, TimePoint at = Clock::now());
    // R2 F08: reconstructs a value from a recovery file after restart. Never
    // OBSERVED/WRITTEN: the value is ASSUMED (unconfirmed); a recovered intent
    // stays pending; dirty is recomputed against the recovered reference.
    void restoreRecovered(const ParameterId& id, int working, std::optional<int> intended,
                          std::optional<int> reference, bool pending, TimePoint at = Clock::now(),
                          bool outsideReference = false, bool outsideDirty = false);
    // AC5/R08 (decision A): a load rebases every parameter. A parameter the
    // patch does not contain keeps its working value, confidence and intent, but
    // has no reference and is not dirty; a later local edit makes it dirty.
    void markOutsideReference(const ParameterId& id);
    // R2 F09: after a committed save the saved value becomes the comparison basis.
    // Confidence, pending and intent are not touched.
    void adoptReference(const ParameterId& id, int value);
    void markDisconnected(TimePoint at = Clock::now());
    void markReconnectReadStarted(TimePoint at = Clock::now());
    void clearConflict(const ParameterId& id);
    void setObserver(Observer observer);

    [[nodiscard]] std::size_t unknownCount() const;
    [[nodiscard]] std::size_t pendingCount() const;
    [[nodiscard]] bool hasConflict() const;

private:
    ParameterState& require(const ParameterId& id);
    const ParameterState& require(const ParameterId& id) const;
    static void pushHistory(ParameterState& state, HistoryEntry entry);
    void notify(const ParameterId& id, const ParameterState& state) const;

    mutable std::recursive_mutex mutex_;
    std::map<ParameterId, ParameterState> states_;
    Observer observer_;
};

} // namespace studio::core
