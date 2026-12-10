#include "tb3/protocol/ProtocolMap.h"

#include <algorithm>
#include <iomanip>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace tb3::protocol {

const char* effectAssignmentTargetName(std::uint8_t id) {
    // Dope Robot v1.4.1 and the 2.21 panel agree on these IDs. Omit gaps and conflicting entries.
    switch (id) {
        case 0x00: return "LFO Rate";
        case 0x36: return "VCF Cutoff";
        case 0x37: return "VCF Resonance";
        case 0x45: return "Distortion Drive";
        case 0x46: return "Distortion Bottom";
        case 0x47: return "Distortion Tone";
        case 0x48: return "Distortion Effect Level";
        case 0x6a: return "EFX 1 Tremolo Depth";
        case 0x6c: return "EFX 1 Tremolo Level";
        case 0x71: return "EFX 1 Chorus Depth";
        case 0x79: return "EFX 1 Flanger Depth";
        case 0x84: return "EFX 1 Phaser Depth";
        case 0x91: return "EFX 1 Delay Effect Level";
        case 0xc9: return "EFX 2 Tremolo Depth";
        case 0xcb: return "EFX 2 Tremolo Level";
        case 0xd8: return "EFX 2 Flanger Depth";
        case 0xf0: return "EFX 2 Delay Effect Level";
        case 0xf9: return "EFX 2 Reverb Effect Level";
        default: return nullptr;
    }
}

namespace {

constexpr const char* sourceP2 = "TB-3_MI_1.pdf v1.10 p2, Parameter Address Map";
constexpr const char* sourceP3 = "TB-3_MI_1.pdf v1.10 p3, Parameter Address Map";
constexpr const char* sourceCc = "TB-3_MI_1.pdf v1.10 p1, Control Change";
constexpr const char* sourceDopeRobot =
    "Dope Robot, Unofficial TB-3 MIDI Sysex Implementation v1.4.1 (2024-08-23)";

Address addr(int a, int b, int c, int d) {
    return {{static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
             static_cast<std::uint8_t>(c), static_cast<std::uint8_t>(d)}};
}

ParameterDefinition ccOnly(std::string id, std::string name, int cc) {
    return {std::move(id), std::move(name), std::nullopt, static_cast<std::uint8_t>(cc),
            Encoding::SevenBit, 0, 127, ReadCapability::Unsupported,
            WriteCapability::Cc, std::nullopt, core::ProtocolClass::Official, sourceCc};
}

ParameterDefinition controller(std::string id, std::string name, int offset, int cc) {
    return {std::move(id), std::move(name), addr(0x00, 0x10, 0x00, offset), static_cast<std::uint8_t>(cc),
            Encoding::NibblePair, 0, 255, ReadCapability::Unsupported,
            WriteCapability::CcAndDt1, std::nullopt, core::ProtocolClass::Official, sourceP2};
}

ParameterDefinition seven(std::string id, std::string name, Address address, int min, int max,
                          BlockId block, const char* source) {
    return {std::move(id), std::move(name), address, std::nullopt, Encoding::SevenBit, min, max,
            ReadCapability::Supported, WriteCapability::Dt1, block, core::ProtocolClass::Official, source};
}

ParameterDefinition nibble(std::string id, std::string name, Address address, BlockId block, const char* source) {
    return {std::move(id), std::move(name), address, std::nullopt, Encoding::NibblePair, 0, 255,
            ReadCapability::Supported, WriteCapability::Dt1, block, core::ProtocolClass::Official, source};
}

ParameterDefinition reSeven(std::string id, std::string name, Address address, int min, int max,
                            BlockId block, bool writable = false) {
    return {std::move(id), std::move(name), address, std::nullopt, Encoding::SevenBit, min, max,
            ReadCapability::Supported, writable ? WriteCapability::Dt1 : WriteCapability::Unsupported,
            block, core::ProtocolClass::ReVerified, sourceDopeRobot, std::nullopt, std::nullopt,
            core::CapabilityStatus::Available};
}

ParameterDefinition reNibble(std::string id, std::string name, Address address, BlockId block) {
    return {std::move(id), std::move(name), address, std::nullopt, Encoding::NibblePair, 0, 255,
            ReadCapability::Supported, WriteCapability::Unsupported, block,
            core::ProtocolClass::ReVerified, sourceDopeRobot, std::nullopt, std::nullopt,
            core::CapabilityStatus::Available};
}

} // namespace

