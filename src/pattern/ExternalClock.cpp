#include "tb3/pattern/ExternalClock.h"

#include <cmath>

namespace tb3::pattern {

void ExternalClock::onMessage(std::span<const std::uint8_t> message, Clock::time_point now) {
    std::lock_guard lock(mutex_);
    if (message.size() == 3 && message[0] == 0xf2) {
        // Song Position Pointer (16th notes = 6 clocks): only honoured while stopped, so a
        // running position never jumps; the next F8 lands exactly on that position.
        if (!running_) position_ = ((static_cast<std::int64_t>(message[2] & 0x7f) << 7) | (message[1] & 0x7f)) * 6 - 1;
        return;
    }
    if (message.size() != 1) return;
    switch (message[0]) {
        case 0xf8: {
            if (haveClock_ && now - lastClock_ > signalTimeout) {
                stampCount_ = 0;
                stampHead_ = 0;
                bpm_ = 0.0;
            }
            lastClock_ = now;
            haveClock_ = true;
            ++clocks_;
            stamps_[stampHead_] = now;
            stampHead_ = (stampHead_ + 1) % (window + 1);
            if (stampCount_ < window + 1) ++stampCount_;
            if (stampCount_ == window + 1) {
                const auto oldest = stamps_[stampHead_]; // next slot to overwrite = oldest stamp
                const double seconds = std::chrono::duration<double>(now - oldest).count();
                if (seconds > 0.0) bpm_ = 60.0 / seconds;
            }
            if (running_) ++position_;
            break;
        }
        case 0xfa:
            running_ = true;
            position_ = -1;
            ++starts_;
            break;
        case 0xfb:
            running_ = true;
            ++continues_;
            break;
        case 0xfc:
            running_ = false;
            ++stops_;
            break;
        default: break;
    }
}

ExternalClock::Snapshot ExternalClock::snapshot(Clock::time_point now) const {
    std::lock_guard lock(mutex_);
    Snapshot s;
    s.signal = haveClock_ && now - lastClock_ <= signalTimeout;
    s.running = running_;
    s.bpm = s.signal ? bpm_ : 0.0;
    s.position = position_;
    s.clocks = clocks_;
    s.startCount = starts_;
    s.continueCount = continues_;
    s.stopCount = stops_;
    return s;
}

void ExternalClock::reset() {
    std::lock_guard lock(mutex_);
    stampCount_ = 0;
    stampHead_ = 0;
    haveClock_ = false;
    running_ = false;
    position_ = -1;
    bpm_ = 0.0;
    // The edge counters keep counting so an owner comparing counters never sees them go back.
    ++stops_;
}

void ExternalClock::holdTransport() {
    std::lock_guard lock(mutex_);
    running_ = false;
}

} // namespace tb3::pattern
