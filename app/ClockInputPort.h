#pragma once

// UX-007: input-only MIDI port for the external clock source. It is independent of the TB-3
// connection (own port choice) and, by construction, never opens an output: it cannot send,
// so it can neither loop a clock back nor add a competing clock. The callback timestamps each
// message on arrival and hands it to the ExternalClock (thread-safe).

#include "tb3/pattern/ExternalClock.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>
#include <mutex>
#include <string>

class ClockInputPort final : private juce::MidiInputCallback {
public:
    explicit ClockInputPort(tb3::pattern::ExternalClock& clock) : clock_(clock) {}
    ~ClockInputPort() override { close(); }

    bool open(const std::string& identifier) {
        close();
        auto device = juce::MidiInput::openDevice(juce::String(identifier), this);
        if (!device) return false;
        device->start();
        std::lock_guard lock(mutex_);
        input_ = std::move(device);
        identifier_ = identifier;
        return true;
    }
    void close() {
        std::unique_ptr<juce::MidiInput> device;
        {
            std::lock_guard lock(mutex_);
            device = std::move(input_);
            identifier_.clear();
        }
        if (device) device->stop();
        device.reset();
        clock_.reset();
    }
    [[nodiscard]] bool isOpen() const {
        std::lock_guard lock(mutex_);
        return input_ != nullptr;
    }
    [[nodiscard]] std::string identifier() const {
        std::lock_guard lock(mutex_);
        return identifier_;
    }

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override {
        clock_.onMessage({message.getRawData(), static_cast<std::size_t>(message.getRawDataSize())},
                         tb3::pattern::ExternalClock::Clock::now());
    }

    tb3::pattern::ExternalClock& clock_;
    mutable std::mutex mutex_;
    std::unique_ptr<juce::MidiInput> input_;
    std::string identifier_;
};
