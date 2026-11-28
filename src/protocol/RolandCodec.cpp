#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace tb3::protocol {
namespace {
constexpr std::array<std::uint8_t, 3> modelId {0x00, 0x00, 0x7b};

std::array<std::uint8_t, 4> sizeBytes(std::uint32_t size) {
    return {static_cast<std::uint8_t>((size >> 21) & 0x7f),
            static_cast<std::uint8_t>((size >> 14) & 0x7f),
            static_cast<std::uint8_t>((size >> 7) & 0x7f),
            static_cast<std::uint8_t>(size & 0x7f)};
}

bool supportedDevice(std::uint8_t id, std::uint8_t configured) {
    return id == configured || id == broadcastDeviceId;
}
}

std::uint8_t rolandChecksum(std::span<const std::uint8_t> bytes) {
    unsigned sum = 0;
    for (const auto byte : bytes) {
        if (byte > 0x7f) throw std::invalid_argument("Checksum input must be seven-bit");
        sum += byte;
    }
    return static_cast<std::uint8_t>((128u - (sum & 0x7fu)) & 0x7fu);
}

bool isChecksumValid(std::span<const std::uint8_t> bytes, std::uint8_t checksum) {
    return checksum <= 0x7f && rolandChecksum(bytes) == checksum;
}

std::vector<std::uint8_t> encodeIdentityRequest(std::uint8_t deviceId) {
    if (deviceId > 0x7f) throw std::invalid_argument("Invalid device id");
    return {0xf0, 0x7e, deviceId, 0x06, 0x01, 0xf7};
}

std::vector<std::uint8_t> encodeRq1(std::uint8_t deviceId, Address address, std::uint32_t size) {
    if (deviceId > 0x7f) throw std::invalid_argument("Invalid device id");
    std::vector<std::uint8_t> payload(address.bytes.begin(), address.bytes.end());
    const auto sizePart = sizeBytes(size);
    payload.insert(payload.end(), sizePart.begin(), sizePart.end());
    std::vector<std::uint8_t> result {0xf0, rolandManufacturer, deviceId, modelId[0], modelId[1], modelId[2], rq1Command};
    result.insert(result.end(), payload.begin(), payload.end());
    result.push_back(rolandChecksum(payload));
    result.push_back(0xf7);
    return result;
}

std::vector<std::uint8_t> encodeDt1(std::uint8_t deviceId, Address address, std::span<const std::uint8_t> data) {
    if (deviceId > 0x7f || data.empty()) throw std::invalid_argument("Invalid DT1 arguments");
    std::vector<std::uint8_t> payload(address.bytes.begin(), address.bytes.end());
    for (const auto byte : data) {
        if (byte > 0x7f) throw std::invalid_argument("DT1 data must be seven-bit");
        payload.push_back(byte);
    }
    std::vector<std::uint8_t> result {0xf0, rolandManufacturer, deviceId, modelId[0], modelId[1], modelId[2], dt1Command};
    result.insert(result.end(), payload.begin(), payload.end());
    result.push_back(rolandChecksum(payload));
    result.push_back(0xf7);
    return result;
}

DecodeResult decodeRawDt1(std::span<const std::uint8_t> frame, std::uint8_t configuredDeviceId) {
    const auto fail = [](DecodeError error) { return DecodeResult {error, std::nullopt}; };
    if (frame.size() < 13) return fail(DecodeError::Truncated);
    if (frame.front() != 0xf0 || frame.back() != 0xf7) return fail(DecodeError::NotSysEx);
    if (frame[1] != rolandManufacturer) return fail(DecodeError::ForeignManufacturer);
    if (!supportedDevice(frame[2], configuredDeviceId)) return fail(DecodeError::DeviceId);
    if (!std::equal(modelId.begin(), modelId.end(), frame.begin() + 3)) return fail(DecodeError::ModelId);
    if (frame[6] != dt1Command) return fail(DecodeError::Command);
    Address address {{frame[7], frame[8], frame[9], frame[10]}};
    for (const auto byte : address.bytes) if (byte > 0x7f) return fail(DecodeError::NonSevenBit);
    const auto dataLength = frame.size() - 13;
    if (dataLength == 0) return fail(DecodeError::EmptyData);
    std::vector<std::uint8_t> data(frame.begin() + 11, frame.end() - 2);
    if (std::any_of(data.begin(), data.end(), [](auto byte) { return byte > 0x7f; })) return fail(DecodeError::NonSevenBit);
    std::vector<std::uint8_t> checksumBytes(address.bytes.begin(), address.bytes.end());
    checksumBytes.insert(checksumBytes.end(), data.begin(), data.end());
    if (!isChecksumValid(checksumBytes, frame[frame.size() - 2])) return fail(DecodeError::Checksum);
    return {DecodeError::None, Dt1Message {frame[2], address, std::move(data)}};
}