std::uint32_t Address::linear() const {
    std::uint32_t value = 0;
    for (auto byte : bytes) {
        if (byte > 0x7f) throw std::invalid_argument("Roland address is not 7-bit");
        value = value * 128u + byte;
    }
    return value;
}

std::string Address::hex() const {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i) out << ' ';
        out << std::setw(2) << static_cast<int>(bytes[i]);
    }
    return out.str();
}

std::size_t ParameterDefinition::byteLength() const { return encoding == Encoding::SevenBit ? 1u : 2u; }

std::vector<std::uint8_t> ParameterDefinition::encodeValue(int value) const {
    requireValue(value);
    if (encoding == Encoding::SevenBit) return {static_cast<std::uint8_t>(value)};
    return {static_cast<std::uint8_t>((value >> 4) & 0x0f), static_cast<std::uint8_t>(value & 0x0f)};
}

int ParameterDefinition::decodeValue(std::span<const std::uint8_t> bytes) const {
    if (bytes.size() != byteLength()) throw std::invalid_argument("Wrong encoded value length for " + id);
    int value = 0;
    if (encoding == Encoding::SevenBit) {
        if (bytes[0] > 0x7f) throw std::invalid_argument("Non-seven-bit value for " + id);
        value = bytes[0];
    } else {
        if (bytes[0] > 0x0f || bytes[1] > 0x0f) throw std::invalid_argument("Non-canonical nibble pair for " + id);
        value = (static_cast<int>(bytes[0]) << 4) | bytes[1];
    }
    requireValue(value);
    return value;
}

void ParameterDefinition::requireValue(int value) const {
    if (value < rawMin || value > rawMax) throw std::out_of_range("Value outside range for " + id);
}

