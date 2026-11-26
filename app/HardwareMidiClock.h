#pragma once

#include "studio/midi/IMidiTransport.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace tb3::patternlab {

class HardwareMidiClock {
public:
    explicit HardwareMidiClock(studio::midi::IMidiTransport& transport) : transport_(transport) {}
    ~HardwareMidiClock();

    HardwareMidiClock(const HardwareMidiClock&) = delete;
    HardwareMidiClock& operator=(const HardwareMidiClock&) = delete;

    bool start(double bpm);
    void setTempo(double bpm);
    void stop();
    [[nodiscard]] bool running() const { return running_.load(); }
    [[nodiscard]] std::uint64_t clocksSent() const { return clocksSent_.load(); }

private:
    void run();

    studio::midi::IMidiTransport& transport_;
    std::atomic<bool> running_ {false};
    std::atomic<double> bpm_ {120.0};
    std::atomic<std::uint64_t> clocksSent_ {0};
    std::mutex waitMutex_;
    std::condition_variable wake_;
    std::thread worker_;
};

} // namespace tb3::patternlab
