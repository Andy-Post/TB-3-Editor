#pragma once

#include "AsyncMidiSender.h"
#include "studio/midi/IMidiTransport.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include <mutex>

class JuceMidiTransport final : public studio::midi::IMidiTransport,
                                private juce::MidiInputCallback,
                                private juce::Timer {
public:
    struct OpenAttempt {
        bool inputOpened { false };
        bool outputOpened { false };
    };

    JuceMidiTransport();
    ~JuceMidiTransport() override;

    [[nodiscard]] std::vector<studio::midi::MidiPort> enumeratePorts() const override;
    bool open(const std::string& inputId, const std::string& outputId) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override;
    bool send(std::span<const std::uint8_t> message) override;
    void setMessageHandler(MessageHandler handler) override;
    void setDisconnectHandler(DisconnectHandler handler) override;
    [[nodiscard]] std::size_t discardedOnLastClose() const override;
    [[nodiscard]] OpenAttempt lastOpenAttempt() const;
    // Blocks until every write accepted so far was handed to the MIDI output.
    [[nodiscard]] bool flush();
    // Test seams: no MIDI devices are opened.
    bool openWithSendFunctionForTesting(AsyncMidiSender::SendFunction send);
    void injectForTesting(std::span<const std::uint8_t> message);

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override;
    void timerCallback() override;
    // drain=true only for the regular shutdown in the destructor.
    void closeImpl(bool drain);
    std::shared_ptr<AsyncMidiSender> makeSender(AsyncMidiSender::SendFunction send);
    void reportWriteFailure();

    mutable std::mutex mutex_;
    std::unique_ptr<juce::MidiInput> input_;
    std::shared_ptr<juce::MidiOutput> output_;
    std::shared_ptr<AsyncMidiSender> sender_;
    std::string inputId_;
    std::string outputId_;
    OpenAttempt lastOpenAttempt_;
    std::size_t discardedOnLastClose_ { 0 };
    MessageHandler messageHandler_;
    DisconnectHandler disconnectHandler_;
};