ParameterRegistry::ParameterRegistry() {
    blocks_ = {
        {BlockId::Patch, "Patch", addr(0x00, 0x20, 0x00, 0x00), 0x21},
        {BlockId::Distortion, "Distortion", addr(0x00, 0x20, 0x10, 0x00), 0x07},
        {BlockId::Efx1, "EFX 1", addr(0x00, 0x20, 0x20, 0x00), 0x1a},
        {BlockId::Efx2, "EFX 2", addr(0x00, 0x20, 0x30, 0x00), 0x16},
        {BlockId::ExtendedLfo, "Extended LFO", addr(0x10, 0x00, 0x00, 0x00), 0x0d,
         core::ProtocolClass::ReVerified, core::CapabilityStatus::Available, sourceDopeRobot},
        {BlockId::ExtendedVcf, "Extended VCF", addr(0x10, 0x00, 0x0a, 0x00), 0x0b,
         core::ProtocolClass::ReVerified, core::CapabilityStatus::Available, sourceDopeRobot}};

    parameters_ = {
        ccOnly("modulation", "Modulation", 1),
        ccOnly("expression", "Expression", 11),
        controller("cutoff", "Cutoff", 0x00, 74),
        controller("resonance", "Resonance", 0x02, 71),
        controller("accent", "Accent", 0x04, 16),
        controller("effect", "Effect", 0x06, 17),
        controller("env-mod-x", "Env Mod X", 0x08, 12),
        controller("env-mod-y", "Env Mod Y", 0x0a, 13),
        controller("tuning", "Tuning", 0x0c, 104),
        ccOnly("scatter-type", "Scatter Type", 68),
        ccOnly("scatter-depth", "Scatter Depth", 69),
        ccOnly("pattern-slide", "Pattern Slide", 102),
        ccOnly("pattern-accent", "Pattern Accent", 103),

        seven("patch-sw-saw", "Saw Switch", addr(0,0x20,0,0), 0, 1, BlockId::Patch, sourceP2),
        seven("patch-mixer-saw", "Saw Level", addr(0,0x20,0,1), 0, 127, BlockId::Patch, sourceP2),
        seven("patch-sw-sqr", "Square Switch", addr(0,0x20,0,2), 0, 1, BlockId::Patch, sourceP2),
        seven("patch-mixer-sqr", "Square Level", addr(0,0x20,0,3), 0, 127, BlockId::Patch, sourceP2),
        seven("patch-sw-white-noise", "White Noise Switch", addr(0,0x20,0,4), 0, 1, BlockId::Patch, sourceP2),
        seven("patch-mixer-white-noise", "White Noise Level", addr(0,0x20,0,5), 0, 127, BlockId::Patch, sourceP2),
        seven("patch-sw-pink-noise", "Pink Noise Switch", addr(0,0x20,0,6), 0, 1, BlockId::Patch, sourceP2),
        seven("patch-mixer-pink-noise", "Pink Noise Level", addr(0,0x20,0,7), 0, 127, BlockId::Patch, sourceP2),
        seven("patch-decay", "Decay", addr(0,0x20,0,0x10), 0, 127, BlockId::Patch, sourceP2),
        seven("patch-volume", "Volume", addr(0,0x20,0,0x20), 0, 127, BlockId::Patch, sourceP2),

        seven("distortion-switch", "Distortion Switch", addr(0,0x20,0x10,0), 0, 1, BlockId::Distortion, sourceP2),
        seven("distortion-type", "Distortion Type", addr(0,0x20,0x10,1), 0, 24, BlockId::Distortion, sourceP2),
        seven("distortion-drive", "Distortion Drive", addr(0,0x20,0x10,2), 0, 120, BlockId::Distortion, sourceP2),
        seven("distortion-bottom", "Distortion Bottom", addr(0,0x20,0x10,3), 0, 100, BlockId::Distortion, sourceP2),
        seven("distortion-tone", "Distortion Tone", addr(0,0x20,0x10,4), 0, 100, BlockId::Distortion, sourceP2),
        seven("distortion-effect-level", "Distortion Effect Level", addr(0,0x20,0x10,5), 0, 100, BlockId::Distortion, sourceP2),
        seven("distortion-dry-level", "Distortion Dry Level", addr(0,0x20,0x10,6), 0, 100, BlockId::Distortion, sourceP2),

        seven("efx1-type", "EFX 1 Type", addr(0,0x20,0x20,0), 0, 10, BlockId::Efx1, sourceP2),
        seven("efx2-type", "EFX 2 Type", addr(0,0x20,0x30,0), 0, 9, BlockId::Efx2, sourceP3),

        reSeven("extended-lfo-rate", "LFO Rate", addr(0x10,0,0,0), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-delay", "LFO Delay", addr(0x10,0,0,1), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-wave-saw", "LFO Wave Saw", addr(0x10,0,0,2), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-wave-square", "LFO Wave Square", addr(0x10,0,0,3), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-wave-triangle", "LFO Wave Triangle", addr(0x10,0,0,4), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-wave-sine", "LFO Wave Sine", addr(0x10,0,0,5), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-cv-offset", "CV Offset LFO", addr(0x10,0,0,6), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-wave-sample-hold", "LFO Wave S&H", addr(0x10,0,0,7), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-depth-vco", "LFO Depth VCO", addr(0x10,0,0,8), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-depth-vcf", "LFO Depth VCF", addr(0x10,0,0,9), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-depth-vca", "LFO Depth VCA", addr(0x10,0,0,0x0a), 0, 127, BlockId::ExtendedLfo),
        reSeven("extended-lfo-bpm-sync", "LFO BPM Sync", addr(0x10,0,0,0x0b), 0, 1, BlockId::ExtendedLfo),
        reSeven("extended-lfo-retrigger", "LFO Retrigger", addr(0x10,0,0,0x0c), 0, 1,
                BlockId::ExtendedLfo, true),

        reNibble("extended-vcf-cutoff", "VCF Cutoff", addr(0x10,0,0x0a,0), BlockId::ExtendedVcf),
        reNibble("extended-vcf-resonance", "VCF Resonance", addr(0x10,0,0x0a,2), BlockId::ExtendedVcf),
        reNibble("extended-vcf-envelope-depth", "VCF Envelope Depth", addr(0x10,0,0x0a,4), BlockId::ExtendedVcf),
        reSeven("extended-vcf-envelope-attack", "VCF Envelope Attack", addr(0x10,0,0x0a,6), 0, 127, BlockId::ExtendedVcf),
        reSeven("extended-vcf-envelope-decay", "VCF Envelope Decay", addr(0x10,0,0x0a,7), 0, 127, BlockId::ExtendedVcf),
        reSeven("extended-vcf-envelope-sustain", "VCF Envelope Sustain", addr(0x10,0,0x0a,8), 0, 127, BlockId::ExtendedVcf),
        reSeven("extended-vcf-envelope-release", "VCF Envelope Release", addr(0x10,0,0x0a,9), 0, 127, BlockId::ExtendedVcf),
        reSeven("extended-vcf-key-follow", "VCF Key Follow", addr(0x10,0,0x0a,0x0a), 0, 127, BlockId::ExtendedVcf)
    };

    for (int slot = 1; slot <= 12; ++slot)
        parameters_.push_back(nibble("efx1-parameter-" + std::to_string(slot), "EFX 1 Parameter " + std::to_string(slot),
                                     addr(0,0x20,0x20,slot * 2), BlockId::Efx1, slot <= 5 ? sourceP2 : sourceP3));
    for (int slot = 1; slot <= 10; ++slot)
        parameters_.push_back(nibble("efx2-parameter-" + std::to_string(slot), "EFX 2 Parameter " + std::to_string(slot),
                                     addr(0,0x20,0x30,slot * 2), BlockId::Efx2, sourceP3));

    const auto addMode = [&](BlockId block, int type, std::initializer_list<std::tuple<const char*, int, const char*>> values) {
        int slot = 1;
        for (const auto& [name, max, display] : values)
            effectMeanings_.push_back({block, type, slot++, name, 0, max, display});
    };
    const auto addCommon = [&](BlockId block) {
        addMode(block, 1, {{"Compressor Switch",1,"Off, On"},{"Compressor Attack",124,"0..800 ms"},{"Compressor Release",124,"0..8000 ms"},{"Compressor Threshold",40,"-40..0 dB"},{"Compressor Ratio",13,"1:1.0..1:INF"},{"Compressor Knee",9,"Hard, Soft1..Soft9"},{"Compressor Gain",80,"-40..40 dB"},{"Compressor Balance",100,"-50..50"}});
        addMode(block, 2, {{"Ring Mod Switch",1,"Off, On"},{"Ring Mod Frequency",127,"0..127"},{"Ring Mod Sensitivity",127,"0..127"},{"Ring Mod Polarity",1,"Up, Down"},{"Ring Mod EQ Low",30,"-15..15 dB"},{"Ring Mod EQ High",30,"-15..15 dB"},{"Ring Mod Balance",100,"-50..50"},{"Ring Mod Level",127,"0..127"}});
        addMode(block, 3, {{"Bit Crusher Switch",1,"Off, On"},{"Bit Crusher Filter",127,"0..127"},{"Bit Crusher Sample Rate",127,"0..127"},{"Bit Crusher EQ Low",30,"-15..15 dB"},{"Bit Crusher EQ High",30,"-15..15 dB"},{"Bit Crusher Level",127,"0..127"}});
        addMode(block, 4, {{"Tremolo Switch",1,"Off, On"},{"Tremolo Type",5,"Tri..Random"},{"Tremolo Phase",100,"0..360 degrees"},{"Tremolo Rate",100,"8000..20 ms"},{"Tremolo BPM Sync",20,"Off..3/128"},{"Tremolo Shape",100,"0..100"},{"Tremolo Depth",100,"0..100"},{"Tremolo Pan Select",1,"Tremolo, Pan"},{"Tremolo Level",100,"0..100"}});
        addMode(block, 5, {{"Chorus Switch",1,"Off, On"},{"Chorus Mode",2,"Mono, Stereo1, Stereo2"},{"Chorus Rate",100,"8000..20 ms"},{"Chorus BPM Sync",20,"Off..3/128"},{"Chorus Depth",100,"0..100"},{"Chorus Pre Delay",80,"0..80 ms"},{"Chorus HPF",17,"Flat..800 Hz"},{"Chorus LPF",14,"630 Hz..Flat"},{"Chorus Level",100,"0..100"}});
        addMode(block, 6, {{"Flanger Switch",1,"Off, On"},{"Flanger Rate",100,"8000..20 ms"},{"Flanger BPM Sync",20,"Off..3/128"},{"Flanger Depth",100,"0..100"},{"Flanger Manual",100,"-50..50"},{"Flanger Resonance",100,"0..100"},{"Flanger Separation",100,"0..100"},{"Flanger HPF",10,"Flat..800 Hz"},{"Flanger Effect Level",100,"0..100"},{"Flanger Direct Level",100,"0..100"}});
        addMode(block, 7, {{"Phaser Switch",1,"Off, On"},{"Phaser Type",3,"4/8/12 Stage, Bi-Phase"},{"Phaser Rate",100,"8000..20 ms"},{"Phaser BPM Sync",20,"Off..3/128"},{"Phaser Depth",100,"0..100"},{"Phaser Manual",100,"-50..50"},{"Phaser Resonance",127,"0..127"},{"Phaser Step Rate",20,"Off..3/128"},{"Phaser Effect Level",100,"0..100"},{"Phaser Direct Level",100,"0..100"}});
        addMode(block, 8, {{"Delay Switch",1,"Off, On"},{"Delay Type",2,"Single, Pan, Stereo"},{"Delay Time",100,"0..100 ms"},{"Delay Tap Time",100,"0..100 %"},{"Delay BPM Sync",13,"Off..3/128"},{"Delay Feedback",100,"0..100"},{"Delay LPF",14,"630 Hz..Flat"},{"Delay HF Damp",30,"-30..0 dB"},{"Delay Effect Level",100,"0..100"},{"Delay Direct Level",100,"0..100"}});
    };
    addCommon(BlockId::Efx1);
    addCommon(BlockId::Efx2);
    addMode(BlockId::Efx1, 9, {{"Pitch Shifter Switch",1,"Off, On"},{"Pitch Shifter Voice",2,"1Mono, 2Mono, 2Stereo"},{"Pitch 1",48,"-2400..2400 cent"},{"Pitch 1 Pre Delay",100,"0..100 ms"},{"Pitch Feedback",100,"0..100"},{"Pitch 1 Effect Level",100,"0..100"},{"Pitch 2",48,"-2400..2400 cent"},{"Pitch 2 Pre Delay",100,"0..100 ms"},{"Pitch 2 Effect Level",100,"0..100"},{"Pitch Direct Level",100,"0..100"}});
    addMode(BlockId::Efx1, 10, {{"EQ Switch",1,"Off, On"},{"EQ Low Cut",17,"Flat..800 Hz"},{"EQ Low Gain",40,"-20..20 dB"},{"EQ Low Mid Frequency",27,"20 Hz..10 kHz"},{"EQ Low Mid Q",5,"0.5..16"},{"EQ Low Mid Gain",40,"-20..20 dB"},{"EQ High Mid Frequency",27,"20 Hz..10 kHz"},{"EQ High Mid Q",5,"0.5..16"},{"EQ High Mid Gain",40,"-20..20 dB"},{"EQ High Cut",14,"630 Hz..Flat"},{"EQ High Gain",40,"-20..20 dB"},{"EQ Level",40,"-20..20 dB"}});
    addMode(BlockId::Efx2, 9, {{"Reverb Switch",1,"Off, On"},{"Reverb Type",6,"Ambient..Modulation"},{"Reverb Time",99,"0..99"},{"Reverb Pre Delay",100,"0..100 ms"},{"Reverb HPF",17,"Flat..800 Hz"},{"Reverb LPF",14,"630 Hz..Flat"},{"Reverb Density",10,"0..10"},{"Reverb Effect Level",100,"0..100"},{"Reverb Direct Level",100,"0..100"},{"Reverb Spring Sensitivity",100,"0..100"}});

    // Endpoint capabilities describe dated real-hardware evidence, not what the
    // official protocol document merely permits or what a fake transport can do.
    for (auto& parameter : parameters_) {
        if (parameter.cc)
            parameter.liveEndpoint = LiveControlEndpoint {2, *parameter.cc, 0, 127};
        if (parameter.address)
            parameter.storedEndpoint = StoredEndpoint {*parameter.address};
    }

    const auto liveEvidence = [&](const char* id, core::CapabilityStatus input,
                                  core::CapabilityStatus output, core::CapabilityStatus echo) {
        auto& parameter = *std::find_if(parameters_.begin(), parameters_.end(),
            [&](const auto& candidate) { return candidate.id == id; });
        parameter.liveEndpoint->deviceToHost = input;
        parameter.liveEndpoint->hostToDevice = output;
        parameter.liveEndpoint->echo = echo;
    };
    for (const auto* id : {"cutoff", "resonance", "accent", "effect", "env-mod-x", "env-mod-y"})
        liveEvidence(id, core::CapabilityStatus::Available, core::CapabilityStatus::Available,
                     core::CapabilityStatus::Unavailable);
    liveEvidence("tuning", core::CapabilityStatus::Untested, core::CapabilityStatus::Available,
                 core::CapabilityStatus::Unavailable);
    liveEvidence("scatter-type", core::CapabilityStatus::Unavailable, core::CapabilityStatus::Available,
                 core::CapabilityStatus::Unavailable);
    liveEvidence("scatter-depth", core::CapabilityStatus::Unavailable, core::CapabilityStatus::Available,
                 core::CapabilityStatus::Unavailable);
    for (const auto* id : {"pattern-slide", "pattern-accent"})
        liveEvidence(id, core::CapabilityStatus::Available, core::CapabilityStatus::Untested,
                     core::CapabilityStatus::Untested);

    for (auto& parameter : parameters_) {
        if (!parameter.storedEndpoint) continue;
        if (parameter.block && parameter.protocol == core::ProtocolClass::Official)
            parameter.storedEndpoint->read = core::CapabilityStatus::Available;
        else if (parameter.block)
            parameter.storedEndpoint->read = parameter.protocol == core::ProtocolClass::ReVerified
                ? core::CapabilityStatus::Available : core::CapabilityStatus::Experimental;
        else {
            // The controller addresses respond, but the returned values did not
            // track physical control changes and are not usable state reads.
            parameter.storedEndpoint->read = core::CapabilityStatus::Unavailable;
            parameter.storedEndpoint->verify = core::CapabilityStatus::Unavailable;
        }
    }
    auto& drive = *std::find_if(parameters_.begin(), parameters_.end(),
        [](const auto& parameter) { return parameter.id == "distortion-drive"; });
    drive.storedEndpoint->write = core::CapabilityStatus::Available;
    drive.storedEndpoint->verify = core::CapabilityStatus::Available;

    auto& retrigger = *std::find_if(parameters_.begin(), parameters_.end(),
        [](const auto& parameter) { return parameter.id == "extended-lfo-retrigger"; });
    retrigger.storedEndpoint->write = core::CapabilityStatus::Available;
    retrigger.storedEndpoint->verify = core::CapabilityStatus::Available;

    std::sort(parameters_.begin(), parameters_.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
}

const std::vector<ParameterDefinition>& ParameterRegistry::all() const { return parameters_; }
const std::vector<BlockDefinition>& ParameterRegistry::blocks() const { return blocks_; }

const ParameterDefinition& ParameterRegistry::byId(const core::ParameterId& id) const {
    const auto it = std::find_if(parameters_.begin(), parameters_.end(), [&](const auto& p) { return p.id == id; });
    if (it == parameters_.end()) throw std::out_of_range("Unknown parameter: " + id);
    return *it;
}

const ParameterDefinition* ParameterRegistry::byCc(std::uint8_t cc) const {
    const auto it = std::find_if(parameters_.begin(), parameters_.end(), [&](const auto& p) { return p.cc == cc; });
    return it == parameters_.end() ? nullptr : &*it;
}

const ParameterDefinition* ParameterRegistry::byLiveCc(std::uint8_t channel, std::uint8_t cc) const {
    const auto it = std::find_if(parameters_.begin(), parameters_.end(), [&](const auto& parameter) {
        return parameter.liveEndpoint && parameter.liveEndpoint->channel == channel
            && parameter.liveEndpoint->controller == cc;
    });
    return it == parameters_.end() ? nullptr : &*it;
}

const ParameterDefinition* ParameterRegistry::at(Address address) const {
    const auto it = std::find_if(parameters_.begin(), parameters_.end(), [&](const auto& p) { return p.address == address; });
    return it == parameters_.end() ? nullptr : &*it;
}

const BlockDefinition& ParameterRegistry::block(BlockId id) const {
    const auto it = std::find_if(blocks_.begin(), blocks_.end(), [&](const auto& b) { return b.id == id; });
    if (it == blocks_.end()) throw std::out_of_range("Unknown block");
    return *it;
}

std::vector<const ParameterDefinition*> ParameterRegistry::parametersIn(BlockId id) const {
    std::vector<const ParameterDefinition*> result;
    for (const auto& parameter : parameters_) if (parameter.block == id) result.push_back(&parameter);
    return result;
}

bool ParameterRegistry::isWhitelisted(Address start, std::size_t length, bool extendedLayerEnabled) const {
    for (const auto& blockDef : blocks_) {
        if (presentation(blockDef, extendedLayerEnabled) == core::CapabilityPresentation::Hidden) continue;
        const auto begin = blockDef.start.linear();
        const auto end = begin + blockDef.size;
        if (start.linear() >= begin && start.linear() + length <= end) return true;
    }
    for (const auto& parameter : parameters_) {
        if (presentation(parameter, extendedLayerEnabled) == core::CapabilityPresentation::Hidden) continue;
        if (parameter.address == start && parameter.byteLength() == length) return true;
    }
    return false;
}

core::CapabilityPresentation ParameterRegistry::presentation(
    const ParameterDefinition& parameter, bool extendedLayerEnabled) const {
    return core::capabilityPresentation(parameter.protocol, parameter.availability, extendedLayerEnabled);
}

core::CapabilityPresentation ParameterRegistry::presentation(
    const BlockDefinition& blockDefinition, bool extendedLayerEnabled) const {
    return core::capabilityPresentation(blockDefinition.protocol, blockDefinition.availability,
                                        extendedLayerEnabled);
}

const EffectMeaning* ParameterRegistry::effectMeaning(BlockId blockId, int typeValue, int slot) const {
    const auto it = std::find_if(effectMeanings_.begin(), effectMeanings_.end(), [&](const auto& meaning) {
        return meaning.block == blockId && meaning.typeValue == typeValue && meaning.slot == slot;
    });
    return it == effectMeanings_.end() ? nullptr : &*it;
}

const std::string* ParameterRegistry::effectTypeName(BlockId blockId, int typeValue) const {
    static const std::array<std::string, 11> efx1 {
        "Bypass", "Compressor", "Ring Modulator", "Bit Crusher", "Tremolo", "Chorus",
        "Flanger", "Phaser", "Delay", "Pitch Shifter", "EQ"
    };
    static const std::array<std::string, 10> efx2 {
        "Bypass", "Compressor", "Ring Modulator", "Bit Crusher", "Tremolo", "Chorus",
        "Flanger", "Phaser", "Delay", "Reverb"
    };
    if (typeValue < 0) return nullptr;
    if (blockId == BlockId::Efx1 && static_cast<std::size_t>(typeValue) < efx1.size()) return &efx1[static_cast<std::size_t>(typeValue)];
    if (blockId == BlockId::Efx2 && static_cast<std::size_t>(typeValue) < efx2.size()) return &efx2[static_cast<std::size_t>(typeValue)];
    return nullptr;
}

PresentationSchema::PresentationSchema() {
    int order = 0;
    auto add = [&](std::string id, PresentationSection section, std::string group, ControlType control,
                   bool prominent, std::optional<std::string> logicalControl = std::nullopt,
                   std::optional<ControlDimension> dimension = std::nullopt) {
        items_.push_back({std::move(id), section, std::move(group), order++, control, prominent,
                          std::move(logicalControl), dimension});
    };
    add("cutoff", PresentationSection::Performance, "Live Controls", ControlType::Knob, true);
    add("resonance", PresentationSection::Performance, "Live Controls", ControlType::Knob, true);
    add("accent", PresentationSection::Performance, "Live Controls", ControlType::Knob, true);
    add("effect", PresentationSection::Performance, "Live Controls", ControlType::Knob, true);
    add("tuning", PresentationSection::Performance, "Live Controls", ControlType::Knob, true);
    add("modulation", PresentationSection::Performance, "Live Controls", ControlType::Knob, false);
    add("expression", PresentationSection::Performance, "Live Controls", ControlType::Knob, false);
    add("env-mod-x", PresentationSection::Performance, "Envelope", ControlType::XYAxis, true,
        "env-mod-xy", ControlDimension::X);
    add("env-mod-y", PresentationSection::Performance, "Envelope", ControlType::XYAxis, true,
        "env-mod-xy", ControlDimension::Y);
    add("scatter-type", PresentationSection::Performance, "Scatter", ControlType::Segments, false);
    add("scatter-depth", PresentationSection::Performance, "Scatter", ControlType::Knob, false);
    add("pattern-slide", PresentationSection::Performance, "Pattern Play", ControlType::Toggle, false);
    add("pattern-accent", PresentationSection::Performance, "Pattern Play", ControlType::Toggle, false);

    const std::vector<std::string> switches = {"patch-sw-saw", "patch-sw-sqr", "patch-sw-white-noise", "patch-sw-pink-noise"};
    for (const auto& id : switches) add(id, PresentationSection::Sound, "Oscillator", ControlType::Toggle, false);
    for (const auto& id : {"patch-mixer-saw", "patch-mixer-sqr", "patch-mixer-white-noise", "patch-mixer-pink-noise"})
        add(id, PresentationSection::Sound, "Mixer", ControlType::Knob, false);
    add("patch-decay", PresentationSection::Sound, "Envelope", ControlType::Knob, true);
    add("patch-volume", PresentationSection::Sound, "Output", ControlType::Knob, true);

    for (const auto& id : {"distortion-switch", "distortion-type", "distortion-drive", "distortion-bottom",
                           "distortion-tone", "distortion-effect-level", "distortion-dry-level"})
        add(id, PresentationSection::Effects, "Distortion", id == std::string("distortion-switch") ? ControlType::Toggle : ControlType::Knob, false);
    add("efx1-type", PresentationSection::Effects, "EFX 1", ControlType::Segments, false);
    for (int i = 1; i <= 12; ++i) add("efx1-parameter-" + std::to_string(i), PresentationSection::Effects, "EFX 1", ControlType::Knob, false);
    add("efx2-type", PresentationSection::Effects, "EFX 2", ControlType::Segments, false);
    for (int i = 1; i <= 10; ++i) add("efx2-parameter-" + std::to_string(i), PresentationSection::Effects, "EFX 2", ControlType::Knob, false);

    // G2 6.6 (Andy, 16 Nov 2026): the Extended parameters are sound parameters and are shown
    // in the Sound view below the official ones, in this order: filter, filter envelope,
    // LFO, LFO waveform, LFO targets (artifacts/G2/EXTENDED_ZUORDNUNG.md).
    for (const auto& id : {"extended-vcf-cutoff", "extended-vcf-resonance", "extended-vcf-key-follow",
                           "extended-vcf-envelope-depth", "extended-vcf-envelope-attack",
                           "extended-vcf-envelope-decay", "extended-vcf-envelope-sustain",
                           "extended-vcf-envelope-release"})
        add(id, PresentationSection::Extended, "VCF (Extended)", ControlType::Knob, false);
    add("extended-lfo-rate", PresentationSection::Extended, "LFO (Extended)", ControlType::Knob, false);
    add("extended-lfo-delay", PresentationSection::Extended, "LFO (Extended)", ControlType::Knob, false);
    add("extended-lfo-bpm-sync", PresentationSection::Extended, "LFO (Extended)", ControlType::Toggle, false);
    add("extended-lfo-retrigger", PresentationSection::Extended, "LFO (Extended)", ControlType::Toggle, false);
    for (const auto& id : {"extended-lfo-wave-saw", "extended-lfo-wave-square", "extended-lfo-wave-triangle",
                           "extended-lfo-wave-sine", "extended-lfo-wave-sample-hold", "extended-lfo-cv-offset",
                           "extended-lfo-depth-vco", "extended-lfo-depth-vcf", "extended-lfo-depth-vca"})
        add(id, PresentationSection::Extended, "LFO (Extended)", ControlType::Knob, false);
}

const std::vector<PresentationItem>& PresentationSchema::all() const { return items_; }
std::vector<PresentationItem> PresentationSchema::section(PresentationSection sectionValue) const {
    std::vector<PresentationItem> result;
    for (const auto& item : items_) if (item.section == sectionValue) result.push_back(item);
    return result;
}

std::string toString(BlockId id) {
    switch (id) {
        case BlockId::Patch: return "PATCH";
        case BlockId::Distortion: return "DISTORTION";
        case BlockId::Efx1: return "EFX1";
        case BlockId::Efx2: return "EFX2";
        case BlockId::ExtendedLfo: return "EXTENDED_LFO";
        case BlockId::ExtendedVcf: return "EXTENDED_VCF";
    }
    return "UNKNOWN";
}

} // namespace tb3::protocol
