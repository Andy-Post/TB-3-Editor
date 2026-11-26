#include "HardwareMidiClock.h"

#include <chrono>
#include <cmath>

namespace tb3::patternlab {

namespace {
using Clock = std::chrono::steady_clock;

Clock::duration clockInterval(double bpm) {
    return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(60.0 / (bpm * 24.0)));
}
}

HardwareMidiClock::~HardwareMidiClock() { stop(); }

bool HardwareMidiClock::start(double bpm) {
    if (!std::isfinite(bpm) || bpm <= 0.0) return false;
    if (running()) {
        setTempo(bpm);
        return true;
    }
    stop();
    if (!transport_.isOpen()) return false;
    bpm_ = bpm;
    running_ = true;
    try {
        worker_ = std::thread([this] { run(); });
    } catch (...) {
        running_ = false;
        return false;
    }
    return true;
}

void HardwareMidiClock::setTempo(double bpm) {
    if (std::isfinite(bpm) && bpm > 0.0) bpm_ = bpm;
}

void HardwareMidiClock::stop() {
    running_ = false;
    wake_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void HardwareMidiClock::run() {
    auto next = Clock::now() + clockInterval(bpm_.load());
    while (running()) {
        std::unique_lock lock(waitMutex_);
        wake_.wait_until(lock, next, [this] { return !running(); });
        if (!running()) break;
        lock.unlock();
        constexpr std::uint8_t clock = 0xf8;
        if (!transport_.send({&clock, 1})) {
            running_ = false;
            break;
        }
        ++clocksSent_;
        next += clockInterval(bpm_.load());
    }
}

} // namespace tb3::patternlab
