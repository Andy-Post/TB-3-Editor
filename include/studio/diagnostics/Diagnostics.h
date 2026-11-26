#pragma once

#include "studio/core/Types.h"
#include "studio/midi/IMidiTransport.h"

#include <map>
#include <mutex>
#include <optional>

namespace studio::diagnostics {

enum class Direction { Input, Output, System };

struct MidiEvent {
    core::TimePoint timestamp;
    Direction direction { Direction::System };
    midi::IMidiTransport::Bytes bytes;
    std::string decoded;
    std::optional<std::uint64_t> requestId;
};

// R2 F13: where a capability statement comes from. A historical record is not
// a measurement of the current device/port/build and must never read as one.
enum class EvidenceOrigin { Default, HistoricalRecord, CurrentSession };
[[nodiscard]] std::string toString(EvidenceOrigin origin);

struct MeasurementContext {
    EvidenceOrigin origin { EvidenceOrigin::Default };
    std::string measuredOn; // date as recorded (YYYY-MM-DD); empty = not recorded
    std::string port;       // empty = not recorded
    std::string platform;   // empty = not recorded
    std::string build;      // empty = not recorded
};

struct CapabilityEvidence {
    std::string capability;
    core::CapabilityStatus status { core::CapabilityStatus::Untested };
    std::string testName;
    std::string deviceIdentity;
    std::string firmware;
    core::TimePoint timestamp {};
    std::string evidence;
    MeasurementContext context {};
};

// Context of the running session the report is exported from.
struct SessionContext {
    std::string build;
    std::string platform;
    std::string inputPort;
    std::string outputPort;
    std::string deviceIdentity; // e.g. "confirmed TB-3" / "unconfirmed"
};

// R2 F02 (S2): bounded in memory. Once the capacity is exceeded the oldest
// events are dropped in chunks; the number of dropped events is kept and shown
// in exports, so a long session cannot grow without limit.
class SessionLog {
public:
    static constexpr std::size_t defaultCapacity = 20000;
    explicit SessionLog(std::size_t capacity = defaultCapacity);
    void add(MidiEvent event);
    [[nodiscard]] std::uint64_t droppedCount() const;
    [[nodiscard]] std::size_t capacity() const;
    [[nodiscard]] std::vector<MidiEvent> snapshot() const;
    [[nodiscard]] std::string exportText(bool rawExpertMode) const;
    // Formats only the newest maxEvents entries, so the cost stays bounded while the log grows.
    [[nodiscard]] std::string exportText(bool rawExpertMode, std::size_t maxEvents) const;
    // Changes on every add() and clear(), so viewers can skip re-rendering an unchanged log.
    [[nodiscard]] std::uint64_t revision() const;
    void clear();

private:
    mutable std::mutex mutex_;
    std::size_t capacity_;
    std::vector<MidiEvent> events_;
    std::uint64_t revision_ { 0 };
    std::uint64_t dropped_ { 0 };
};

class CapabilityReport {
public:
    CapabilityReport();
    void record(CapabilityEvidence evidence);
    [[nodiscard]] core::CapabilityStatus status(const std::string& capability) const;
    [[nodiscard]] std::vector<CapabilityEvidence> entries() const;
    [[nodiscard]] std::string exportText() const;
    void setSessionContext(SessionContext context);
    [[nodiscard]] const SessionContext& sessionContext() const;

private:
    std::map<std::string, CapabilityEvidence> evidence_;
    SessionContext session_;
};

[[nodiscard]] std::string formatTimestamp(core::TimePoint point);

// E1b/F13: context of a measurement made right now (hardware harness, live
// session). measuredOn is the local date (YYYY-MM-DD) of `at`.
[[nodiscard]] MeasurementContext currentSessionContext(std::string port, std::string platform, std::string build,
                                                       core::TimePoint at = core::Clock::now());

} // namespace studio::diagnostics
