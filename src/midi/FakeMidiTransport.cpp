#include "studio/midi/FakeMidiTransport.h"

#include <algorithm>

namespace studio::midi {

FakeMidiTransport::FakeMidiTransport() = default;

std::vector<MidiPort> FakeMidiTransport::enumeratePorts() const {
    return {{"fake-in", "Deterministic Fake Input", true, false},
            {"fake-out", "Deterministic Fake Output", false, true}};
}

bool FakeMidiTransport::open(const std::string& inputId, const std::string& outputId) {
    std::lock_guard lock(mutex_);
    open_ = inputId == "fake-in" && outputId == "fake-out";
    successfulSends_ = 0;
    return open_;
}

void FakeMidiTransport::close() {
    std::lock_guard lock(mutex_);
    open_ = false;
}

bool FakeMidiTransport::isOpen() const {
    std::lock_guard lock(mutex_);
    return open_;
}

bool FakeMidiTransport::send(std::span<const std::uint8_t> message) {
    bool disconnect = false;
    {
        std::lock_guard lock(mutex_);
        if (!open_) return false;
        if (disconnectAfter_ && successfulSends_ >= *disconnectAfter_) {
            disconnect = true;
        } else {
            sent_.emplace_back(message.begin(), message.end());
            ++successfulSends_;
            return true;
        }
    }
    simulateDisconnect();
    return false;
}

void FakeMidiTransport::setMessageHandler(MessageHandler handler) {
    std::lock_guard lock(mutex_);
    messageHandler_ = std::move(handler);
}

void FakeMidiTransport::setDisconnectHandler(DisconnectHandler handler) {
    std::lock_guard lock(mutex_);
    disconnectHandler_ = std::move(handler);
}

void FakeMidiTransport::inject(std::span<const std::uint8_t> message) {
    MessageHandler handler;
    {
        std::lock_guard lock(mutex_);
        if (!open_) return;
        handler = messageHandler_;
    }
    if (handler) handler(message);
}

void FakeMidiTransport::simulateDisconnect() {
    DisconnectHandler handler;
    {
        std::lock_guard lock(mutex_);
        if (!open_) return;
        open_ = false;
        handler = disconnectHandler_;
    }
    if (handler) handler();
}

void FakeMidiTransport::clearSent() {
    std::lock_guard lock(mutex_);
    sent_.clear();
    successfulSends_ = 0;
    disconnectAfter_.reset();
}

void FakeMidiTransport::disconnectAfterSuccessfulSends(std::size_t count) {
    std::lock_guard lock(mutex_);
    disconnectAfter_ = count;
}

std::vector<IMidiTransport::Bytes> FakeMidiTransport::sent() const {
    std::lock_guard lock(mutex_);
    return sent_;
}

std::size_t FakeMidiTransport::writeCount() const {
    const auto messages = sent();
    return static_cast<std::size_t>(std::count_if(messages.begin(), messages.end(), [](const Bytes& bytes) {
        if (bytes.size() == 3 && (bytes[0] & 0xf0) == 0xb0) return true;
        return bytes.size() > 7 && bytes[0] == 0xf0 && bytes[6] == 0x12;
    }));
}

std::size_t FakeMidiTransport::readRequestCount() const {
    const auto messages = sent();
    return static_cast<std::size_t>(std::count_if(messages.begin(), messages.end(), [](const Bytes& bytes) {
        const bool identity = bytes.size() == 6 && bytes[0] == 0xf0 && bytes[1] == 0x7e && bytes[3] == 0x06 && bytes[4] == 0x01;
        const bool rq1 = bytes.size() > 7 && bytes[0] == 0xf0 && bytes[6] == 0x11;
        return identity || rq1;
    }));
}

} // namespace studio::midi
