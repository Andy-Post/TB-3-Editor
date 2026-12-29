#pragma once

// UX-007: input-only MIDI port for the external clock source. It is independent of the TB-3
// connection (own port choice) and, by construction, never opens an output: it cannot send,
// so it can neither loop a clock back nor add a competing clock. The callback timestamps each
// message on arrival and hands it to the ExternalClock (thread-safe).

#include "tb3/pattern/ExternalClock.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <functional>
#include <memory>
#include <mutex>
#include <string>

class ClockInputPort final : private juce::MidiInputCallback {
public:
    // onMessage runs on the MIDI input thread; onClose forgets stale transport state.
    using Handler = std::function<void(std::span<const std::uint8_t>, tb3::pattern::ExternalClock::Clock::time_point)>;
    ClockInputPort(Handler onMessage, std::function<void()> onClose)
        : onMessage_(std::move(onMessage)), onClose_(std::move(onClose)) {}
    ~ClockInputPort() override { close(); }

    bool open(const std::string& identifier) {
        close();
        std::unique_ptr<juce::MidiInput> device;
        if (openForTesting_) {
            if (!openForTesting_(identifier)) return false;
        } else {
            device = juce::MidiInput::openDevice(juce::String(identifier), this);
            if (!device) return false;
            device->start();
        }
        std::lock_guard lock(mutex_);
        input_ = std::move(device);
        open_ = true;
        identifier_ = identifier;
        return true;
    }
    void close() {
        std::unique_ptr<juce::MidiInput> device;
        {
            std::lock_guard lock(mutex_);
            device = std::move(input_);
            open_ = false;
            identifier_.clear();
        }
        if (device) device->stop();
        device.reset();
        onClose_();
    }
    [[nodiscard]] bool isOpen() const {
        std::lock_guard lock(mutex_);
        return open_;
    }
    [[nodiscard]] std::string identifier() const {
        std::lock_guard lock(mutex_);
        return identifier_;
    }
    // Test seams: no MIDI device is opened; bytes are delivered as if the input received them.
    void setOpenForTesting(std::function<bool(const std::string&)> open) { openForTesting_ = std::move(open); }
    void injectForTesting(std::span<const std::uint8_t> message, tb3::pattern::ExternalClock::Clock::time_point at) {
        if (isOpen()) onMessage_(message, at);
    }

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override {
        onMessage_({message.getRawData(), static_cast<std::size_t>(message.getRawDataSize())},
                   tb3::pattern::ExternalClock::Clock::now());
    }

    Handler onMessage_;
    std::function<void()> onClose_;
    mutable std::mutex mutex_;
    std::function<bool(const std::string&)> openForTesting_;
    std::unique_ptr<juce::MidiInput> input_;
    bool open_ { false };
    std::string identifier_;
};
