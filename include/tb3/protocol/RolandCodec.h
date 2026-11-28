#pragma once

#include "tb3/protocol/ProtocolMap.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace tb3::protocol {

constexpr std::uint8_t rolandManufacturer = 0x41;
constexpr std::uint8_t defaultDeviceId = 0x10;
constexpr std::uint8_t broadcastDeviceId = 0x7f;
constexpr std::uint8_t rq1Command = 0x11;
constexpr std::uint8_t dt1Command = 0x12;

enum class DecodeError {
    None,
    Truncated,
    NotSysEx,
    ForeignManufacturer,
    DeviceId,
    ModelId,
    Command,
    EmptyData,
    Checksum,
    AddressRange,
    NonSevenBit,
    WrongLength,
    WrongAddress
};

struct Dt1Message {
    std::uint8_t deviceId { defaultDeviceId };
    Address address;
    std::vector<std::uint8_t> data;
};

struct DecodeResult {
    DecodeError error { DecodeError::None };
    std::optional<Dt1Message> message;
};

struct IdentityReply {
    std::uint8_t deviceId { defaultDeviceId };
    std::array<std::uint8_t, 2> familyCode {};
    std::array<std::uint8_t, 2> familyMemberCode {};
    std::array<std::uint8_t, 4> softwareRevisionBytes {};
    bool isTb3 { false };
    std::string deviceName;
    std::optional<std::string> firmware;
};

[[nodiscard]] std::uint8_t rolandChecksum(std::span<const std::uint8_t> bytes);
[[nodiscard]] bool isChecksumValid(std::span<const std::uint8_t> bytes, std::uint8_t checksum);
[[nodiscard]] std::vector<std::uint8_t> encodeIdentityRequest(std::uint8_t deviceId = broadcastDeviceId);
[[nodiscard]] std::vector<std::uint8_t> encodeRq1(std::uint8_t deviceId, Address address, std::uint32_t size);
[[nodiscard]] std::vector<std::uint8_t> encodeDt1(std::uint8_t deviceId, Address address,
                                                  std::span<const std::uint8_t> data);
[[nodiscard]] DecodeResult decodeRawDt1(std::span<const std::uint8_t> frame,
                                        std::uint8_t configuredDeviceId);
[[nodiscard]] DecodeResult decodeDt1(std::span<const std::uint8_t> frame,
                                     std::uint8_t configuredDeviceId,
                                     const ParameterRegistry& registry,
                                     bool extendedLayerEnabled = false);
[[nodiscard]] std::optional<IdentityReply> decodeIdentityReply(std::span<const std::uint8_t> frame);
[[nodiscard]] bool isIdentityReply(std::span<const std::uint8_t> frame);
[[nodiscard]] std::string hex(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::string toString(DecodeError error);

} // namespace tb3::protocol
