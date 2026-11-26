#include "studio/diagnostics/Diagnostics.h"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>

namespace studio::diagnostics {
namespace {
std::string rawHex(std::span<const std::uint8_t> bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i) out << ' ';
        out << std::setw(2) << static_cast<int>(bytes[i]);
    }
    return out.str();
}
}

std::string formatTimestamp(core::TimePoint point) {
    if (point == core::TimePoint{}) return "-";
    const auto value = core::Clock::to_time_t(point);
    std::tm tm {};
#ifdef _WIN32
    localtime_s(&tm, &value);
#else
    localtime_r(&value, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S");
    return out.str();
}

SessionLog::SessionLog(std::size_t capacity) : capacity_(std::max<std::size_t>(capacity, 4)) {}

void SessionLog::add(MidiEvent event) {
    std::lock_guard lock(mutex_);
    events_.push_back(std::move(event));
    if (events_.size() > capacity_) {
        // Drop a quarter at once so trimming stays amortized O(1) per event.
        const auto drop = events_.size() - capacity_ + capacity_ / 4;
        events_.erase(events_.begin(), events_.begin() + static_cast<std::ptrdiff_t>(drop));
        dropped_ += drop;
    }
    ++revision_;
}

std::uint64_t SessionLog::droppedCount() const {
    std::lock_guard lock(mutex_);
    return dropped_;
}

std::size_t SessionLog::capacity() const { return capacity_; }

std::vector<MidiEvent> SessionLog::snapshot() const {
    std::lock_guard lock(mutex_);
    return events_;
}

std::string SessionLog::exportText(bool rawExpertMode) const {
    return exportText(rawExpertMode, std::numeric_limits<std::size_t>::max());
}

std::string SessionLog::exportText(bool rawExpertMode, std::size_t maxEvents) const {
    std::lock_guard lock(mutex_);
    std::ostringstream out;
    if (dropped_ > 0 && maxEvents >= events_.size())
        out << "SYS " << dropped_ << " older event(s) discarded (session log limit " << capacity_ << ")\n";
    const auto first = events_.size() > maxEvents ? events_.size() - maxEvents : 0;
    for (auto index = first; index < events_.size(); ++index) {
        const auto& event = events_[index];
        out << formatTimestamp(event.timestamp) << ' ';
        switch (event.direction) {
            case Direction::Input: out << "IN "; break;
            case Direction::Output: out << "OUT "; break;
            case Direction::System: out << "SYS "; break;
        }
        if (event.requestId) out << "request=" << *event.requestId << ' ';
        out << event.decoded;
        if (rawExpertMode && !event.bytes.empty()) out << " raw=[" << rawHex(event.bytes) << ']';
        out << '\n';
    }
    return out.str();
}

std::uint64_t SessionLog::revision() const {
    std::lock_guard lock(mutex_);
    return revision_;
}

void SessionLog::clear() {
    std::lock_guard lock(mutex_);
    events_.clear();
    dropped_ = 0;
    ++revision_;
}

CapabilityReport::CapabilityReport() = default;

void CapabilityReport::record(CapabilityEvidence evidence) {
    evidence_[evidence.capability] = std::move(evidence);
}

core::CapabilityStatus CapabilityReport::status(const std::string& capability) const {
    const auto it = evidence_.find(capability);
    return it == evidence_.end() ? core::CapabilityStatus::Untested : it->second.status;
}

std::vector<CapabilityEvidence> CapabilityReport::entries() const {
    std::vector<CapabilityEvidence> result;
    for (const auto& [_, item] : evidence_) result.push_back(item);
    return result;
}

std::string toString(EvidenceOrigin origin) {
    switch (origin) {
        case EvidenceOrigin::Default: return "DEFAULT";
        case EvidenceOrigin::HistoricalRecord: return "HISTORICAL_RECORD";
        case EvidenceOrigin::CurrentSession: return "CURRENT_SESSION";
    }
    return "UNKNOWN";
}

void CapabilityReport::setSessionContext(SessionContext context) { session_ = std::move(context); }
const SessionContext& CapabilityReport::sessionContext() const { return session_; }

MeasurementContext currentSessionContext(std::string port, std::string platform, std::string build,
                                         core::TimePoint at) {
    MeasurementContext context;
    context.origin = EvidenceOrigin::CurrentSession;
    // formatTimestamp starts with the local date (YYYY-MM-DD).
    context.measuredOn = formatTimestamp(at).substr(0, 10);
    context.port = std::move(port);
    context.platform = std::move(platform);
    context.build = std::move(build);
    return context;
}

std::string CapabilityReport::exportText() const {
    const auto orNotRecorded = [](const std::string& value) { return value.empty() ? std::string("not recorded") : value; };
    std::size_t historicalPositive = 0;
    std::size_t sessionMeasured = 0;
    for (const auto& [_, item] : evidence_) {
        if (item.context.origin == EvidenceOrigin::HistoricalRecord && item.status == core::CapabilityStatus::Available)
            ++historicalPositive;
        if (item.context.origin == EvidenceOrigin::CurrentSession) ++sessionMeasured;
    }
    std::ostringstream out;
    out << "Device Capability Report\n";
    out << "Hardware evidence only; fake transport results are excluded.\n";
    // R2 F13: the export carries its own context instead of assuming the environment.
    out << "Exported from: build " << orNotRecorded(session_.build) << "; platform " << orNotRecorded(session_.platform)
        << "; ports " << orNotRecorded(session_.inputPort) << " / " << orNotRecorded(session_.outputPort)
        << "; device " << orNotRecorded(session_.deviceIdentity) << '\n';
    out << "Measured in this session: " << sessionMeasured << " entr" << (sessionMeasured == 1 ? "y" : "ies")
        << ". AVAILABLE from historical records: " << historicalPositive
        << " (not re-measured with this device, port or build).\n\n";
    for (const auto& [_, item] : evidence_) {
        out << item.capability << " = " << core::toString(item.status) << '\n'
            << "  test: " << item.testName << '\n'
            << "  device: " << (item.deviceIdentity.empty() ? "-" : item.deviceIdentity) << '\n'
            << "  firmware: " << (item.firmware.empty() ? "-" : item.firmware) << '\n'
            << "  time: " << formatTimestamp(item.timestamp) << '\n'
            << "  origin: " << toString(item.context.origin);
        if (item.context.origin == EvidenceOrigin::HistoricalRecord)
            out << " (measured " << orNotRecorded(item.context.measuredOn) << "; not re-measured in this session)";
        if (item.context.origin == EvidenceOrigin::CurrentSession)
            out << " (measured " << orNotRecorded(item.context.measuredOn) << " in this session)";
        out << '\n';
        if (item.context.origin != EvidenceOrigin::Default)
            out << "  context: port " << orNotRecorded(item.context.port) << "; platform "
                << orNotRecorded(item.context.platform) << "; build " << orNotRecorded(item.context.build) << '\n';
        out << "  evidence: " << item.evidence << "\n\n";
    }
    return out.str();
}

} // namespace studio::diagnostics
