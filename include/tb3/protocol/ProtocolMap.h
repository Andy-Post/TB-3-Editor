#pragma once

#include "studio/core/Types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace tb3::protocol {

namespace core = ::studio::core;

struct Address {
    std::array<std::uint8_t, 4> bytes {};
    auto operator<=>(const Address&) const = default;
    [[nodiscard]] std::uint32_t linear() const;
    [[nodiscard]] std::string hex() const;
};

enum class Encoding { SevenBit, NibblePair };
enum class ReadCapability { Supported, Unsupported };
enum class WriteCapability { Unsupported, Cc, Dt1, CcAndDt1 };
enum class BlockId { Patch, Distortion, Efx1, Efx2, ExtendedLfo, ExtendedVcf };

// Documented names are display references, never write permissions.
[[nodiscard]] const char* effectAssignmentTargetName(std::uint8_t id);

struct LiveControlEndpoint {
    std::uint8_t channel { 2 }; // one-based MIDI channel
    std::uint8_t controller {};
    int minimum { 0 };
    int maximum { 127 };
    core::CapabilityStatus deviceToHost { core::CapabilityStatus::Untested };
    core::CapabilityStatus hostToDevice { core::CapabilityStatus::Untested };
    core::CapabilityStatus echo { core::CapabilityStatus::Untested };
};

struct StoredEndpoint {
    Address address;
    core::CapabilityStatus read { core::CapabilityStatus::Untested };
    core::CapabilityStatus write { core::CapabilityStatus::Untested };
    core::CapabilityStatus verify { core::CapabilityStatus::Untested };
};

struct ParameterDefinition {
    core::ParameterId id;
    std::string technicalName;
    std::optional<Address> address;
    std::optional<std::uint8_t> cc;
    Encoding encoding { Encoding::SevenBit };
    int rawMin { 0 };
    int rawMax { 127 };
    ReadCapability read { ReadCapability::Unsupported };
    WriteCapability write { WriteCapability::Cc };
    std::optional<BlockId> block;
    core::ProtocolClass protocol { core::ProtocolClass::Official };
    std::string source;
    std::optional<LiveControlEndpoint> liveEndpoint;
    std::optional<StoredEndpoint> storedEndpoint;
    core::CapabilityStatus availability { core::CapabilityStatus::Available };

    [[nodiscard]] std::size_t byteLength() const;
    [[nodiscard]] std::vector<std::uint8_t> encodeValue(int value) const;
    [[nodiscard]] int decodeValue(std::span<const std::uint8_t> bytes) const;
    void requireValue(int value) const;
};

// UX-001 hardware acceptance 12.12.2026: a value the TB-3 only reports, such as Pattern Slide and
// Pattern Accent from its running sequencer (CC 102/103), is no sound setting. It is never part of a
// new preset, never sent by a preset transfer and never counts as an unsaved change.
[[nodiscard]] inline bool deviceOutputOnly(const ParameterDefinition& parameter) {
    return parameter.liveEndpoint && !parameter.storedEndpoint
        && parameter.liveEndpoint->hostToDevice != core::CapabilityStatus::Available;
}

// UX-001 CC probe 12.12.2026 (tools/ux001_cc_probe.py, read back from the active sound buffer):
// CC 74/71/12 change the VCF recall view (Cutoff, Resonance, Env depth) and CC 16 the Accent bytes of
// the assign view; no official block carries them, so a preset transfer restores them only by CC.
// CC 13 (Env Mod Y) overwrites PATCH Decay and CC 17 (Effect) the parameter the EFFECT knob is
// assigned to: sent after the official blocks they replace block bytes. Scatter and Tuning were not
// sent (no readable byte is known for them, Scatter acts on the pattern playback). A preset
// transfer therefore sends only these four controller values.
[[nodiscard]] inline bool presetTransfersByCc(const std::string& id) {
    return id == "cutoff" || id == "resonance" || id == "env-mod-x" || id == "accent";
}

struct BlockDefinition {
    BlockId id;
    std::string name;
    Address start;
    std::uint32_t size;
    core::ProtocolClass protocol { core::ProtocolClass::Official };
    core::CapabilityStatus availability { core::CapabilityStatus::Available };
    std::string source;
};

struct EffectMeaning {
    BlockId block;
    int typeValue;
    int slot;
    std::string name;
    int rawMin;
    int rawMax;
    std::string display;
};

class ParameterRegistry {
public:
    ParameterRegistry();
    [[nodiscard]] const std::vector<ParameterDefinition>& all() const;
    [[nodiscard]] const std::vector<BlockDefinition>& blocks() const;
    [[nodiscard]] const ParameterDefinition& byId(const core::ParameterId& id) const;
    [[nodiscard]] const ParameterDefinition* byCc(std::uint8_t cc) const;
    [[nodiscard]] const ParameterDefinition* byLiveCc(std::uint8_t channel, std::uint8_t cc) const;
    [[nodiscard]] const ParameterDefinition* at(Address address) const;
    [[nodiscard]] const BlockDefinition& block(BlockId id) const;
    [[nodiscard]] std::vector<const ParameterDefinition*> parametersIn(BlockId id) const;
    [[nodiscard]] bool isWhitelisted(Address start, std::size_t length,
                                     bool extendedLayerEnabled = false) const;
    [[nodiscard]] core::CapabilityPresentation presentation(const ParameterDefinition& parameter,
                                                            bool extendedLayerEnabled) const;
    [[nodiscard]] core::CapabilityPresentation presentation(const BlockDefinition& block,
                                                            bool extendedLayerEnabled) const;
    [[nodiscard]] const EffectMeaning* effectMeaning(BlockId block, int typeValue, int slot) const;
    [[nodiscard]] const std::string* effectTypeName(BlockId block, int typeValue) const;

private:
    std::vector<ParameterDefinition> parameters_;
    std::vector<BlockDefinition> blocks_;
    std::vector<EffectMeaning> effectMeanings_;
};

enum class PresentationSection { Performance, Sound, Effects, Extended };
enum class ControlType { Knob, Toggle, Segments, XYAxis };
enum class ControlDimension { X, Y };

struct PresentationItem {
    core::ParameterId parameter;
    PresentationSection section;
    std::string group;
    int order { 0 };
    ControlType control { ControlType::Knob };
    bool prominent { false };
    std::optional<std::string> logicalControl;
    std::optional<ControlDimension> dimension;
};

class PresentationSchema {
public:
    PresentationSchema();
    [[nodiscard]] const std::vector<PresentationItem>& all() const;
    [[nodiscard]] std::vector<PresentationItem> section(PresentationSection section) const;

private:
    std::vector<PresentationItem> items_;
};

std::string toString(BlockId id);

} // namespace tb3::protocol
