#pragma once

// UX-007: receiver state for an external MIDI Clock (F8) with Start (FA), Continue (FB) and
// Stop (FC). Pure logic: no port, no thread, no timer. The owner feeds it the bytes the MIDI
// input callback delivers (any thread) and reads snapshots on the owner thread.
// Rules:
//  - F8 counts as position only while the transport runs; while stopped it only keeps the
//    signal/tempo estimate alive (many sources keep clocking after Stop);
//  - the first F8 after FA is position 0 (the step-1 downbeat), FB continues the position;
//  - tempo is the mean over the last beat (24 intervals), so a tempo change is followed
//    within one beat and a single late F8 does not jump the display;
//  - the signal is "present" while an F8 arrived within signalTimeout.

#include <chrono>
#include <cstdint>
#include <mutex>
#include <span>

namespace tb3::pattern {

class ExternalClock {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::milliseconds signalTimeout {500};

    struct Snapshot {
        bool signal { false };
        bool running { false };
        double bpm { 0.0 };                // 0 until one beat of clock was seen
        std::int64_t position { -1 };      // clock ticks since Start; -1 before the first F8 after FA/FB
        std::uint64_t clocks { 0 };        // all F8 received
        std::uint64_t startCount { 0 };    // FA received (edge counter)
        std::uint64_t continueCount { 0 }; // FB received
        std::uint64_t stopCount { 0 };     // FC received
    };

    // Any thread. Handles one realtime byte; other messages are ignored.
    void onMessage(std::span<const std::uint8_t> message, Clock::time_point now);
    [[nodiscard]] Snapshot snapshot(Clock::time_point now) const;
    // Forgets everything (port change): no stale transport state survives.
    void reset();
    // The owner holds the transport after a signal loss until a new FA/FB arrives.
    void holdTransport();

private:
    static constexpr int window = 24;
    mutable std::mutex mutex_;
    Clock::time_point stamps_[window + 1] {};
    int stampCount_ { 0 };
    int stampHead_ { 0 };
    Clock::time_point lastClock_ {};
    bool haveClock_ { false };
    bool running_ { false };
    std::int64_t position_ { -1 };
    std::uint64_t clocks_ { 0 }, starts_ { 0 }, continues_ { 0 }, stops_ { 0 };
    double bpm_ { 0.0 };
};

} // namespace tb3::pattern
