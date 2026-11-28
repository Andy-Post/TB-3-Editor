#include "JuceMidiTransport.h"

#include <algorithm>

namespace {
bool offlineMode() { return juce::SystemStats::getEnvironmentVariable("TB3EDITOR_OFFLINE", {}) == "1"; }
}

JuceMidiTransport::JuceMidiTransport() { startTimer(500); }
// Regular shutdown: accepted writes are still delivered before the device closes.
JuceMidiTransport::~JuceMidiTransport() { closeImpl(true); }

std::shared_ptr<AsyncMidiSender> JuceMidiTransport::makeSender(AsyncMidiSender::SendFunction send) {
    return std::make_shared<AsyncMidiSender>(std::move(send), AsyncMidiSender::defaultMaxQueued,
                                             [this] { reportWriteFailure(); });
}

// Runs on the sender worker. A failed device write means the write path can no
// longer be trusted, so it is reported as a disconnect; the engine receives it
// through its owner-thread inbox and closes the transport there.
void JuceMidiTransport::reportWriteFailure() {
    DisconnectHandler handler;
    {
        std::lock_guard lock(mutex_);
        handler = disconnectHandler_;
    }
    if (handler) handler();
}

std::vector<studio::midi::MidiPort> JuceMidiTransport::enumeratePorts() const {
    std::vector<studio::midi::MidiPort> result;
    if (offlineMode()) return result;
    for (const auto& device : juce::MidiInput::getAvailableDevices())
        result.push_back({device.identifier.toStdString(), device.name.toStdString(), true, false});
    for (const auto& device : juce::MidiOutput::getAvailableDevices())
        result.push_back({device.identifier.toStdString(), device.name.toStdString(), false, true});
    return result;
}

bool JuceMidiTransport::open(const std::string& inputId, const std::string& outputId) {
    close();
    if (offlineMode()) return false;
    OpenAttempt attempt;
    auto newInput = juce::MidiInput::openDevice(juce::String(inputId), this);
    auto uniqueOutput = juce::MidiOutput::openDevice(juce::String(outputId));
    attempt.inputOpened = newInput != nullptr;
    attempt.outputOpened = uniqueOutput != nullptr;
    if (!newInput || !uniqueOutput) {
        std::lock_guard lock(mutex_);
        lastOpenAttempt_ = std::move(attempt);
        return false;
    }
    auto newOutput = std::shared_ptr<juce::MidiOutput>(std::move(uniqueOutput));
    auto newSender = makeSender([output = newOutput](const auto& message) {
        output->sendMessageNow(juce::MidiMessage(message.data(), static_cast<int>(message.size())));
    });
    newInput->start();
    {
        std::lock_guard lock(mutex_);
        inputId_ = inputId;
        outputId_ = outputId;
        input_ = std::move(newInput);
        output_ = std::move(newOutput);
        sender_ = std::move(newSender);
        lastOpenAttempt_ = std::move(attempt);
    }
    return true;
}

bool JuceMidiTransport::openWithSendFunctionForTesting(AsyncMidiSender::SendFunction send) {
    close();
    auto newSender = makeSender(std::move(send));
    std::lock_guard lock(mutex_);
    sender_ = std::move(newSender);
    return true;
}

void JuceMidiTransport::injectForTesting(std::span<const std::uint8_t> message) {
    handleIncomingMidiMessage(nullptr, juce::MidiMessage(message.data(), static_cast<int>(message.size())));
}

// Disconnect/abort path: queued writes that were not handed to the device are discarded.
void JuceMidiTransport::close() { closeImpl(false); }

std::size_t JuceMidiTransport::discardedOnLastClose() const {
    std::lock_guard lock(mutex_);
    return discardedOnLastClose_;
}

void JuceMidiTransport::closeImpl(bool drain) {
    std::unique_ptr<juce::MidiInput> input;
    std::shared_ptr<AsyncMidiSender> sender;
    std::shared_ptr<juce::MidiOutput> output;
    {
        std::lock_guard lock(mutex_);
        input = std::move(input_);
        sender = std::move(sender_);
        output = std::move(output_);
    }
    // Waiting happens without mutex_. stop() drains (regular shutdown); cancel()
    // discards queued writes and only waits for the write already in progress.
    if (input) input->stop();
    std::size_t discarded = 0;
    if (sender) {
        if (drain) sender->stop();
        else discarded = sender->cancel();
    }
    if (sender) {
        std::lock_guard lock(mutex_);
        discardedOnLastClose_ = discarded;
    }
    sender.reset();
    output.reset();
    input.reset();
}

bool JuceMidiTransport::isOpen() const {
    std::lock_guard lock(mutex_);
    return sender_ != nullptr;
}

bool JuceMidiTransport::send(std::span<const std::uint8_t> message) {
    if (offlineMode()) return false;
    std::lock_guard lock(mutex_);
    return sender_ && sender_->send(message);
}

bool JuceMidiTransport::flush() {
    std::shared_ptr<AsyncMidiSender> sender;
    {
        std::lock_guard lock(mutex_);
        sender = sender_;
    }
    return sender && sender->flush();
}

void JuceMidiTransport::setMessageHandler(MessageHandler handler) {
    std::lock_guard lock(mutex_);
    messageHandler_ = std::move(handler);
}

void JuceMidiTransport::setDisconnectHandler(DisconnectHandler handler) {
    std::lock_guard lock(mutex_);
    disconnectHandler_ = std::move(handler);
}

JuceMidiTransport::OpenAttempt JuceMidiTransport::lastOpenAttempt() const {
    std::lock_guard lock(mutex_);
    return lastOpenAttempt_;
}

void JuceMidiTransport::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) {
    MessageHandler handler;
    {
        std::lock_guard lock(mutex_);
        handler = messageHandler_;
    }
    if (!handler) return;
    const auto* data = message.getRawData();
    const auto size = static_cast<std::size_t>(message.getRawDataSize());
    std::vector<std::uint8_t> bytes(data, data + size);
    handler(bytes);
}

void JuceMidiTransport::timerCallback() {
    std::string inId;
    std::string outId;
    DisconnectHandler handler;
    {
        std::lock_guard lock(mutex_);
        if (!input_ || !output_) return;
        inId = inputId_;
        outId = outputId_;
        handler = disconnectHandler_;
    }
    const auto ports = enumeratePorts();
    const bool inputPresent = std::any_of(ports.begin(), ports.end(), [&](const auto& p) { return p.input && p.identifier == inId; });
    const bool outputPresent = std::any_of(ports.begin(), ports.end(), [&](const auto& p) { return p.output && p.identifier == outId; });
    if (!inputPresent || !outputPresent) {
        close();
        if (handler) handler();
    }
}
