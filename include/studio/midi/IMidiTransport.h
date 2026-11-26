#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace studio::midi {

struct MidiPort {
    std::string identifier;
    std::string name;
    bool input { false };
    bool output { false };
};

class IMidiTransport {
public:
    using Bytes = std::vector<std::uint8_t>;
    using MessageHandler = std::function<void(std::span<const std::uint8_t>)>;
    using DisconnectHandler = std::function<void()>;

    virtual ~IMidiTransport() = default;
    [[nodiscard]] virtual std::vector<MidiPort> enumeratePorts() const = 0;
    virtual bool open(const std::string& inputId, const std::string& outputId) = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual bool isOpen() const = 0;
    virtual bool send(std::span<const std::uint8_t> message) = 0;
    virtual void setMessageHandler(MessageHandler handler) = 0;
    virtual void setDisconnectHandler(DisconnectHandler handler) = 0;
    // R2 F02: close() aborts. Accepted writes that were not handed to the device
    // yet are discarded, never replayed later. Reports how many the last close dropped.
    [[nodiscard]] virtual std::size_t discardedOnLastClose() const { return 0; }
};

} // namespace studio::midi