DecodeResult decodeDt1(std::span<const std::uint8_t> frame,
                       std::uint8_t configuredDeviceId,
                       const ParameterRegistry& registry,
                       bool extendedLayerEnabled) {
    auto decoded = decodeRawDt1(frame, configuredDeviceId);
    if (decoded.error != DecodeError::None) return decoded;
    if (!registry.isWhitelisted(decoded.message->address, decoded.message->data.size(), extendedLayerEnabled))
        return {DecodeError::AddressRange, std::nullopt};
    return decoded;
}

std::optional<IdentityReply> decodeIdentityReply(std::span<const std::uint8_t> frame) {
    // Roland uses a one-byte manufacturer ID, so its Universal Identity Reply is 15 bytes.
    if (frame.size() != 15 || frame.front() != 0xf0 || frame.back() != 0xf7) return std::nullopt;
    if (frame[1] != 0x7e || frame[3] != 0x06 || frame[4] != 0x02 || frame[5] != rolandManufacturer)
        return std::nullopt;
    if (std::any_of(frame.begin() + 1, frame.end() - 1, [](auto byte) { return byte > 0x7f; }))
        return std::nullopt;

    IdentityReply result;
    result.deviceId = frame[2];
    std::copy_n(frame.begin() + 6, 2, result.familyCode.begin());
    std::copy_n(frame.begin() + 8, 2, result.familyMemberCode.begin());
    std::copy_n(frame.begin() + 10, 4, result.softwareRevisionBytes.begin());

    // Confirmed against a real TB-3 on 2026-09-15. Do not interpret the four
    // revision bytes as firmware without a separately validated encoding rule.
    result.isTb3 = result.familyCode == std::array<std::uint8_t, 2>{0x7b, 0x02}
                && result.familyMemberCode == std::array<std::uint8_t, 2>{0x00, 0x00};
    result.deviceName = result.isTb3 ? "Roland TB-3" : "Roland device (identity not recognized)";
    return result;
}

bool isIdentityReply(std::span<const std::uint8_t> frame) {
    return decodeIdentityReply(frame).has_value();
}

std::string hex(std::span<const std::uint8_t> bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i) out << ' ';
        out << std::setw(2) << static_cast<int>(bytes[i]);
    }
    return out.str();
}

std::string toString(DecodeError error) {
    switch (error) {
        case DecodeError::None: return "NONE";
        case DecodeError::Truncated: return "TRUNCATED";
        case DecodeError::NotSysEx: return "NOT_SYSEX";
        case DecodeError::ForeignManufacturer: return "FOREIGN_MANUFACTURER";
        case DecodeError::DeviceId: return "DEVICE_ID";
        case DecodeError::ModelId: return "MODEL_ID";
        case DecodeError::Command: return "COMMAND";
        case DecodeError::EmptyData: return "EMPTY_DATA";
        case DecodeError::Checksum: return "CHECKSUM";
        case DecodeError::AddressRange: return "ADDRESS_RANGE";
        case DecodeError::NonSevenBit: return "NON_SEVEN_BIT";
        case DecodeError::WrongLength: return "WRONG_LENGTH";
        case DecodeError::WrongAddress: return "WRONG_ADDRESS";
    }
    return "UNKNOWN";
}

} // namespace tb3::protocol
