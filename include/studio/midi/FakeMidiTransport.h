#pragma once

#include "studio/midi/IMidiTransport.h"

#include <mutex>
#include <optional>

namespace studio::midi {

class FakeMidiTransport final : public IMidiTransport {
public:
    FakeMidiTransport();

    [[nodiscard]] std::vector<MidiPort> enumeratePorts() const override;
    bool open(const std::string& inputId, const std::string& outputId) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override;
    bool send(std::span<const std::uint8_t> message) override;
    void setMessageHandler(MessageHandler handler) override;
    void setDisconnectHandler(DisconnectHandler handler) override;

    void inject(std::span<const std::uint8_t> message);
    void simulateDisconnect();
    void clearSent();
    void disconnectAfterSuccessfulSends(std::size_t count);
    [[nodiscard]] std::vector<Bytes> sent() const;
    [[nodiscard]] std::size_t writeCount() const;
    [[nodiscard]] std::size_t readRequestCount() const;

private:
    mutable std::mutex mutex_;
    bool open_ { false };
    std::vector<Bytes> sent_;
    MessageHandler messageHandler_;
    DisconnectHandler disconnectHandler_;
    std::optional<std::size_t> disconnectAfter_;
    std::size_t successfulSends_ { 0 };
};

} // namespace studio::midi
