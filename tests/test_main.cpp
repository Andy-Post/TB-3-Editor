#include "studio/core/StateStore.h"
#include "studio/diagnostics/Diagnostics.h"
#include "tb3/automation/HostParameterApi.h"
#include "tb3/diagnostics/CcTestRunner.h"
#include "tb3/diagnostics/ExtendedT4Runner.h"
#include "tb3/diagnostics/HarnessAdapters.h"
#include "tb3/diagnostics/HarnessResult.h"
#include "tb3/diagnostics/PortHoldRunner.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <tuple>

namespace {

namespace core = studio::core;
namespace midi = studio::midi;
namespace diagnostics = studio::diagnostics;

using Test = std::pair<const char*, std::function<void()>>;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const char* message) {
    if (!(actual == expected)) throw std::runtime_error(message);
}

template <typename F>
void throws(F function, const char* message) {
    try { function(); } catch (const std::exception&) { return; }
    throw std::runtime_error(message);
}

class JsonSyntaxParser {
public:
    explicit JsonSyntaxParser(std::string_view text) : text_(text) {}

    bool parse() {
        try {
            whitespace();
            value();
            whitespace();
            return position_ == text_.size();
        } catch (const std::exception&) {
            return false;
        }
    }

private:
    void whitespace() {
        while (position_ < text_.size() && (text_[position_] == ' ' || text_[position_] == '\n'
               || text_[position_] == '\r' || text_[position_] == '\t')) ++position_;
    }

    bool take(char expected) {
        whitespace();
        if (position_ >= text_.size() || text_[position_] != expected) return false;
        ++position_;
        return true;
    }

    void expect(char expected) {
        if (!take(expected)) throw std::runtime_error("invalid JSON token");
    }

    void literal(std::string_view expected) {
        if (text_.substr(position_, expected.size()) != expected) throw std::runtime_error("invalid JSON literal");
        position_ += expected.size();
    }

    void string() {
        expect('"');
        while (position_ < text_.size()) {
            const unsigned char c = static_cast<unsigned char>(text_[position_++]);
            if (c == '"') return;
            if (c < 0x20) throw std::runtime_error("control byte in JSON string");
            if (c != '\\') continue;
            if (position_ >= text_.size()) throw std::runtime_error("incomplete JSON escape");
            const char escaped = text_[position_++];
            if (std::string_view("\"\\/bfnrt").find(escaped) != std::string_view::npos) continue;
            if (escaped != 'u' || position_ + 4 > text_.size()) throw std::runtime_error("invalid JSON escape");
            for (int i = 0; i < 4; ++i) {
                const char hex = text_[position_++];
                if (!std::isxdigit(static_cast<unsigned char>(hex))) throw std::runtime_error("invalid JSON unicode escape");
            }
        }
        throw std::runtime_error("unterminated JSON string");
    }

    void number() {
        if (position_ < text_.size() && text_[position_] == '-') ++position_;
        if (position_ >= text_.size()) throw std::runtime_error("invalid JSON number");
        if (text_[position_] == '0') {
            ++position_;
        } else {
            if (!std::isdigit(static_cast<unsigned char>(text_[position_]))) throw std::runtime_error("invalid JSON number");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
        if (position_ < text_.size() && text_[position_] == '.') {
            ++position_;
            if (position_ >= text_.size() || !std::isdigit(static_cast<unsigned char>(text_[position_])))
                throw std::runtime_error("invalid JSON fraction");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
        if (position_ < text_.size() && (text_[position_] == 'e' || text_[position_] == 'E')) {
            ++position_;
            if (position_ < text_.size() && (text_[position_] == '+' || text_[position_] == '-')) ++position_;
            if (position_ >= text_.size() || !std::isdigit(static_cast<unsigned char>(text_[position_])))
                throw std::runtime_error("invalid JSON exponent");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
    }

    void array() {
        expect('[');
        if (take(']')) return;
        do { value(); } while (take(','));
        expect(']');
    }

    void object() {
        expect('{');
        if (take('}')) return;
        do {
            whitespace();
            string();
            expect(':');
            value();
        } while (take(','));
        expect('}');
    }

    void value() {
        whitespace();
        if (position_ >= text_.size()) throw std::runtime_error("missing JSON value");
        switch (text_[position_]) {
            case '{': object(); return;
            case '[': array(); return;
            case '"': string(); return;
            case 't': literal("true"); return;
            case 'f': literal("false"); return;
            case 'n': literal("null"); return;
            default: number(); return;
        }
    }

    std::string_view text_;
    std::size_t position_ {};
};

bool validJson(std::string_view text) { return JsonSyntaxParser(text).parse(); }

// C3 helpers: isolated library directories under the system temp folder.
std::filesystem::path freshDirectory(const std::string& name) {
    static int counter = 0;
    const auto path = std::filesystem::temp_directory_path()
        / ("tb3-c3-" + name + "-" + std::to_string(core::Clock::now().time_since_epoch().count()) + "-"
           + std::to_string(++counter));
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

std::string fileText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

std::set<std::string> fileNames(const std::filesystem::path& directory) {
    std::set<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) names.insert(entry.path().filename().string());
    return names;
}

// Every frame is an Identity Request or an official-block RQ1: no CC, no DT1 write.
bool onlyReadsSent(const std::vector<std::vector<std::uint8_t>>& sent, const tb3::protocol::ParameterRegistry& registry) {
    std::set<std::vector<std::uint8_t>> allowed {tb3::protocol::encodeIdentityRequest()};
    for (const auto& block : registry.blocks())
        allowed.insert(tb3::protocol::encodeRq1(tb3::protocol::defaultDeviceId, block.start, block.size));
    return std::all_of(sent.begin(), sent.end(), [&](const auto& frame) { return allowed.contains(frame); });
}

// G2 3.4: the patch file the app saved in the G2 run on 9a18101 and then refused to load.
// Verbatim copy of artifacts/G2/a1/g2test.tb3patch.
const char* const g2SavedPatchFixture = R"G2({
  "schema":1,
  "metadata":{"id":"g2test","name":"G2 Test","favorite":false,"category":"","notes":"","origin":"Created in software","createdAt":"","modifiedAt":"","tags":["g2","test"]},
  "completeness":"PARTIAL",
  "official":{"distortion-bottom":47,"distortion-drive":101,"distortion-dry-level":3,"distortion-effect-level":66,"distortion-switch":1,"distortion-tone":50,"distortion-type":6,"efx1-parameter-1":1,"efx1-parameter-10":0,"efx1-parameter-11":0,"efx1-parameter-12":0,"efx1-parameter-2":19,"efx1-parameter-3":10,"efx1-parameter-4":5,"efx1-parameter-5":11,"efx1-parameter-6":0,"efx1-parameter-7":36,"efx1-parameter-8":50,"efx1-parameter-9":0,"efx1-type":1,"efx2-parameter-1":1,"efx2-parameter-10":100,"efx2-parameter-2":1,"efx2-parameter-3":40,"efx2-parameter-4":50,"efx2-parameter-5":1,"efx2-parameter-6":13,"efx2-parameter-7":5,"efx2-parameter-8":30,"efx2-parameter-9":9,"efx2-type":8,"patch-decay":62,"patch-mixer-pink-noise":127,"patch-mixer-saw":127,"patch-mixer-sqr":127,"patch-mixer-white-noise":127,"patch-sw-pink-noise":0,"patch-sw-saw":1,"patch-sw-sqr":0,"patch-sw-white-noise":0,"patch-volume":98},
  "performance":{"cutoff":88},
  "blocks":{"PATCH":"01 7F 00 7F 00 7F 00 7F 00 00 00 00 00 00 00 00 3E 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 62","DISTORTION":"01 06 65 2F 32 42 03","EFX1":"01 00 00 01 01 03 00 0A 00 05 00 0B 00 00 02 04 03 02 00 00 00 00 00 00 00 00","EFX2":"08 00 00 01 00 01 02 08 03 02 00 01 00 0D 00 05 01 0E 00 09 06 04"}
}
)G2";

struct Rig {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    tb3::automation::HostParameterApi hostParameters {engine};
    // The whole-patch send is locked by default (G2 closing decision). The tests of the send
    // logic unlock it here; the lock itself is tested on engines that keep the default.
    bool sendUnlockedForTests { (engine.setPatchSendReleased(true), true) };

    void connectAndRead() {
        require(engine.connect("fake-in", "fake-out"), "connect failed");
        confirmIdentity();
        drainReads();
    }

    // Universal Identity Reply as recorded from a real TB-3 (family 7B 02, member 00 00).
    static std::vector<std::uint8_t> identityReply(std::uint8_t family0 = 0x7b, std::uint8_t family1 = 0x02) {
        return {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, family0, family1, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
    }

    void confirmIdentity() { transport.inject(identityReply()); }

    void drainReads() {
        int guard = 0;
        while (auto pending = engine.pendingRequest()) {
            require(++guard < 30, "read queue did not drain");
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
    }

    void verifyBlock(tb3::protocol::BlockId id, const std::string& parameterId, int value) {
        engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
        const auto pending = engine.pendingRequest();
        require(pending.has_value(), "verify read missing");
        checkEqual(pending->block, std::optional(id), "wrong verify block");
        const auto& block = engine.registry().block(id);
        std::vector<std::uint8_t> data(block.size, 0);
        const auto& parameter = engine.registry().byId(parameterId);
        const auto encoded = parameter.encodeValue(value);
        const auto offset = parameter.address->linear() - block.start.linear();
        std::copy(encoded.begin(), encoded.end(), data.begin() + offset);
        transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, block.start, data));
    }
};

// Minimal transport whose callbacks a test can fire from any thread, the way a
// native MIDI driver does, independent of the transport's own open state.
class CallbackTransport final : public midi::IMidiTransport {
public:
    [[nodiscard]] std::vector<midi::MidiPort> enumeratePorts() const override { return {}; }
    bool open(const std::string&, const std::string&) override { open_ = true; return true; }
    void close() override { open_ = false; }
    [[nodiscard]] bool isOpen() const override { return open_; }
    bool send(std::span<const std::uint8_t> message) override {
        sent.emplace_back(message.begin(), message.end());
        return open_;
    }
    void setMessageHandler(MessageHandler handler) override { messageHandler = std::move(handler); }
    void setDisconnectHandler(DisconnectHandler handler) override { disconnectHandler = std::move(handler); }
    [[nodiscard]] std::size_t discardedOnLastClose() const override { return discardOnClose; }

    std::size_t discardOnClose { 0 };
    MessageHandler messageHandler;
    DisconnectHandler disconnectHandler;
    std::vector<Bytes> sent;

private:
    bool open_ { false };
};

class FakeCcTestIo final : public tb3::diagnostics::ICcTestIo {
public:
    bool open(const std::string& outputPort, std::span<const std::string> inputPorts) override {
        ++openCount;
        openedOutput = outputPort;
        openedInputs.assign(inputPorts.begin(), inputPorts.end());
        return openSucceeds;
    }

    void close() override { ++closeCount; }

    bool send(std::span<const std::uint8_t> bytes) override {
        sent.emplace_back(bytes.begin(), bytes.end());
        const auto now = core::Clock::now();
        for (const auto& port : echoPorts)
            capturedMessages.push_back({port, now, midi::IMidiTransport::Bytes(bytes.begin(), bytes.end())});
        if (addUnrelatedTraffic && sent.size() == 1 && openedInputs.size() >= 2) {
            capturedMessages.push_back({openedInputs[1], now, {0xf8}});
            capturedMessages.push_back({openedInputs[1], now, {0xfa}});
            capturedMessages.push_back({openedInputs[1], now, {0x91, 37, 64}});
            capturedMessages.push_back({openedInputs[1], now, {0xb1, 7, 99}});
        }
        return sendSucceeds;
    }

    void wait(std::chrono::milliseconds duration) override { waited += duration; }

    std::vector<tb3::diagnostics::CapturedMidiMessage> captured() const override {
        return capturedMessages;
    }

    std::optional<std::uint8_t> readValidatedInitial(std::uint8_t, std::uint8_t) override {
        return readableInitial;
    }

    bool openSucceeds { true };
    bool sendSucceeds { true };
    bool addUnrelatedTraffic { false };
    int openCount {};
    int closeCount {};
    std::string openedOutput;
    std::vector<std::string> openedInputs;
    std::set<std::string> echoPorts;
    std::optional<std::uint8_t> readableInitial;
    std::chrono::milliseconds waited {};
    std::vector<midi::IMidiTransport::Bytes> sent;
    std::vector<tb3::diagnostics::CapturedMidiMessage> capturedMessages;
};

class FakeExtendedT4Io final : public tb3::diagnostics::IExtendedT4Io {
public:
    using Bytes = midi::IMidiTransport::Bytes;

    void clearInput() override { ++clearCount; }

    bool send(std::span<const std::uint8_t> bytes) override {
        sent.emplace_back(bytes.begin(), bytes.end());
        return sendSucceeds;
    }

    std::optional<Bytes> waitForSysEx(std::chrono::milliseconds) override {
        if (responses.empty()) return std::nullopt;
        auto response = responses.front();
        responses.erase(responses.begin());
        return response;
    }

    bool persistBaseline(const tb3::diagnostics::ExtendedT4Baseline& value) override {
        baseline = value;
        return persistSucceeds;
    }

    bool sendSucceeds { true };
    bool persistSucceeds { true };
    int clearCount {};
    std::vector<Bytes> sent;
    std::vector<Bytes> responses;
    std::optional<tb3::diagnostics::ExtendedT4Baseline> baseline;
};

class FakePortHoldIo final : public tb3::diagnostics::IPortHoldIo {
public:
    tb3::diagnostics::PortOpenResult openInput(const std::string& port) override {
        ++inputOpenCount;
        inputResult.requested = port;
        return inputResult;
    }

    tb3::diagnostics::PortOpenResult openOutput(const std::string& port) override {
        ++outputOpenCount;
        outputResult.requested = port;
        return outputResult;
    }

    bool send(std::span<const std::uint8_t> bytes) override {
        sent.emplace_back(bytes.begin(), bytes.end());
        return sendSucceeds;
    }

    std::optional<Bytes> waitForIdentity(std::chrono::milliseconds timeout) override {
        identityWait = timeout;
        return identityReply;
    }

    void wait(std::chrono::milliseconds duration) override { held += duration; }
    void close() override { ++closeCount; }

    tb3::diagnostics::PortOpenResult inputResult {tb3::diagnostics::PortOpenStatus::Opened};
    tb3::diagnostics::PortOpenResult outputResult {tb3::diagnostics::PortOpenStatus::Opened};
    bool sendSucceeds { true };
    std::optional<Bytes> identityReply;
    int inputOpenCount {};
    int outputOpenCount {};
    int closeCount {};
    std::chrono::milliseconds held {};
    std::chrono::milliseconds identityWait {};
    std::vector<Bytes> sent;
};

tb3::library::Patch fourBlockPatch(const tb3::protocol::ParameterRegistry& registry) {
    tb3::library::Patch patch;
    patch.metadata.id = "all";
    patch.metadata.name = "All blocks";
    for (const auto& block : registry.blocks()) {
        if (block.protocol != core::ProtocolClass::Official) continue;
        patch.deviceData.rawBlocks[block.id] = std::vector<std::uint8_t>(block.size, 0);
        patch.deviceData.includedBlocks.insert(block.id);
    }
    return patch;
}

// A formally valid Distortion block whose drive field holds raw 127 (max is lower).
std::vector<std::uint8_t> invalidDriveBlock(const tb3::protocol::ParameterRegistry& registry) {
    const auto& block = registry.block(tb3::protocol::BlockId::Distortion);
    const auto& drive = registry.byId("distortion-drive");
    std::vector<std::uint8_t> data(block.size, 0);
    const auto offset = drive.address->linear() - block.start.linear();
    if (drive.byteLength() == 1) {
        data[offset] = 127;
    } else {
        data[offset + drive.byteLength() - 2] = 0x07;
        data[offset + drive.byteLength() - 1] = 0x0f;
    }
    return data;
}

std::vector<Test> tests() {
    using namespace tb3;
    return {
        {"host parameter enumeration is deterministic, stable and canonical", [] {
            Rig first;
            Rig second;
            const auto& a = first.hostParameters.parameters();
            const auto& b = second.hostParameters.parameters();
            require(!a.empty(), "host parameter enumeration is empty");
            checkEqual(a.size(), b.size(), "host parameter enumeration changed between instances");
            std::set<std::string> ids;
            for (std::size_t i = 0; i < a.size(); ++i) {
                checkEqual(a[i].id, b[i].id, "host parameter order is not deterministic");
                checkEqual(a[i].logicalId, b[i].logicalId, "host mapping is not deterministic");
                require(ids.insert(a[i].id).second, "host parameter ID is not unique");
                checkEqual(a[i].id, std::string("tb3.") + a[i].logicalId, "stable host ID changed");
                const auto& canonical = first.engine.registry().byId(a[i].logicalId);
                checkEqual(canonical.protocol, core::ProtocolClass::Official,
                           "reverse-engineered parameter was exposed to the host");
                checkEqual(a[i].name, canonical.technicalName, "host name was not derived from registry");
                require(first.engine.canUserSet(a[i].logicalId), "non-writable parameter was exposed");
            }
            require(!ids.contains("tb3.modulation") && !ids.contains("tb3.expression"),
                    "unconfirmed CC output was exposed for automation");
        }},
        {"Extended capability gate distinguishes hidden experimental and verified", [] {
            using core::CapabilityPresentation;
            using core::CapabilityStatus;
            using core::ProtocolClass;
            checkEqual(core::capabilityPresentation(ProtocolClass::Official, CapabilityStatus::Untested, false),
                       CapabilityPresentation::Normal, "official protocol was gated as Extended");
            checkEqual(core::capabilityPresentation(ProtocolClass::ReExperimental,
                                                    CapabilityStatus::Experimental, false),
                       CapabilityPresentation::Hidden, "disabled Extended parameter was visible");
            checkEqual(core::capabilityPresentation(ProtocolClass::ReExperimental,
                                                    CapabilityStatus::Experimental, true),
                       CapabilityPresentation::Experimental, "experimental Extended parameter was hidden");
            checkEqual(core::capabilityPresentation(ProtocolClass::ReExperimental,
                                                    CapabilityStatus::Untested, true),
                       CapabilityPresentation::Hidden, "untested Extended parameter was rendered");
            checkEqual(core::capabilityPresentation(ProtocolClass::ReVerified,
                                                    CapabilityStatus::Available, true),
                       CapabilityPresentation::Normal, "verified Extended parameter was not normal");
            checkEqual(core::capabilityPresentation(ProtocolClass::ReVerified,
                                                    CapabilityStatus::Unavailable, true),
                       CapabilityPresentation::Hidden, "unavailable Extended parameter was rendered");
        }},
        {"Dope Robot LFO and VCF evidence uses the canonical Roland codec and stays RE-only", [] {
            protocol::ParameterRegistry registry;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = registry.block(protocol::BlockId::ExtendedVcf);
            checkEqual(lfo.start, protocol::Address({{0x10, 0x00, 0x00, 0x00}}), "LFO RE address changed");
            checkEqual(lfo.size, std::uint32_t(0x0d), "LFO RE size changed");
            checkEqual(vcf.start, protocol::Address({{0x10, 0x00, 0x0a, 0x00}}), "VCF RE address changed");
            checkEqual(vcf.size, std::uint32_t(0x0b), "VCF RE size changed");
            checkEqual(lfo.protocol, core::ProtocolClass::ReVerified, "verified LFO was promoted to official");
            checkEqual(vcf.protocol, core::ProtocolClass::ReVerified, "verified VCF was promoted to official");
            require(lfo.source.find("Dope Robot") != std::string::npos
                    && lfo.source.find("Unofficial") != std::string::npos,
                    "RE provenance is absent or presented as official");
            checkEqual(registry.presentation(lfo, false), core::CapabilityPresentation::Hidden,
                       "disabled Extended Layer exposed LFO");
            checkEqual(registry.presentation(lfo, true), core::CapabilityPresentation::Normal,
                       "hardware-verified LFO was not normally visible after opt-in");
            checkEqual(registry.byId("extended-lfo-retrigger").storedEndpoint->write,
                       core::CapabilityStatus::Available,
                       "verified Retrigger write/restore evidence was not recorded");
            checkEqual(registry.byId("extended-vcf-cutoff").storedEndpoint->write,
                       core::CapabilityStatus::Untested,
                       "VCF write capability was invented from read evidence");

            const midi::IMidiTransport::Bytes publishedLfo {
                0xf0,0x41,0x10,0x00,0x00,0x7b,0x11,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x0d,0x63,0xf7};
            const midi::IMidiTransport::Bytes publishedVcf {
                0xf0,0x41,0x10,0x00,0x00,0x7b,0x11,0x10,0x00,0x0a,0x00,0x00,0x00,0x00,0x0b,0x5b,0xf7};
            checkEqual(protocol::encodeRq1(protocol::defaultDeviceId, lfo.start, lfo.size), publishedLfo,
                       "canonical codec does not reproduce the published LFO RQ1");
            checkEqual(protocol::encodeRq1(protocol::defaultDeviceId, vcf.start, vcf.size), publishedVcf,
                       "canonical codec does not reproduce the published VCF RQ1");
            checkEqual(registry.byId("extended-lfo-retrigger").write, protocol::WriteCapability::Dt1,
                       "the one approved write candidate is not represented");
            checkEqual(registry.byId("extended-lfo-rate").write, protocol::WriteCapability::Unsupported,
                       "an unapproved LFO write was enabled");
            checkEqual(registry.byId("extended-vcf-cutoff").write, protocol::WriteCapability::Unsupported,
                       "a VCF write was enabled");

            const auto extendedItems = protocol::PresentationSchema().section(
                protocol::PresentationSection::Extended);
            require(std::any_of(extendedItems.begin(), extendedItems.end(), [](const auto& item) {
                        return item.group == "LFO (Extended)";
                    }), "verified LFO group was not labelled Extended");
            require(std::any_of(extendedItems.begin(), extendedItems.end(), [](const auto& item) {
                        return item.group == "VCF (Extended)";
                    }), "verified VCF group was not labelled Extended");
            require(std::none_of(extendedItems.begin(), extendedItems.end(), [](const auto& item) {
                        return item.group.find("Experimental") != std::string::npos;
                    }), "verified Extended group was labelled Experimental");
        }},
        {"T4 read-only runner validates exact LFO and VCF blocks without writing", [] {
            protocol::ParameterRegistry registry;
            FakeExtendedT4Io io;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = registry.block(protocol::BlockId::ExtendedVcf);
            midi::IMidiTransport::Bytes lfoPayload(lfo.size, 0);
            midi::IMidiTransport::Bytes vcfPayload(vcf.size, 0);
            io.responses = {
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, lfoPayload),
                protocol::encodeDt1(protocol::defaultDeviceId, vcf.start, vcfPayload)};

            const auto result = tb3::diagnostics::runExtendedT4({}, io, registry);
            checkEqual(result.status, tb3::diagnostics::ResultStatus::Pass, "read-only T4 did not pass");
            checkEqual(result.steps.size(), std::size_t(2), "read-only T4 added a write step");
            checkEqual(io.sent.size(), std::size_t(2), "read-only T4 sent more than two RQ1 messages");
            checkEqual(io.sent[0], protocol::encodeRq1(protocol::defaultDeviceId, lfo.start, lfo.size),
                       "read-only T4 did not use RolandCodec for LFO RQ1");
            checkEqual(io.sent[1], protocol::encodeRq1(protocol::defaultDeviceId, vcf.start, vcf.size),
                       "read-only T4 did not use RolandCodec for VCF RQ1");
            require(!result.testWriteSent && !result.restoreWriteSent && !io.baseline,
                    "read-only T4 performed or prepared a hardware write");
        }},
        {"T4 runner rejects wrong RE response address length and semantics before any write", [] {
            protocol::ParameterRegistry registry;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);

            FakeExtendedT4Io wrongAddress;
            wrongAddress.responses = {protocol::encodeDt1(protocol::defaultDeviceId,
                protocol::Address{{0x10,0x00,0x00,0x01}}, midi::IMidiTransport::Bytes(12, 0))};
            tb3::diagnostics::ExtendedT4Config config;
            config.allowWrite = true;
            const auto addressResult = tb3::diagnostics::runExtendedT4(config, wrongAddress, registry);
            checkEqual(addressResult.status, tb3::diagnostics::ResultStatus::Fail,
                       "wrong LFO response address passed");
            checkEqual(wrongAddress.sent.size(), std::size_t(1), "wrong address did not stop after first RQ1");
            require(!addressResult.testWriteSent, "wrong address reached the write phase");

            FakeExtendedT4Io wrongLength;
            wrongLength.responses = {protocol::encodeDt1(protocol::defaultDeviceId, lfo.start,
                                                          midi::IMidiTransport::Bytes(12, 0))};
            const auto lengthResult = tb3::diagnostics::runExtendedT4(config, wrongLength, registry);
            checkEqual(lengthResult.status, tb3::diagnostics::ResultStatus::Fail,
                       "wrong LFO payload length passed");
            require(!lengthResult.testWriteSent, "wrong length reached the write phase");

            FakeExtendedT4Io wrongSemantics;
            midi::IMidiTransport::Bytes invalid(lfo.size, 0);
            invalid[0x0c] = 2;
            wrongSemantics.responses = {protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, invalid)};
            const auto semanticResult = tb3::diagnostics::runExtendedT4(config, wrongSemantics, registry);
            checkEqual(semanticResult.status, tb3::diagnostics::ResultStatus::Fail,
                       "out-of-range LFO Retrigger passed");
            require(!semanticResult.testWriteSent, "invalid semantics reached the write phase");
        }},
        {"T4 reversible runner persists baseline then toggles and exactly restores LFO Retrigger", [] {
            protocol::ParameterRegistry registry;
            FakeExtendedT4Io io;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = registry.block(protocol::BlockId::ExtendedVcf);
            midi::IMidiTransport::Bytes baseline(lfo.size, 0);
            baseline[0] = 44;
            baseline[0x0b] = 1;
            baseline[0x0c] = 0;
            auto changed = baseline;
            changed[0x0c] = 1;
            midi::IMidiTransport::Bytes vcfPayload(vcf.size, 0);
            io.responses = {
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, baseline),
                protocol::encodeDt1(protocol::defaultDeviceId, vcf.start, vcfPayload),
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, changed),
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, baseline)};

            tb3::diagnostics::ExtendedT4Config config;
            config.allowWrite = true;
            const auto result = tb3::diagnostics::runExtendedT4(config, io, registry);
            checkEqual(result.status, tb3::diagnostics::ResultStatus::Pass, "safe T4 roundtrip did not pass");
            require(result.testWriteSent && result.restoreWriteSent && result.restoreConfirmed,
                    "safe T4 roundtrip did not confirm test and restore");
            require(io.baseline.has_value(), "full LFO baseline was not persisted before the write");
            checkEqual(io.baseline->payload, baseline, "persisted LFO baseline changed");
            checkEqual(io.baseline->originalRetrigger, std::uint8_t(0), "original retrigger was not preserved");
            checkEqual(io.sent.size(), std::size_t(6), "T4 sent an unexpected number of messages");
            const auto& retrigger = registry.byId("extended-lfo-retrigger");
            checkEqual(io.sent[2], protocol::encodeDt1(protocol::defaultDeviceId, *retrigger.address,
                                                       std::array<std::uint8_t,1>{1}),
                       "test write was not the single approved toggle");
            checkEqual(io.sent[4], protocol::encodeDt1(protocol::defaultDeviceId, *retrigger.address,
                                                       std::array<std::uint8_t,1>{0}),
                       "restore write was not the original single value");
        }},
        {"T4 runner stops without restore write on an unexpected second-byte change", [] {
            protocol::ParameterRegistry registry;
            FakeExtendedT4Io io;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = registry.block(protocol::BlockId::ExtendedVcf);
            midi::IMidiTransport::Bytes baseline(lfo.size, 0);
            auto unsafe = baseline;
            unsafe[0] = 1;
            unsafe[0x0c] = 1;
            io.responses = {
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, baseline),
                protocol::encodeDt1(protocol::defaultDeviceId, vcf.start,
                                    midi::IMidiTransport::Bytes(vcf.size, 0)),
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, unsafe)};
            tb3::diagnostics::ExtendedT4Config config;
            config.allowWrite = true;
            const auto result = tb3::diagnostics::runExtendedT4(config, io, registry);
            checkEqual(result.status, tb3::diagnostics::ResultStatus::Fail, "unsafe second-byte change passed");
            require(result.testWriteSent && !result.restoreWriteSent && !result.restoreConfirmed,
                    "runner issued a further write after an unexpected response");
            checkEqual(io.sent.size(), std::size_t(4), "runner did not stop immediately after unsafe verification");
        }},
        {"T4 runner refuses the test write when baseline persistence fails", [] {
            protocol::ParameterRegistry registry;
            FakeExtendedT4Io io;
            io.persistSucceeds = false;
            const auto& lfo = registry.block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = registry.block(protocol::BlockId::ExtendedVcf);
            io.responses = {
                protocol::encodeDt1(protocol::defaultDeviceId, lfo.start,
                                    midi::IMidiTransport::Bytes(lfo.size, 0)),
                protocol::encodeDt1(protocol::defaultDeviceId, vcf.start,
                                    midi::IMidiTransport::Bytes(vcf.size, 0))};
            tb3::diagnostics::ExtendedT4Config config;
            config.allowWrite = true;
            const auto result = tb3::diagnostics::runExtendedT4(config, io, registry);
            checkEqual(result.status, tb3::diagnostics::ResultStatus::Error, "failed backup was not fatal");
            require(!result.testWriteSent && !result.restoreWriteSent, "failed backup allowed a write");
            checkEqual(io.sent.size(), std::size_t(2), "failed backup did not stop before the test write");
        }},
        {"Extended Layer defaults off and opt-in performs no automatic hardware action", [] {
            Rig rig;
            require(!rig.engine.extendedLayerEnabled(), "Extended Layer did not default to off");
            const auto hostCount = rig.hostParameters.parameters().size();
            rig.engine.setExtendedLayerEnabled(true);
            require(rig.engine.extendedLayerEnabled(), "Extended Layer opt-in was not retained");
            require(rig.transport.sent().empty(), "Extended opt-in sent MIDI while disconnected");
            require(rig.engine.canUserSet("extended-lfo-retrigger"),
                    "hardware-verified Retrigger write remained blocked after explicit opt-in");
            require(!rig.engine.canUserSet("extended-lfo-rate")
                        && !rig.engine.canUserSet("extended-vcf-cutoff"),
                    "read-only Extended parameters became writable after opt-in");
            checkEqual(rig.hostParameters.parameters().size(), hostCount,
                       "runtime Extended opt-in changed the stable host surface");

            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.drainReads();
            checkEqual(rig.transport.readRequestCount(), std::size_t(5),
                       "Extended opt-in added an automatic RE read to identity plus four official reads");
            checkEqual(rig.transport.writeCount(), std::size_t(0),
                       "Extended opt-in or initial sync performed a hardware write");
            rig.engine.setExtendedLayerEnabled(false);
            require(!rig.engine.extendedLayerEnabled(), "Extended Layer could not be disabled");
        }},
        {"Extended OFF blocks RE writes reads decoding and state mutation", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();

            require(!rig.engine.canUserSet("extended-lfo-retrigger"),
                    "Extended OFF exposed the verified RE write");
            require(!rig.engine.userSet("extended-lfo-retrigger", 1),
                    "Extended OFF accepted the verified RE write");
            checkEqual(rig.transport.writeCount(), std::size_t(0),
                       "Extended OFF emitted a DT1 write");

            rig.engine.readBlock(protocol::BlockId::ExtendedLfo);
            checkEqual(rig.transport.readRequestCount(), std::size_t(0),
                       "Extended OFF emitted an RE RQ1 read");

            const auto& lfo = rig.engine.registry().block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = rig.engine.registry().block(protocol::BlockId::ExtendedVcf);
            const midi::IMidiTransport::Bytes lfoPayload(lfo.size, 0);
            const midi::IMidiTransport::Bytes vcfPayload(vcf.size, 0);
            const auto lfoFrame = protocol::encodeDt1(protocol::defaultDeviceId, lfo.start, lfoPayload);
            const auto vcfFrame = protocol::encodeDt1(protocol::defaultDeviceId, vcf.start, vcfPayload);

            const auto rejected = protocol::decodeDt1(lfoFrame, protocol::defaultDeviceId,
                                                       rig.engine.registry(), false);
            checkEqual(rejected.error, protocol::DecodeError::AddressRange,
                       "codec accepted an RE DT1 while Extended was disabled");
            const auto accepted = protocol::decodeDt1(lfoFrame, protocol::defaultDeviceId,
                                                       rig.engine.registry(), true);
            checkEqual(accepted.error, protocol::DecodeError::None,
                       "codec rejected the same RE DT1 after Extended opt-in");

            rig.transport.inject(lfoFrame);
            rig.transport.inject(vcfFrame);
            checkEqual(rig.state.get("extended-lfo-rate").confidence, core::Confidence::Unknown,
                       "Extended OFF applied an incoming LFO DT1");
            checkEqual(rig.state.get("extended-vcf-cutoff").confidence, core::Confidence::Unknown,
                       "Extended OFF applied an incoming VCF DT1");
            require(!rig.state.get("extended-lfo-rate").workingValue
                        && !rig.state.get("extended-vcf-cutoff").workingValue,
                    "Extended OFF changed RE state from an incoming DT1");
        }},
        {"sync summary ignores hidden RE parameters while Extended is off", [] {
            Rig rig;
            rig.connectAndRead();
            // C2/F06: only OBSERVED readable values may yield "Synchron", so the
            // official fixture values are device observations, not preset values.
            for (const auto& parameter : rig.engine.registry().all()) {
                if (parameter.protocol == core::ProtocolClass::Official)
                    rig.state.observe(parameter.id, parameter.rawMin, core::ValueProvenance::DeviceDt1,
                                      core::ObservationScope::Stored);
            }
            rig.state.setFromPreset("extended-lfo-retrigger", 0);
            rig.state.observe("extended-lfo-retrigger", 1, core::ValueProvenance::DeviceDt1,
                              core::ObservationScope::Stored);
            require(rig.state.hasConflict(), "hidden RE conflict fixture was not established");
            checkEqual(rig.engine.syncSummary(), std::string("Synchron"),
                       "hidden RE state degraded the global sync status");
        }},
        {"manual Extended read requests exactly LFO then VCF without writes", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            rig.engine.setExtendedLayerEnabled(true);
            require(rig.transport.sent().empty(), "Extended opt-in started an automatic read");

            const auto& lfo = rig.engine.registry().block(protocol::BlockId::ExtendedLfo);
            const auto& vcf = rig.engine.registry().block(protocol::BlockId::ExtendedVcf);
            rig.engine.readBlock(protocol::BlockId::ExtendedLfo);
            rig.engine.readBlock(protocol::BlockId::ExtendedVcf);
            checkEqual(rig.transport.sent().size(), std::size_t(1),
                       "manual Extended read did not serialize its two requests");
            checkEqual(rig.transport.sent()[0],
                       protocol::encodeRq1(protocol::defaultDeviceId, lfo.start, lfo.size),
                       "manual Extended read did not request the LFO block first");

            rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, lfo.start,
                                                      midi::IMidiTransport::Bytes(lfo.size, 0)));
            checkEqual(rig.transport.sent().size(), std::size_t(2),
                       "manual Extended read did not continue with VCF");
            checkEqual(rig.transport.sent()[1],
                       protocol::encodeRq1(protocol::defaultDeviceId, vcf.start, vcf.size),
                       "manual Extended read requested the wrong second block");
            rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, vcf.start,
                                                      midi::IMidiTransport::Bytes(vcf.size, 0)));
            checkEqual(rig.transport.writeCount(), std::size_t(0),
                       "manual Extended read performed a write");
            checkEqual(rig.transport.readRequestCount(), std::size_t(2),
                       "manual Extended read sent an unexpected request");
            checkEqual(rig.state.get("extended-lfo-rate").confidence, core::Confidence::Observed,
                       "manual LFO read did not use the canonical state path");
            checkEqual(rig.state.get("extended-vcf-cutoff").confidence, core::Confidence::Observed,
                       "manual VCF read did not use the canonical state path");
        }},
        {"host normalization uses canonical non-uniform ranges and roundtrips", [] {
            Rig rig;
            auto& api = rig.hostParameters;
            const auto* toggle = api.find("tb3.patch-sw-saw");
            const auto* type = api.find("tb3.distortion-type");
            const auto* drive = api.find("tb3.distortion-drive");
            const auto* slot = api.find("tb3.efx1-parameter-1");
            require(toggle && type && drive && slot, "representative host metadata missing");
            checkEqual(toggle->maximum, 1, "toggle range was flattened");
            checkEqual(type->maximum, 24, "type range was flattened");
            checkEqual(drive->maximum, 120, "drive range was flattened");
            checkEqual(slot->maximum, 255, "nibble range was flattened");

            for (const auto& parameter : api.parameters()) {
                checkEqual(api.denormalize(parameter.id, 0.0), std::optional(parameter.minimum),
                           "normalized minimum is wrong");
                checkEqual(api.denormalize(parameter.id, 1.0), std::optional(parameter.maximum),
                           "normalized maximum is wrong");
                for (int value = parameter.minimum; value <= parameter.maximum; ++value) {
                    const auto normalized = api.normalize(parameter.id, value);
                    require(normalized.has_value(), "canonical value did not normalize");
                    checkEqual(api.denormalize(parameter.id, *normalized), std::optional(value),
                               "normalization roundtrip lost a value");
                }
            }
            require(!api.denormalize("tb3.missing", 0.5), "invalid ID was normalized");
            require(!api.denormalize("tb3.cutoff", -0.01), "negative host value was accepted");
            require(!api.denormalize("tb3.cutoff", 1.01), "host value above one was accepted");
            require(!api.denormalize("tb3.cutoff", std::numeric_limits<double>::quiet_NaN()),
                    "NaN host value was accepted");
            checkEqual(api.setRaw("tb3.cutoff", 128), automation::HostParameterResult::InvalidValue,
                       "out-of-range raw host value was accepted");
            checkEqual(api.setRaw("tb3.missing", 1), automation::HostParameterResult::InvalidId,
                       "invalid host ID was accepted");
        }},
        {"processed host automation uses the existing write and state path", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            const auto start = std::chrono::steady_clock::time_point {};
            checkEqual(rig.hostParameters.setRaw("tb3.cutoff", 100, start),
                       automation::HostParameterResult::Queued, "host value was not queued");
            checkEqual(rig.hostParameters.tick(start + std::chrono::milliseconds(24)), std::size_t(0),
                       "host value bypassed coalescing window");
            checkEqual(rig.hostParameters.tick(start + std::chrono::milliseconds(25)), std::size_t(1),
                       "host value was not processed");
            checkEqual(rig.transport.sent().back(), midi::IMidiTransport::Bytes({0xb1, 74, 100}),
                       "host automation bypassed canonical CC encoding");
            const auto state = rig.state.get("cutoff");
            checkEqual(state.workingValue, std::optional(100), "host value did not reach canonical state");
            checkEqual(state.source, core::ValueSource::Host, "host source was lost");
            checkEqual(state.confidence, core::Confidence::Written, "successful host write is not WRITTEN");
            checkEqual(state.provenance, core::ValueProvenance::Host, "host provenance was lost");
        }},
        {"host automation coalesces bursts per parameter and retains final values", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            const auto start = std::chrono::steady_clock::time_point {};
            for (int value = 1; value <= 100; ++value)
                rig.hostParameters.setRaw("tb3.cutoff", value, start + std::chrono::milliseconds(value));
            rig.hostParameters.setRaw("tb3.resonance", 17, start + std::chrono::milliseconds(50));
            rig.hostParameters.setRaw("tb3.resonance", 91, start + std::chrono::milliseconds(100));
            checkEqual(rig.hostParameters.pendingCount(), std::size_t(2),
                       "per-parameter pending map is not bounded");
            checkEqual(rig.hostParameters.tick(start + std::chrono::milliseconds(124)), std::size_t(0),
                       "burst flushed before the final deadline");
            checkEqual(rig.hostParameters.tick(start + std::chrono::milliseconds(125)), std::size_t(2),
                       "final values were not flushed independently");
            checkEqual(rig.transport.writeCount(), std::size_t(2), "burst was not reduced to two writes");
            checkEqual(rig.state.get("cutoff").workingValue, std::optional(100), "final Cutoff value was lost");
            checkEqual(rig.state.get("resonance").workingValue, std::optional(91),
                       "final Resonance value was lost");
            checkEqual(rig.hostParameters.pendingCount(), std::size_t(0), "flushed values remained pending");
        }},
        {"host pending storage is bounded by the enumerated parameter set", [] {
            Rig rig;
            rig.connectAndRead();
            const auto start = std::chrono::steady_clock::time_point {};
            for (int i = 0; i < 10000; ++i)
                rig.hostParameters.setRaw("tb3.cutoff", i % 128, start);
            checkEqual(rig.hostParameters.pendingCount(), std::size_t(1),
                       "same-parameter burst grew the pending queue");
            for (const auto& parameter : rig.hostParameters.parameters())
                rig.hostParameters.setRaw(parameter.id, parameter.minimum, start);
            require(rig.hostParameters.pendingCount() <= rig.hostParameters.parameters().size(),
                    "pending host changes can grow beyond one entry per parameter");
        }},
        {"disconnect and reconnect discard coalesced host values without replay", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            const auto start = std::chrono::steady_clock::time_point {};
            rig.hostParameters.setRaw("tb3.cutoff", 77, start);
            require(rig.hostParameters.pendingCount() == 1, "host value was not pending before disconnect");
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "reconnect failed");
            rig.drainReads();
            rig.transport.clearSent();
            checkEqual(rig.hostParameters.tick(start + std::chrono::seconds(1)), std::size_t(0),
                       "stale host value was processed after reconnect");
            checkEqual(rig.hostParameters.pendingCount(), std::size_t(0),
                       "stale host value survived connection generation change");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "stale host value replayed after reconnect");
        }},
        {"disconnected host input stays local and is never promoted to written", [] {
            Rig rig;
            checkEqual(rig.hostParameters.setRaw("tb3.cutoff", 66),
                       automation::HostParameterResult::StoredLocally, "offline host value was not stored locally");
            const auto local = rig.state.get("cutoff");
            checkEqual(local.workingValue, std::optional(66), "offline host value was lost");
            checkEqual(local.source, core::ValueSource::Host, "offline host source was lost");
            checkEqual(local.confidence, core::Confidence::Assumed, "offline host value claimed WRITTEN");
            checkEqual(local.provenance, core::ValueProvenance::Host, "offline host provenance was lost");
            require(local.pending, "offline host value was not pending in canonical state");
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "offline host value auto-replayed on connect");
        }},
        {"automation marker lifecycle is driven by the same host API", [] {
            Rig rig;
            constexpr std::string_view id {"tb3.cutoff"};
            require(!rig.hostParameters.isAutomationActive(id), "automation marker started active");
            require(rig.hostParameters.beginAutomation(id), "test host could not start automation");
            require(rig.hostParameters.isAutomationActive(id), "automation marker did not activate");
            require(rig.hostParameters.isLogicalParameterAutomated("cutoff"),
                    "control-facing automation state did not activate");
            checkEqual(rig.hostParameters.setNormalized(id, 0.75),
                       automation::HostParameterResult::StoredLocally,
                       "test host did not use host parameter API");
            checkEqual(rig.state.get("cutoff").source, core::ValueSource::Host,
                       "test-host value bypassed canonical host state path");
            require(rig.hostParameters.endAutomation(id), "test host could not end automation");
            require(!rig.hostParameters.isAutomationActive(id)
                    && !rig.hostParameters.isLogicalParameterAutomated("cutoff"),
                    "automation marker did not clear");
        }},
        {"checksum matches documented DT1", [] {
            const std::vector<std::uint8_t> bytes {0x00,0x20,0x10,0x01,0x03};
            checkEqual(protocol::rolandChecksum(bytes), std::uint8_t(0x4c), "DT1 checksum mismatch");
        }},
        {"checksum matches documented RQ1", [] {
            const std::vector<std::uint8_t> bytes {0x00,0x20,0x20,0x00,0x00,0x00,0x00,0x1a};
            checkEqual(protocol::rolandChecksum(bytes), std::uint8_t(0x26), "RQ1 checksum mismatch");
        }},
        {"codec matches documented frames", [] {
            protocol::ParameterRegistry registry;
            const auto& type = registry.byId("distortion-type");
            const auto dt1 = protocol::encodeDt1(0x10, *type.address, type.encodeValue(3));
            checkEqual(protocol::hex(dt1), std::string("F0 41 10 00 00 7B 12 00 20 10 01 03 4C F7"), "DT1 bytes mismatch");
            const auto& efx1 = registry.block(protocol::BlockId::Efx1);
            checkEqual(protocol::hex(protocol::encodeRq1(0x10, efx1.start, efx1.size)),
                  std::string("F0 41 10 00 00 7B 11 00 20 20 00 00 00 00 1A 26 F7"), "RQ1 bytes mismatch");
        }},
        {"real identity reply is recognized without inventing firmware", [] {
            const std::vector<std::uint8_t> frame {
                0xf0,0x7e,0x10,0x06,0x02,0x41,0x7b,0x02,0x00,0x00,0x00,0x03,0x01,0x00,0xf7};
            const auto identity = protocol::decodeIdentityReply(frame);
            require(identity.has_value(), "real identity reply not decoded");
            require(identity->isTb3, "real identity reply not recognized as TB-3");
            checkEqual(identity->deviceName, std::string("Roland TB-3"), "wrong identity name");
            checkEqual(identity->deviceId, std::uint8_t(0x10), "wrong identity device id");
            checkEqual(identity->familyCode, std::array<std::uint8_t, 2>{0x7b, 0x02}, "wrong family code");
            checkEqual(identity->familyMemberCode, std::array<std::uint8_t, 2>{0x00, 0x00}, "wrong family member");
            require(!identity->firmware, "firmware invented from unvalidated revision bytes");
        }},
        {"port hold reports input and output open failures independently", [] {
            FakePortHoldIo io;
            io.inputResult.status = tb3::diagnostics::PortOpenStatus::OpenFailed;
            io.outputResult.status = tb3::diagnostics::PortOpenStatus::NotFound;
            tb3::diagnostics::PortHoldConfig config {"TB-3", "TB-3", std::chrono::seconds(30), true};
            const auto result = tb3::diagnostics::runPortHold(config, io);
            checkEqual(result.input.status, tb3::diagnostics::PortOpenStatus::OpenFailed,
                       "input open failure was lost");
            checkEqual(result.output.status, tb3::diagnostics::PortOpenStatus::NotFound,
                       "output not-found result was lost");
            checkEqual(io.inputOpenCount, 1, "input was not attempted exactly once");
            checkEqual(io.outputOpenCount, 1, "output was not attempted independently");
            require(io.sent.empty(), "identity was sent without both ports open");
            checkEqual(io.closeCount, 1, "partial port state was not closed");
        }},
        {"port hold keeps both ports open without sending parameter data", [] {
            FakePortHoldIo io;
            tb3::diagnostics::PortHoldConfig config {"TB-3", "TB-3", std::chrono::seconds(30), false};
            const auto result = tb3::diagnostics::runPortHold(config, io);
            require(result.input.opened() && result.output.opened(), "both open results not retained");
            checkEqual(result.identity, tb3::diagnostics::IdentityProbeStatus::NotRequested,
                       "identity was implicitly requested");
            checkEqual(io.held, std::chrono::seconds(30), "ports were not held for configured duration");
            require(io.sent.empty(), "passive port hold sent MIDI data");
            checkEqual(io.closeCount, 1, "ports were not closed after hold");
        }},
        {"port hold distinguishes missing identity after successful opens", [] {
            FakePortHoldIo io;
            tb3::diagnostics::PortHoldConfig config {"TB-3", "TB-3", std::chrono::seconds(5), true,
                                                     std::chrono::milliseconds(750)};
            const auto result = tb3::diagnostics::runPortHold(config, io);
            checkEqual(result.identity, tb3::diagnostics::IdentityProbeStatus::NoReply,
                       "missing identity was not reported separately");
            checkEqual(io.sent, std::vector<midi::IMidiTransport::Bytes>({protocol::encodeIdentityRequest()}),
                       "port hold sent anything other than one Identity Request");
            checkEqual(io.identityWait, std::chrono::milliseconds(750), "identity timeout was ignored");
            checkEqual(io.held, std::chrono::seconds(5), "ports were not held after identity timeout");
            const auto time = core::TimePoint(std::chrono::milliseconds(1700000000000));
            const auto canonical = tb3::diagnostics::makePortHoldHarnessResult(config, result, time, time);
            checkEqual(canonical.identity->status, tb3::diagnostics::ResultStatus::Fail,
                       "fake runner identity timeout was not retained by the adapter");
            require(canonical.identity->timedOut, "fake runner identity timeout flag was lost");
            require(validJson(tb3::diagnostics::renderJson(canonical)),
                    "fake identity-timeout path did not produce valid JSON");
        }},
        {"port hold recognizes a valid TB-3 identity", [] {
            FakePortHoldIo io;
            io.identityReply = midi::IMidiTransport::Bytes {
                0xf0,0x7e,0x10,0x06,0x02,0x41,0x7b,0x02,0x00,0x00,0x00,0x03,0x01,0x00,0xf7};
            tb3::diagnostics::PortHoldConfig config {"TB-3", "TB-3", std::chrono::milliseconds(0), true};
            const auto result = tb3::diagnostics::runPortHold(config, io);
            checkEqual(result.identity, tb3::diagnostics::IdentityProbeStatus::ValidTb3,
                       "valid TB-3 identity was not recognized");
            require(result.identityReply.has_value(), "identity reply bytes were not retained");
            checkEqual(io.closeCount, 1, "ports were not closed after identity probe");
        }},
        {"harness result serializes all five statuses as stable strings", [] {
            using tb3::diagnostics::ResultStatus;
            require(tb3::diagnostics::parseOutputFormat("text").has_value(), "text format not accepted");
            require(tb3::diagnostics::parseOutputFormat("json").has_value(), "json format not accepted");
            require(tb3::diagnostics::parseOutputFormat("jsonl").has_value(), "jsonl format not accepted");
            require(!tb3::diagnostics::parseOutputFormat("xml"), "unsupported format was accepted");
            const std::array statuses {
                std::pair {ResultStatus::Pass, std::string("PASS")},
                std::pair {ResultStatus::Fail, std::string("FAIL")},
                std::pair {ResultStatus::Skip, std::string("SKIP")},
                std::pair {ResultStatus::Untested, std::string("UNTESTED")},
                std::pair {ResultStatus::Error, std::string("ERROR")}
            };
            tb3::diagnostics::HarnessRunResult run;
            run.timestamp = core::TimePoint(std::chrono::milliseconds(1700000000000));
            run.runId = "status-test";
            run.harnessVersion = "test";
            run.command = "unit-test";
            for (const auto& [status, expected] : statuses) {
                checkEqual(std::string(tb3::diagnostics::toString(status)), expected, "wrong canonical status string");
                run.steps.push_back({"step." + expected, "status serialization", status});
            }
            run.status = tb3::diagnostics::aggregateStatus(run.steps);
            const auto json = tb3::diagnostics::renderJson(run);
            require(validJson(json), "harness JSON is not syntactically valid");
            require(json.find("\"schemaVersion\": 1") != std::string::npos, "schema version missing");
            require(json.find("\"command\": \"unit-test\"") != std::string::npos, "command missing");
            for (const auto& [_, expected] : statuses)
                require(json.find("\"status\":\"" + expected + "\"") != std::string::npos,
                        "status missing from JSON steps");
            require(json.find('\x1b') == std::string::npos, "JSON contains ANSI escape bytes");
        }},
        {"harness status aggregation follows the documented priority", [] {
            using tb3::diagnostics::ResultStatus;
            const auto aggregate = [](ResultStatus first, ResultStatus second) {
                return tb3::diagnostics::aggregateStatus({
                    {"first", "first", first}, {"second", "second", second}
                });
            };
            checkEqual(aggregate(ResultStatus::Pass, ResultStatus::Pass), ResultStatus::Pass,
                       "PASS + PASS did not remain PASS");
            checkEqual(aggregate(ResultStatus::Pass, ResultStatus::Skip), ResultStatus::Skip,
                       "PASS + SKIP did not aggregate to SKIP");
            checkEqual(aggregate(ResultStatus::Pass, ResultStatus::Untested), ResultStatus::Untested,
                       "PASS hid UNTESTED");
            checkEqual(aggregate(ResultStatus::Pass, ResultStatus::Fail), ResultStatus::Fail,
                       "PASS hid FAIL");
            checkEqual(aggregate(ResultStatus::Pass, ResultStatus::Error), ResultStatus::Error,
                       "PASS hid ERROR");
            checkEqual(aggregate(ResultStatus::Skip, ResultStatus::Untested), ResultStatus::Untested,
                       "SKIP hid UNTESTED");
            checkEqual(aggregate(ResultStatus::Fail, ResultStatus::Untested), ResultStatus::Fail,
                       "UNTESTED hid FAIL");
            checkEqual(aggregate(ResultStatus::Fail, ResultStatus::Error), ResultStatus::Error,
                       "FAIL hid ERROR");
        }},
        {"harness JSON escapes control characters and preserves UTF-8", [] {
            const std::string special = "quote=\" slash=\\ newline=\n carriage=\r tab=\t control=\x01";
            const std::string unicode = std::string("MIDI ") + "\xC3\xA4" + " " + "\xCE\xA9";
            tb3::diagnostics::HarnessRunResult run;
            run.timestamp = core::TimePoint(std::chrono::milliseconds(1700000000000));
            run.runId = "escape-test";
            run.command = special;
            run.availablePorts.push_back({special, unicode, true, false});
            tb3::diagnostics::TestStepResult step {"escape.step", unicode,
                                                    tb3::diagnostics::ResultStatus::Pass};
            step.details["empty"] = "";
            step.reason = special;
            run.steps.push_back(std::move(step));
            run.status = tb3::diagnostics::aggregateStatus(run.steps);

            const auto json = tb3::diagnostics::renderJson(run);
            require(validJson(json), "escaped harness JSON is not syntactically valid");
            require(json.find("quote=\\\"") != std::string::npos, "quote was not escaped");
            require(json.find("slash=\\\\") != std::string::npos, "backslash was not escaped");
            require(json.find("newline=\\n") != std::string::npos, "newline was not escaped");
            require(json.find("carriage=\\r") != std::string::npos, "carriage return was not escaped");
            require(json.find("tab=\\t") != std::string::npos, "tab was not escaped");
            require(json.find("control=\\u0001") != std::string::npos, "control byte was not Unicode-escaped");
            require(json.find("\"empty\":\"\"") != std::string::npos, "empty string was not retained");
            require(json.find(unicode) != std::string::npos, "UTF-8 bytes were not preserved");

            std::istringstream lines(tb3::diagnostics::renderJsonl(run));
            std::string line;
            while (std::getline(lines, line)) {
                require(!line.empty(), "escaped JSONL contains an empty line");
                require(validJson(line), "escaped JSONL event is not independently valid JSON");
            }
        }},
        {"harness JSONL contains independently valid event lines", [] {
            tb3::diagnostics::HarnessRunResult run;
            run.timestamp = core::TimePoint(std::chrono::milliseconds(1700000000000));
            run.runId = "jsonl-test";
            run.command = "port-hold";
            run.steps.push_back({"step.one", "first", tb3::diagnostics::ResultStatus::Pass});
            run.steps.push_back({"step.two", "second", tb3::diagnostics::ResultStatus::Untested,
                                 std::nullopt, {}, std::string("pending physical observation")});
            run.midi.push_back({tb3::diagnostics::MidiDirection::Tx, std::chrono::milliseconds(1),
                                {0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7}, "identity", "step.one"});
            run.status = tb3::diagnostics::aggregateStatus(run.steps);
            const auto jsonl = tb3::diagnostics::renderJsonl(run);
            std::istringstream lines(jsonl);
            std::string line;
            int count = 0;
            while (std::getline(lines, line)) {
                require(!line.empty(), "JSONL contains an empty line");
                require(validJson(line), "JSONL event is not independently valid JSON");
                ++count;
            }
            checkEqual(count, 5, "JSONL did not keep start, steps, MIDI and completion separate");
            require(jsonl.find("\nTB-3") == std::string::npos && jsonl.find('\x1b') == std::string::npos,
                    "JSONL contains human or ANSI output");
        }},
        {"formatters do not mutate the canonical harness result", [] {
            tb3::diagnostics::HarnessRunResult run;
            run.timestamp = core::TimePoint(std::chrono::milliseconds(1700000000000));
            run.runId = "immutable-test";
            run.command = "gate-t1";
            run.steps.push_back({"T1.port-ownership", "Physical multi-host MIDI port ownership test",
                                 tb3::diagnostics::ResultStatus::Untested, std::nullopt, {},
                                 std::string("physical multi-host ownership test pending")});
            run.status = tb3::diagnostics::aggregateStatus(run.steps);
            const auto before = tb3::diagnostics::renderJson(run);
            const auto text = tb3::diagnostics::renderText(run);
            const auto jsonl = tb3::diagnostics::renderJsonl(run);
            const auto after = tb3::diagnostics::renderJson(run);
            checkEqual(after, before, "formatter changed the canonical result");
            checkEqual(run.status, tb3::diagnostics::ResultStatus::Untested, "formatter changed run status");
            require(text.find("T1.port-ownership: UNTESTED") != std::string::npos,
                    "text formatter lost ownership status");
            require(jsonl.find("physical multi-host ownership test pending") != std::string::npos,
                    "JSONL formatter lost ownership reason");
        }},
        {"port-hold adapter preserves separate port errors and untested ownership", [] {
            tb3::diagnostics::PortHoldConfig config {"input-a", "output-b", std::chrono::milliseconds(0), false};
            tb3::diagnostics::PortHoldResult runnerResult;
            runnerResult.input = {tb3::diagnostics::PortOpenStatus::OpenFailed, "input-a", "Input A", "in-a"};
            runnerResult.output = {tb3::diagnostics::PortOpenStatus::NotFound, "output-b"};
            runnerResult.held = std::chrono::milliseconds(17);
            const auto start = core::TimePoint(std::chrono::milliseconds(1700000000000));
            const auto result = tb3::diagnostics::makePortHoldHarnessResult(
                config, runnerResult, start, start + std::chrono::milliseconds(4));
            checkEqual(result.ports.size(), std::size_t(2), "separate port results missing");
            checkEqual(result.ports[0].error->code, std::string("PORT_OPEN_FAILED"), "input error was collapsed");
            checkEqual(result.ports[1].error->code, std::string("PORT_NOT_FOUND"), "output error was collapsed");
            checkEqual(result.steps[0].details.at("heldMs"), std::string("17"), "actual hold duration was lost");
            checkEqual(result.status, tb3::diagnostics::ResultStatus::Error, "technical open error was not ERROR");
            const auto ownership = std::find_if(result.steps.begin(), result.steps.end(), [](const auto& step) {
                return step.id == "T1.port-ownership";
            });
            require(ownership != result.steps.end(), "ownership step missing");
            checkEqual(ownership->status, tb3::diagnostics::ResultStatus::Untested,
                       "software adapter promoted ownership status");
            checkEqual(*ownership->reason, std::string("physical multi-host ownership test pending"),
                       "ownership reason is not machine-readable/stable");
        }},
        {"identity adapter distinguishes success timeout and technical error", [] {
            tb3::diagnostics::PortHoldConfig config {"in", "out", std::chrono::milliseconds(0), true,
                                                      std::chrono::milliseconds(750)};
            tb3::diagnostics::PortHoldResult runnerResult;
            runnerResult.input = {tb3::diagnostics::PortOpenStatus::Opened, "in", "Input", "in-id"};
            runnerResult.output = {tb3::diagnostics::PortOpenStatus::Opened, "out", "Output", "out-id"};
            const auto time = core::TimePoint(std::chrono::milliseconds(1700000000000));

            runnerResult.identity = tb3::diagnostics::IdentityProbeStatus::ValidTb3;
            runnerResult.identityReply = midi::IMidiTransport::Bytes {
                0xf0,0x7e,0x10,0x06,0x02,0x41,0x7b,0x02,0x00,0x00,0x00,0x03,0x01,0x00,0xf7};
            const auto success = tb3::diagnostics::makePortHoldHarnessResult(config, runnerResult, time, time);
            checkEqual(success.identity->status, tb3::diagnostics::ResultStatus::Pass, "identity success not represented");
            checkEqual(success.ports[0].closeResult,
                       tb3::diagnostics::PortCloseOutcome::AttemptedResultUnknown,
                       "void close operation was misrepresented as a verified close result");
            checkEqual(success.status, tb3::diagnostics::ResultStatus::Untested,
                       "identity success incorrectly promoted physical ownership");

            runnerResult.identity = tb3::diagnostics::IdentityProbeStatus::NoReply;
            runnerResult.identityReply.reset();
            const auto timeout = tb3::diagnostics::makePortHoldHarnessResult(config, runnerResult, time, time);
            checkEqual(timeout.identity->status, tb3::diagnostics::ResultStatus::Fail, "identity timeout not FAIL");
            require(timeout.identity->timedOut, "identity timeout flag missing");
            checkEqual(timeout.identity->error->code, std::string("IDENTITY_TIMEOUT"), "identity timeout code missing");

            runnerResult.identity = tb3::diagnostics::IdentityProbeStatus::SendFailed;
            const auto error = tb3::diagnostics::makePortHoldHarnessResult(config, runnerResult, time, time);
            checkEqual(error.identity->status, tb3::diagnostics::ResultStatus::Error, "identity send error not ERROR");
            checkEqual(error.identity->error->code, std::string("IDENTITY_SEND_FAILED"), "identity error code missing");
        }},
        {"codec validates malformed messages", [] {
            protocol::ParameterRegistry registry;
            auto valid = protocol::encodeDt1(0x10, registry.block(protocol::BlockId::Distortion).start,
                                             std::vector<std::uint8_t>(7, 0));
            valid[valid.size() - 2] ^= 1;
            checkEqual(protocol::decodeDt1(valid, 0x10, registry).error, protocol::DecodeError::Checksum, "bad checksum accepted");
            const std::vector<std::uint8_t> shortFrame {0xf0,0x41,0xf7};
            checkEqual(protocol::decodeDt1(shortFrame, 0x10, registry).error, protocol::DecodeError::Truncated, "short frame accepted");
            const auto wrong = protocol::encodeDt1(0x10, protocol::Address{{0,0x40,0,0}}, std::vector<std::uint8_t>{0});
            checkEqual(protocol::decodeDt1(wrong, 0x10, registry).error, protocol::DecodeError::AddressRange, "wrong address accepted");
            throws([&] { (void) registry.byId("distortion-type").encodeValue(25); }, "out-of-range value accepted");
        }},
        {"protocol and presentation maps remain separate and complete", [] {
            protocol::ParameterRegistry registry;
            protocol::PresentationSchema presentation;
            const auto officialParameters = std::count_if(registry.all().begin(), registry.all().end(),
                [](const auto& parameter) { return parameter.protocol == core::ProtocolClass::Official; });
            const auto officialBlocks = std::count_if(registry.blocks().begin(), registry.blocks().end(),
                [](const auto& block) { return block.protocol == core::ProtocolClass::Official; });
            checkEqual(officialParameters, std::ptrdiff_t(54), "official parameter count changed");
            checkEqual(registry.all().size(), std::size_t(75), "bounded LFO/VCF Extended map is incomplete");
            checkEqual(presentation.all().size(), registry.all().size(), "control without presentation/trust line contract");
            checkEqual(officialBlocks, std::ptrdiff_t(4), "official read block count changed");
            checkEqual(registry.blocks().size(), std::size_t(6), "bounded LFO/VCF Extended blocks are incomplete");
            require(registry.effectMeaning(protocol::BlockId::Efx1, 10, 12) != nullptr, "EFX1 EQ slot matrix missing");
            require(registry.effectMeaning(protocol::BlockId::Efx2, 9, 10) != nullptr, "EFX2 reverb slot matrix missing");
            require(registry.effectMeaning(protocol::BlockId::Efx1, 1, 9) == nullptr, "unused compressor slot invented");
        }},
        {"unknown has no invented numeric value", [] {
            core::StateStore state;
            state.registerParameter("p");
            const auto value = state.get("p");
            checkEqual(value.confidence, core::Confidence::Unknown, "new value not unknown");
            require(!value.workingValue && !value.observedDeviceValue, "unknown contains a number");
            checkEqual(value.provenance, core::ValueProvenance::Unknown, "unknown contains invented provenance");
            checkEqual(value.observedDeviceScope, core::ObservationScope::None, "unknown contains invented observation scope");
            require(!value.observedDeviceProvenance && !value.intendedProvenance,
                    "unknown contains invented value provenance");
        }},
        {"connect and reconnect never write", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "connect wrote to device");
            require(rig.transport.readRequestCount() >= 2, "identity/RQ1 missing");
            rig.drainReads();
            checkEqual(rig.state.get("patch-volume").confidence, core::Confidence::Observed,
                       "initial read did not populate observed state");
            rig.transport.clearSent();
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "reconnect failed");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "reconnect wrote to device");
        }},
        {"preset load is local and assumed", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            library::Patch patch;
            patch.deviceData.performanceSnapshot["cutoff"] = 64;
            rig.engine.loadPreset(patch);
            checkEqual(rig.transport.writeCount(), std::size_t(0), "preset load wrote MIDI");
            checkEqual(rig.state.get("cutoff").confidence, core::Confidence::Assumed, "preset not assumed");
            checkEqual(rig.state.get("cutoff").source, core::ValueSource::Preset, "preset source wrong");
            checkEqual(rig.state.get("cutoff").provenance, core::ValueProvenance::Preset, "preset provenance wrong");
        }},
        {"own write becomes written then observed after verify", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.userSet("distortion-drive", 50), "write failed");
            checkEqual(rig.state.get("distortion-drive").confidence, core::Confidence::Written, "write not WRITTEN");
            checkEqual(rig.state.get("distortion-drive").provenance, core::ValueProvenance::EditorDt1,
                       "DT1 write provenance wrong");
            rig.verifyBlock(protocol::BlockId::Distortion, "distortion-drive", 50);
            const auto state = rig.state.get("distortion-drive");
            checkEqual(state.confidence, core::Confidence::Observed, "verify not OBSERVED");
            checkEqual(state.provenance, core::ValueProvenance::DeviceDt1, "DT1 observation provenance wrong");
            checkEqual(state.observedDeviceScope, core::ObservationScope::Stored, "DT1 observation not STORED");
            checkEqual(state.observedDeviceProvenance, std::optional(core::ValueProvenance::DeviceDt1),
                       "observed value lost DT1 provenance");
            require(!state.conflict && !state.intendedValue, "matching verify retained conflict");
        }},
        {"dynamic effect ranges follow the selected official mode", [] {
            Rig rig;
            rig.connectAndRead();
            rig.state.observe("efx1-type", 10, core::ValueProvenance::DeviceDt1,
                              core::ObservationScope::Stored);
            throws([&] { rig.engine.userSet("efx1-parameter-12", 41); }, "mode-specific range not enforced");
            require(rig.engine.userSet("efx1-parameter-12", 40), "valid mode-specific value rejected");
        }},
        {"UX-009 reads the active EFFECT target without touching CC17 or patch data", [] {
            using engine::EffectAssignmentStatus;
            using Bytes = midi::IMidiTransport::Bytes;
            constexpr protocol::Address assignment {{0x10, 0x00, 0x14, 0x06}};
            const Bytes request {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x11, 0x10, 0x00, 0x14, 0x06,
                                 0x00, 0x00, 0x00, 0x02, 0x54, 0xf7};
            const Bytes observed {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12, 0x10, 0x00, 0x14, 0x06,
                                  0x04, 0x05, 0x4d, 0xf7};
            Rig rig;
            require(!rig.engine.requestEffectAssignment(), "offline assignment read was sent");
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.drainReads();
            require(!rig.engine.requestEffectAssignment(), "unconfirmed identity allowed assignment read");
            rig.confirmIdentity();
            rig.transport.clearSent();
            rig.transport.inject(observed);
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::NotRead, "unsolicited assignment became current");
            const auto before = rig.engine.receiveAsPatch("Readback");
            require(!rig.engine.registry().isWhitelisted(assignment, 2, true), "assignment entered the generic map");
            require(rig.engine.requestEffectAssignment(), "assignment read not sent");
            require(!rig.engine.requestEffectAssignment(), "second assignment read bypassed the pending request");
            checkEqual(rig.transport.sent(), std::vector<Bytes>{request}, "assignment read sent something other than the exact RQ1");

            auto badChecksum = observed;
            badChecksum[badChecksum.size() - 2] ^= 1;
            rig.transport.inject(badChecksum);
            rig.transport.inject(protocol::encodeDt1(0x10, assignment, Bytes{0x14, 5}));
            rig.transport.inject(protocol::encodeDt1(0x10, assignment, Bytes{4}));
            rig.transport.inject(protocol::encodeDt1(0x11, assignment, Bytes{4, 5}));
            rig.transport.inject(protocol::encodeDt1(0x10, {{0x10, 0x00, 0x14, 0x00}}, Bytes(18, 0)));
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Reading, "invalid reply satisfied read");
            rig.transport.inject(observed);
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Observed, "recorded response not observed");
            checkEqual(rig.engine.effectAssignment().parameterId, std::uint8_t{0x45}, "wrong assignment ID nibble order");
            checkEqual(std::string(protocol::effectAssignmentTargetName(0x45)), std::string("Distortion Drive"), "wrong source name");
            require(!protocol::effectAssignmentTargetName(0xd0), "conflicting sources resolved to an unverified name");
            require(!rig.state.get("effect").workingValue, "DT1 contaminated live CC17 state");
            auto after = rig.engine.receiveAsPatch("Readback");
            after.metadata = before.metadata;
            checkEqual(after.deviceData.effectAssignment, std::optional<std::uint8_t>(0x45), "observed target missing from the received patch");
            after.deviceData.effectAssignment.reset();
            checkEqual(library::PatchCodec::encode(after), library::PatchCodec::encode(before), "assignment changed the patch data");

            rig.transport.inject(Bytes{0xb1, 17, 73});
            require(rig.state.get("effect").workingValue == 73 && rig.engine.effectAssignment().parameterId == 0x45,
                    "CC17 changed the assignment or stopped updating the live value");
            require(rig.engine.userSet("effect", 75), "CC17 output blocked");
            checkEqual(rig.transport.sent().back(), Bytes{0xb1, 17, 75}, "CC17 output changed");

            require(rig.engine.requestEffectAssignment(), "second sound read not sent");
            rig.transport.inject(Bytes{0xc1, 2});
            rig.transport.inject(observed);
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::NotRead, "pre-change reply used for a different sound");
            require(rig.engine.requestEffectAssignment(), "new sound read not sent");
            rig.transport.inject(protocol::encodeDt1(0x10, assignment, Bytes{15, 15}));
            require(rig.engine.effectAssignment().status == EffectAssignmentStatus::Observed
                    && rig.engine.effectAssignment().parameterId == 0xff && !protocol::effectAssignmentTargetName(0xff),
                    "unmapped 8-bit ID was lost or acquired an invented name");
            require(!rig.engine.beginPatternPlayback(), "test playback did not start");
            require(!rig.engine.requestEffectAssignment(), "assignment read bypassed playback guard");
            rig.engine.endPatternPlayback();
            rig.engine.startInitialRead();
            rig.drainReads();
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::NotRead, "Receive kept a stale assignment");
            checkEqual(rig.transport.writeCount(), std::size_t(1), "a write other than the explicit CC17 was sent");
        }},
        {"UX-009 writes the EFFECT target only after a matching preflight and block verification", [] {
            using engine::EffectAssignmentStatus;
            using Bytes = midi::IMidiTransport::Bytes;
            constexpr protocol::Address slice {{0x10, 0x00, 0x14, 0x06}};
            constexpr protocol::Address block {{0x10, 0x00, 0x14, 0x00}};
            const auto blockReply = [&](std::uint8_t hi, std::uint8_t lo) {
                Bytes data {0x01, 0x00, 0x00, 0x17, 0x04, 0x0a, hi, lo, 0x03, 0x08, 0x03, 0x0a, 0x04, 0x01, 0x03, 0x00, 0x00, 0x64};
                return protocol::encodeDt1(0x10, block, data);
            };
            Rig rig;
            rig.connectAndRead();
            require(!rig.engine.requestEffectAssignmentWrite(0x36), "write allowed before the target was read");
            require(rig.engine.requestEffectAssignment(), "assignment read not sent");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{4, 5}));
            require(rig.engine.canWriteEffectAssignment(), "observed known target did not allow a write");
            require(!rig.engine.requestEffectAssignmentWrite(0x45), "write to the current target was sent");
            require(!rig.engine.requestEffectAssignmentWrite(0xd0), "write to an unverified ID was sent");
            rig.transport.clearSent();

            // Preflight disagrees with the observation: nothing may be written.
            require(rig.engine.requestEffectAssignmentWrite(0x36), "preflight read not sent");
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Checking, "no checking state");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{4, 6}));
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Mismatch, "stale display not detected");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "mismatching preflight still wrote");

            require(rig.engine.requestEffectAssignment(), "re-read not sent");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{4, 5}));
            rig.transport.clearSent();
            require(rig.engine.requestEffectAssignmentWrite(0x36), "preflight read not sent");
            require(!rig.engine.userSet("effect", 10), "CC17 allowed during the write sequence");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{4, 5}));
            const auto sent = rig.transport.sent();
            require(sent.size() == 3, "expected RQ1, DT1, RQ1");
            checkEqual(sent[1], protocol::encodeDt1(protocol::defaultDeviceId, slice, Bytes{3, 6}), "wrong assignment DT1");
            checkEqual(sent[2], protocol::encodeRq1(protocol::defaultDeviceId, block, 0x12), "verification is not a full-block read");
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Verifying, "no verifying state");
            // A two-byte echo cannot satisfy the full-block verification.
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{3, 6}));
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Verifying, "echo satisfied verification");
            rig.transport.inject(blockReply(3, 6));
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Observed, "matching block not observed");
            checkEqual(rig.engine.effectAssignment().parameterId, std::uint8_t{0x36}, "wrong verified ID");
            checkEqual(rig.transport.writeCount(), std::size_t(1), "more than the one assignment DT1 was sent");

            // Wrong verification result is reported, not accepted.
            rig.transport.clearSent();
            require(rig.engine.requestEffectAssignmentWrite(0x37), "second write not started");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes{3, 6}));
            rig.transport.inject(blockReply(3, 6));
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::Mismatch, "wrong readback accepted");
            require(!rig.engine.canWriteEffectAssignment(), "write allowed after a mismatch");
        }},
        {"UX-009 preset carries the EFFECT target, stays backward compatible and decodes strictly", [] {
            auto patch = fourBlockPatch(Rig().engine.registry());
            const auto plain = library::PatchCodec::encode(patch);
            require(plain.find("effectAssignment") == std::string::npos, "absent assignment was written");
            require(!library::PatchCodec::decode(plain).deviceData.effectAssignment, "old preset gained an assignment");
            patch.deviceData.effectAssignment = 0x36;
            const auto text = library::PatchCodec::encode(patch);
            const auto decoded = library::PatchCodec::decode(text);
            checkEqual(decoded.deviceData.effectAssignment, std::optional<std::uint8_t>(0x36), "assignment lost in round trip");
            library::PatchMetadata metadata = decoded.metadata;
            metadata.name = "Renamed";
            const auto renamed = library::PatchCodec::encodeWithMetadata(decoded, metadata);
            checkEqual(library::PatchCodec::decode(renamed).deviceData.effectAssignment, std::optional<std::uint8_t>(0x36),
                       "metadata edit dropped the assignment");
            auto bad = text;
            bad.replace(bad.find("\"effectAssignment\":54"), 22, "\"effectAssignment\":256");
            throws([&] { (void) library::PatchCodec::decode(bad); }, "out-of-range assignment accepted");
        }},
        {"UX-009 preset restore writes the EFFECT target only through the verified path", [] {
            using Bytes = midi::IMidiTransport::Bytes;
            constexpr protocol::Address slice {{0x10, 0x00, 0x14, 0x06}};
            constexpr protocol::Address block {{0x10, 0x00, 0x14, 0x00}};
            struct Outcome { int sliceWrites {}; int assignmentReads {}; std::uint8_t device {}; Bytes lastWrite; };
            const auto run = [&](std::optional<std::uint8_t> presetTarget, std::uint8_t deviceTarget, bool readFirst) {
                Rig rig;
                rig.connectAndRead();
                const auto nibbles = [](std::uint8_t id) { return Bytes {static_cast<std::uint8_t>(id >> 4), static_cast<std::uint8_t>(id & 15)}; };
                if (readFirst) {
                    require(rig.engine.requestEffectAssignment(), "read not sent");
                    rig.transport.inject(protocol::encodeDt1(0x10, slice, nibbles(deviceTarget)));
                }
                auto patch = fourBlockPatch(rig.engine.registry());
                patch.deviceData.effectAssignment = presetTarget;
                rig.transport.clearSent();
                Outcome out;
                out.device = deviceTarget;
                const auto progress = rig.engine.sendToDevice(patch);
                require(progress.complete, "send incomplete");
                for (int i = 0; i < 40; ++i) {
                    (void)i;
                    rig.engine.tick();
                    const auto pending = rig.engine.pendingRequest();
                    if (!pending) continue;
                    if (pending->address == slice) {
                        rig.transport.inject(protocol::encodeDt1(0x10, slice, nibbles(out.device)));
                    } else if (pending->address == block) {
                        Bytes data(0x12, 0);
                        data[6] = nibbles(out.device)[0];
                        data[7] = nibbles(out.device)[1];
                        rig.transport.inject(protocol::encodeDt1(0x10, block, data));
                    } else {
                        rig.transport.inject(protocol::encodeDt1(0x10, pending->address, Bytes(pending->size, 0)));
                    }
                    // The fake device applies a DT1 written to the assignment slice.
                    for (const auto& frame : rig.transport.sent()) {
                        const auto write = protocol::encodeDt1(protocol::defaultDeviceId, slice, nibbles(presetTarget.value_or(0)));
                        if (frame == write && out.lastWrite != write) { out.lastWrite = write; out.device = *presetTarget; }
                    }
                }
                for (const auto& frame : rig.transport.sent()) {
                    if (frame.size() > 11 && frame[6] == 0x12 && frame[7] == 0x10 && frame[8] == 0x00 && frame[9] == 0x14) ++out.sliceWrites;
                    if (frame.size() > 11 && frame[6] == 0x11 && frame[7] == 0x10 && frame[8] == 0x00 && frame[9] == 0x14) ++out.assignmentReads;
                }
                return out;
            };
            auto o = run(0x36, 0x45, false);
            checkEqual(o.sliceWrites, 1, "restore did not write exactly the assignment once");
            checkEqual(o.device, std::uint8_t{0x36}, "restore did not reach the verified target");
            require(o.assignmentReads >= 3, "restore skipped the read, preflight or block verification");
            o = run(0x36, 0x45, true);
            checkEqual(o.sliceWrites, 1, "restore with a prior read did not write once");
            o = run(std::nullopt, 0x45, true);
            checkEqual(o.sliceWrites, 0, "an older preset without assignment wrote the device");
            checkEqual(o.assignmentReads, 0, "an older preset without assignment read the assignment");
            o = run(0x45, 0x45, true);
            checkEqual(o.sliceWrites, 0, "an unchanged target was written");
            o = run(0xd0, 0x45, true);
            checkEqual(o.sliceWrites, 0, "an unverified preset ID was written");
            o = run(0x36, 0xff, true);
            checkEqual(o.sliceWrites, 0, "an unknown original target was overwritten");

            Rig rig;
            rig.connectAndRead();
            auto patch = fourBlockPatch(rig.engine.registry());
            patch.deviceData.effectAssignment = 0x36;
            rig.engine.loadPreset(patch);
            checkEqual(rig.engine.workingEffectAssignment(), std::optional<std::uint8_t>(0x36), "load lost the target");
            checkEqual(rig.engine.captureCurrentPatch("w", "w").deviceData.effectAssignment, std::optional<std::uint8_t>(0x36),
                       "working snapshot lost the target");
            rig.engine.loadPreset(fourBlockPatch(rig.engine.registry()));
            require(!rig.engine.captureCurrentPatch("w", "w").deviceData.effectAssignment, "older preset kept a stale target");
            require(rig.engine.requestEffectAssignment(), "read not sent");
            rig.transport.inject(protocol::encodeDt1(0x10, slice, Bytes {4, 5}));
            checkEqual(rig.engine.receiveAsPatch("r").deviceData.effectAssignment, std::optional<std::uint8_t>(0x45),
                       "received patch lost the observed target");
        }},
        {"UX-009 rejects late assignment replies and allows a new read after reconnect", [] {
            using engine::EffectAssignmentStatus;
            Rig rig;
            rig.connectAndRead();
            auto policy = rig.engine.timingPolicy();
            policy.requestTimeout = std::chrono::milliseconds(15);
            rig.engine.setTimingPolicy(policy);
            require(rig.engine.requestEffectAssignment(), "assignment read missing");
            std::this_thread::sleep_until(rig.engine.pendingRequest()->deadline);
            const auto reply = protocol::encodeDt1(0x10, {{0x10, 0x00, 0x14, 0x06}}, std::array<std::uint8_t, 2>{4, 5});
            rig.transport.inject(reply);
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::TimedOut, "late reply before tick was accepted");
            rig.engine.startInitialRead();
            rig.drainReads();
            require(!rig.engine.requestEffectAssignment(), "a new cycle removed the timeout guard");
            rig.connectAndRead();
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::NotRead, "reconnect kept old status");
            require(rig.engine.requestEffectAssignment(), "reconnect did not restore assignment read");
            rig.engine.tick(rig.engine.pendingRequest()->deadline);
            rig.transport.inject(reply);
            checkEqual(rig.engine.effectAssignment().status, EffectAssignmentStatus::TimedOut, "late reply after tick changed status");
            require(!rig.engine.pendingRequest(), "timeout retried an indistinguishable request");
        }},
        {"BUG-001 EFX1 Tremolo Level follows the verified reference endpoint", [] {
            using Bytes = midi::IMidiTransport::Bytes;
            Rig rig;
            rig.connectAndRead();
            const protocol::Address start {{0x00, 0x20, 0x20, 0x00}};
            const Bytes readFrame {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x11,
                                   0x00, 0x20, 0x20, 0x00, 0x00, 0x00, 0x00, 0x1a, 0x26, 0xf7};
            const protocol::Address referenceStart {{0x10, 0x00, 0x10, 0x00}};
            const Bytes referenceRq1 {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x11,
                                      0x10, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x5f, 0x01, 0xf7};
            const Bytes levelWrite {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12,
                                    0x10, 0x00, 0x10, 0x20, 0x40, 0x00, 0xf7};
            Bytes data(0x1a, 0);
            data[0] = 4;
            data[3] = 1;
            const auto injectReadback = [&] {
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, start, data));
            };
            const auto startVerify = [&] {
                rig.engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
                const auto pending = rig.engine.pendingRequest();
                require(pending && pending->kind == engine::RequestKind::VerifyBlock, "EFX1 verify missing");
                checkEqual(rig.transport.sent().back(), readFrame, "wrong EFX1 block RQ1");
            };
            const auto expectReference = [&] {
                const auto pending = rig.engine.pendingRequest();
                require(pending && pending->kind == engine::RequestKind::ReadTremoloLevel, "Level read missing");
                checkEqual(rig.transport.sent().back(), referenceRq1, "wrong Level reference RQ1");
            };
            const auto verifyLevel = [&] {
                rig.engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
                expectReference();
            };
            const auto referenceReply = [&](int value) {
                Bytes reference(0x5f, 0);
                reference[0] = 4;
                reference[0x20] = static_cast<std::uint8_t>(value);
                return protocol::encodeDt1(protocol::defaultDeviceId, referenceStart, reference);
            };
            const auto levelId = "efx1-parameter-9";
            rig.transport.inject(referenceReply(100)); // Unsolicited private dump.
            checkEqual(rig.state.get(levelId).workingValue, std::optional(0), "unrequested dump applied");
            injectReadback(); // Official Tremolo baseline, Level 0.
            expectReference();
            require(!rig.state.get(levelId).workingValue, "official zero masqueraded as observed Tremolo Level");
            throws([&] { (void)rig.engine.userSet(levelId, 64); }, "Level written without a reference baseline");
            auto invalid = referenceReply(100);
            invalid[invalid.size() - 2] ^= 1;
            rig.transport.inject(invalid);
            expectReference(); // Bad checksum does not complete the request.
            rig.transport.inject(referenceReply(100));
            checkEqual(rig.state.get(levelId).workingValue, std::optional(100), "wrong initial reference Level");
            rig.transport.clearSent();
            require(!rig.engine.patternPlaybackActive(), "fixture: playback must be stopped");
            require(rig.engine.userSet("efx1-parameter-5", 5), "BPM Sync write rejected");
            checkEqual(rig.transport.sent().back(), Bytes{0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12,
                0x00, 0x20, 0x20, 0x0a, 0x00, 0x05, 0x31, 0xf7}, "wrong BPM Sync DT1");
            require(rig.engine.userSet("efx1-parameter-6", 37), "Shape write rejected");
            checkEqual(rig.transport.sent().back(), Bytes{0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12,
                0x00, 0x20, 0x20, 0x0c, 0x02, 0x05, 0x2d, 0xf7}, "wrong Shape DT1");
            require(rig.engine.userSet("efx1-parameter-7", 55), "Depth write rejected");
            checkEqual(rig.transport.sent().back(), Bytes{0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12,
                0x00, 0x20, 0x20, 0x0e, 0x03, 0x07, 0x28, 0xf7}, "wrong Depth DT1");
            data[0x0b] = 5;
            data[0x0c] = 2;
            data[0x0d] = 5;
            data[0x0e] = 3;
            data[0x0f] = 7;
            startVerify();
            require(rig.engine.userSet("efx1-parameter-7", 56), "newer Depth write rejected");
            injectReadback();
            const auto depth = rig.state.get("efx1-parameter-7");
            require(depth.workingValue == 56 && depth.confidence == core::Confidence::Written && !depth.conflict,
                    "older EFX1 reply replaced the newer Depth");
            startVerify();
            data[0x0f] = 8;
            injectReadback();
            expectReference();
            rig.transport.inject(referenceReply(100));
            for (const auto& [id, value] : {std::pair{"efx1-parameter-5", 5},
                                           {"efx1-parameter-6", 37}, {"efx1-parameter-7", 56}}) {
                const auto state = rig.state.get(id);
                require(state.workingValue == value && state.confidence == core::Confidence::Observed && !state.conflict,
                        "another Tremolo parameter failed to verify");
            }
            require(rig.engine.userSet(levelId, 64), "Level write rejected");
            checkEqual(rig.transport.sent().back(), levelWrite, "wrong Tremolo Level DT1");
            verifyLevel();
            rig.transport.inject(referenceReply(64));
            auto level = rig.state.get(levelId);
            require(level.workingValue == 64 && level.observedDeviceValue == 64 && !level.intendedValue
                        && level.confidence == core::Confidence::Observed && !level.conflict,
                    "reference readback did not verify Level");
            rig.engine.readBlock(protocol::BlockId::Efx1);
            injectReadback(); // Even a new official read reports 0 on the real device.
            expectReference();
            require(!rig.engine.readCycleValidBlocks().contains(protocol::BlockId::Efx1),
                    "Receive credited EFX1 without its Level read");
            rig.transport.inject(referenceReply(64));
            require(rig.engine.readCycleValidBlocks().contains(protocol::BlockId::Efx1),
                    "confirmed Level did not complete the EFX1 read");
            checkEqual(rig.state.get(levelId).workingValue, std::optional(64), "official zero replaced Level");
            const auto received = rig.engine.receiveAsPatch("Tremolo");
            require(!rig.engine.preflightPatch(received), "Receive generated inconsistent logical and raw Level values");
            checkEqual(received.deviceData.officialValues.at(levelId), 64, "Receive lost the observed Level");
            require(rig.engine.userSet(levelId, 80), "second Level write rejected");
            verifyLevel();
            require(rig.engine.userSet(levelId, 81), "newer Level write rejected");
            rig.transport.inject(referenceReply(80));
            level = rig.state.get(levelId);
            require(level.workingValue == 81 && level.confidence == core::Confidence::Written && !level.conflict,
                    "older reference reply replaced the newer Level");
            verifyLevel();
            rig.transport.inject(referenceReply(64)); // A fresh device mismatch stays visible.
            level = rig.state.get(levelId);
            require(level.workingValue == 64 && level.observedDeviceValue == 64 && level.intendedValue == 81
                        && level.confidence == core::Confidence::Observed && level.conflict,
                    "fresh mismatch did not preserve the requested and returned levels");
            rig.engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
            checkEqual(rig.transport.writeCount(), std::size_t(7), "read-back mismatch retried a write");
            rig.engine.disconnect();
            rig.transport.clearSent();
            rig.connectAndRead();
            require(onlyReadsSent(rig.transport.sent(), rig.engine.registry()), "Tremolo edit replayed on reconnect");
            data.front() = 5; // Chorus uses slot 9 through the documented Roland mapping.
            injectReadback();
            require(!rig.engine.pendingRequest(), "non-Tremolo mode scheduled a reference read");
            require(rig.engine.userSet(levelId, 64), "Chorus Level write rejected");
            checkEqual(rig.transport.sent().back(), Bytes{0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x12,
                0x00, 0x20, 0x20, 0x12, 0x04, 0x00, 0x2a, 0xf7}, "non-Tremolo write used the reference address");
        }},
        {"BUG-001 a timed-out reference cannot confirm a later edit", [] {
            Rig rig;
            rig.connectAndRead();
            const protocol::Address official {{0x00, 0x20, 0x20, 0x00}};
            const protocol::Address reference {{0x10, 0x00, 0x10, 0x00}};
            std::vector<std::uint8_t> officialData(0x1a, 0);
            officialData.front() = 4;
            const auto officialReply = protocol::encodeDt1(protocol::defaultDeviceId, official, officialData);
            const auto referenceReply = [&](int level) {
                std::vector<std::uint8_t> data(0x5f, 0);
                data.front() = 4;
                data[0x20] = static_cast<std::uint8_t>(level);
                return protocol::encodeDt1(protocol::defaultDeviceId, reference, data);
            };
            const auto levelId = "efx1-parameter-9";
            rig.transport.inject(officialReply);
            rig.transport.inject(referenceReply(100));
            require(rig.engine.userSet(levelId, 64), "first Level write failed");
            rig.engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
            const auto timedOut = rig.engine.pendingRequest();
            require(timedOut && timedOut->kind == engine::RequestKind::ReadTremoloLevel, "Level read missing");
            require(rig.engine.userSet(levelId, 65), "newer Level write failed");

            rig.engine.tick(timedOut->deadline);
            rig.transport.inject(referenceReply(64));
            const auto state = rig.state.get(levelId);
            require(state.workingValue == 65 && state.confidence == core::Confidence::Written && !state.conflict,
                    "late reply from the expired request replaced the newer Level");
            require(!rig.engine.pendingRequest(), "timed-out reference automatically started another read");
            throws([&] { (void)rig.engine.userSet(levelId, 66); }, "Level write bypassed the timeout guard");

            rig.engine.readBlock(protocol::BlockId::Efx1);
            rig.transport.inject(officialReply);
            require(!rig.engine.pendingRequest() && !rig.engine.readCycleValidBlocks().contains(protocol::BlockId::Efx1),
                    "Receive credited Level in the ambiguous session");
            require(rig.state.get(levelId).workingValue == 65, "official zero replaced an unconfirmed Level");

            rig.engine.disconnect();
            rig.transport.clearSent();
            rig.connectAndRead();
            rig.transport.inject(officialReply);
            rig.transport.inject(referenceReply(65));
            require(rig.state.get(levelId).confidence == core::Confidence::Observed, "reference read not restored on reconnect");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "reconnect replayed the unconfirmed Level");

            auto policy = rig.engine.timingPolicy();
            policy.requestTimeout = std::chrono::milliseconds(1);
            rig.engine.setTimingPolicy(policy);
            require(rig.engine.userSet(levelId, 66), "Level write after reconnect failed");
            rig.engine.tick(std::chrono::steady_clock::now() + std::chrono::seconds(1));
            const auto deadline = rig.engine.pendingRequest();
            require(deadline && deadline->kind == engine::RequestKind::ReadTremoloLevel, "Level read after reconnect missing");
            std::this_thread::sleep_until(deadline->deadline);
            rig.transport.inject(referenceReply(66)); // Arrival after the deadline, before the next timer tick.
            require(rig.state.get(levelId).confidence == core::Confidence::Written && !rig.engine.pendingRequest(),
                    "late reply arriving before tick received verification credit");
        }},
        {"E1/F12 a dynamic EFX slot under an unknown or unusable type changes nothing, even offline", [] {
            Rig rig;
            // Offline, type unknown: rejected before any state change, no pending intent.
            require(!rig.state.get("efx1-type").workingValue, "fixture: EFX1 type should be unknown");
            throws([&] { rig.engine.userSet("efx1-parameter-3", 5); }, "unknown EFX type accepted offline");
            auto slot = rig.state.get("efx1-parameter-3");
            require(!slot.intendedValue && !slot.pending, "unknown EFX type became a pending intent");
            // Connected but identity not confirmed: writes are blocked, the slot check still applies.
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.state.observe("efx1-type", 10, core::ValueProvenance::DeviceDt1, core::ObservationScope::Stored);
            const auto sentBefore = rig.transport.sent().size();
            throws([&] { rig.engine.userSet("efx1-parameter-12", 41); }, "out-of-range EFX value accepted without identity");
            slot = rig.state.get("efx1-parameter-12");
            require(!slot.intendedValue && !slot.pending, "rejected EFX value became a pending intent");
            require(rig.transport.sent().size() == sentBefore, "rejected EFX value produced a write");
            // A valid value without identity stays a pending intent (F11 unchanged).
            require(!rig.engine.userSet("efx1-parameter-12", 40), "write without identity reported as sent");
            slot = rig.state.get("efx1-parameter-12");
            require(slot.intendedValue == std::optional(40) && slot.pending, "valid EFX intent was not kept");
        }},
        {"E1/F12 a rejected host value is dropped without stopping the host queue", [] {
            Rig rig;
            // Offline path: unknown EFX type is reported as InvalidValue, not thrown.
            checkEqual(rig.hostParameters.setRaw("tb3.efx1-parameter-3", 5, std::chrono::steady_clock::now()),
                       automation::HostParameterResult::InvalidValue, "offline host EFX value not rejected");
            require(!rig.state.get("efx1-parameter-3").intendedValue, "offline host EFX value stored");
        }},
        {"verify conflict preserves intended and observed", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.userSet("distortion-drive", 50), "write failed");
            rig.verifyBlock(protocol::BlockId::Distortion, "distortion-drive", 40);
            const auto state = rig.state.get("distortion-drive");
            checkEqual(state.workingValue, std::optional(40), "hardware did not win");
            checkEqual(state.observedDeviceValue, std::optional(40), "observed value lost");
            checkEqual(state.intendedValue, std::optional(50), "intended value lost");
            checkEqual(state.intendedProvenance, std::optional(core::ValueProvenance::EditorDt1),
                       "intended DT1 provenance lost");
            require(state.conflict, "conflict not marked");
        }},
        {"DT1 echo does not masquerade as verification", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.userSet("distortion-drive", 33), "write failed");
            const auto last = rig.transport.sent().back();
            rig.transport.inject(last);
            checkEqual(rig.state.get("distortion-drive").confidence, core::Confidence::Written, "echo marked observed");
        }},
        {"G1/F01 race-equivalent: concurrent foreign MIDI floods never mutate state off the owner thread", [] {
            // Reproducible substitute evidence while TSan is deferred (Auftrag C1: "TSan oder gleichwertiger
            // reproduzierbarer Race-Nachweis"). Four foreign threads flood CC and DT1 (incl. echoes of the
            // owner's own writes, the R2 race on recentDt1Writes_) while the owner writes and ticks.
            // Every StateStore mutation records its thread; none may run off the owner thread.
            for (int round = 0; round < 20; ++round) {
                Rig rig;
                rig.connectAndRead();
                const auto owner = std::this_thread::get_id();
                std::atomic<std::uint64_t> mutations {0};
                std::atomic<std::uint64_t> offOwner {0};
                rig.state.setObserver([&](const auto&, const auto&) {
                    ++mutations;
                    if (std::this_thread::get_id() != owner) ++offOwner;
                });
                const auto& drive = rig.engine.registry().byId("distortion-drive");
                const auto driveValue = [&](int k) { return drive.rawMin + k % (drive.rawMax - drive.rawMin + 1); };
                constexpr int perThread = 1500;
                std::atomic<int> running {4};
                std::atomic<int> workerErrors {0};
                std::vector<std::thread> midiThreads;
                for (int t = 0; t < 4; ++t)
                    midiThreads.emplace_back([&, t] {
                        try {
                        for (int i = 0; i < perThread; ++i) {
                            if (i % 3 == 0) {
                                const auto frame = tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, *drive.address,
                                                                            drive.encodeValue(driveValue(i + t)));
                                rig.transport.inject(frame);
                            } else {
                                const std::array<std::uint8_t, 3> cc {0xb1, 74, static_cast<std::uint8_t>((i * 7 + t) % 128)};
                                rig.transport.inject(cc);
                            }
                        }
                        } catch (...) {
                            ++workerErrors;
                        }
                        --running;
                    });
                int writes = 0;
                std::string ownerError;
                try {
                    while (running.load() > 0) {
                        rig.engine.userSet("distortion-drive", driveValue(writes));
                        ++writes;
                        rig.engine.tick();
                    }
                } catch (const std::exception& error) {
                    ownerError = error.what(); // join first: never unwind past joinable threads
                }
                for (auto& thread : midiThreads) thread.join();
                if (!ownerError.empty()) throw std::runtime_error("owner loop threw: " + ownerError);
                checkEqual(workerErrors.load(), 0, "a MIDI thread threw");
                rig.engine.tick();
                checkEqual(offOwner.load(), std::uint64_t {0}, "state mutated off the owner thread");
                checkEqual(rig.engine.pendingInboundCount(), std::size_t {0}, "inbox not drained by the owner");
                require(mutations.load() > 0 && writes > 0, "stress did not exercise the path");
                // Everything injected was either applied on the owner thread or counted as dropped by the bound.
                const auto dropped = rig.engine.droppedInboundCount();
                require(dropped <= 4u * perThread, "dropped counter inconsistent");
                if (dropped > 0) {
                    const auto events = rig.log.snapshot();
                    require(std::any_of(events.begin(), events.end(), [](const auto& event) {
                                return event.decoded.find("Inbound MIDI overflow") != std::string::npos;
                            }),
                            "dropped inbound messages were not reported");
                }
                rig.state.setObserver({});
            }
        }},
        {"C1/F01 MIDI input from a foreign thread mutates state only on the engine owner thread", [] {
            Rig rig;
            rig.connectAndRead();
            const auto before = rig.state.get("cutoff");
            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 99};
            std::thread midiThread([&] { rig.transport.inject(deviceCc); });
            midiThread.join();
            const auto unchanged = rig.state.get("cutoff");
            checkEqual(unchanged.confidence, before.confidence, "foreign MIDI thread mutated state directly");
            checkEqual(unchanged.observedDeviceValue, before.observedDeviceValue,
                       "foreign MIDI thread wrote an observed value directly");
            checkEqual(rig.engine.pendingInboundCount(), std::size_t(1), "foreign MIDI input was not queued");
            rig.engine.tick();
            checkEqual(rig.engine.pendingInboundCount(), std::size_t(0), "owner tick did not drain inbound queue");
            const auto applied = rig.state.get("cutoff");
            checkEqual(applied.confidence, core::Confidence::Observed, "queued MIDI input was not applied on tick");
            checkEqual(applied.observedDeviceValue, std::optional(99), "queued MIDI value lost");
        }},
        {"C1/F01 inbound events queued behind a disconnect are discarded, not replayed", [] {
            CallbackTransport transport;
            core::StateStore state;
            diagnostics::SessionLog log;
            diagnostics::CapabilityReport capabilities;
            tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
            require(engine.connect("in", "out"), "connect failed");
            const auto generation = engine.connectionGeneration();
            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 77};
            std::thread midiThread([&] {
                transport.disconnectHandler();
                transport.messageHandler(deviceCc);
            });
            midiThread.join();
            checkEqual(engine.connectionState(), core::ConnectionState::Reading,
                       "foreign-thread disconnect mutated engine directly");
            engine.tick();
            checkEqual(engine.connectionState(), core::ConnectionState::Disconnected, "queued disconnect not applied");
            require(engine.connectionGeneration() > generation, "disconnect did not advance the generation");
            require(!state.get("cutoff").observedDeviceValue, "stale inbound CC from the old session was applied");
            const auto events = log.snapshot();
            require(std::any_of(events.begin(), events.end(), [](const auto& event) {
                        return event.decoded.find("previous connection") != std::string::npos;
                    }),
                    "discarded stale inbound event was not reported");
        }},
        {"C1/F11 open ports without identity reply allow zero writes", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.drainReads();
            checkEqual(rig.engine.identityStatus(), tb3::engine::IdentityStatus::Unconfirmed,
                       "identity claimed without reply");
            require(!rig.engine.writesAllowed(), "writes allowed without confirmed identity");
            rig.transport.clearSent();
            require(!rig.engine.userSet("cutoff", 100), "CC write accepted without identity (R14)");
            require(!rig.engine.userSet("distortion-drive", 40), "DT1 write accepted without identity");
            const auto progress = rig.engine.sendToDevice(fourBlockPatch(rig.engine.registry()));
            checkEqual(rig.transport.writeCount(), std::size_t(0), "a write reached an unconfirmed device");
            require(progress.incomplete && progress.sentMessages == 0, "blocked send not reported as not started");
            checkEqual(rig.state.get("cutoff").intendedValue, std::optional(100), "blocked user intent was lost");
        }},
        {"C1/F11 a non-TB-3 identity reply keeps writes blocked", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.transport.inject(Rig::identityReply(0x00, 0x00));
            rig.drainReads();
            checkEqual(rig.engine.identityStatus(), tb3::engine::IdentityStatus::Rejected,
                       "foreign Roland identity not rejected");
            rig.transport.clearSent();
            require(!rig.engine.userSet("cutoff", 90), "write accepted for a non-TB-3 identity");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "a write reached a non-TB-3 device");
        }},
        {"C1/F11 identity must be re-confirmed after reconnect", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.writesAllowed(), "confirmed TB-3 not writable");
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "reconnect failed");
            checkEqual(rig.engine.identityStatus(), tb3::engine::IdentityStatus::Unconfirmed,
                       "identity carried over into a new session");
            rig.transport.clearSent();
            require(!rig.engine.userSet("cutoff", 80), "write accepted before re-confirmation");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "stale identity enabled a write");
            rig.confirmIdentity();
            require(rig.engine.userSet("cutoff", 81), "write rejected after re-confirmation");
        }},
        {"C1/F10 reconnect does not keep raw blocks from the previous session (R17)", [] {
            Rig rig;
            rig.connectAndRead();
            require(!rig.engine.captureCurrentPatch("a", "a").deviceData.rawBlocks.empty(),
                    "precondition: raw blocks were read");
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "reconnect failed");
            const auto patch = rig.engine.captureCurrentPatch("b", "b");
            require(patch.deviceData.rawBlocks.empty(), "old-session raw blocks survived reconnect");
        }},
        {"E1/F10 R16 reconnect keeps a read-only diff of device changes and sends nothing", [] {
            Rig rig;
            rig.connectAndRead(); // all zero: drive 0 OBSERVED
            checkEqual(rig.state.get("distortion-drive").observedDeviceValue, std::optional(0), "precondition drive 0");
            require(!rig.engine.reconnectDiff().active, "first connect without earlier state produced a diff");
            rig.transport.simulateDisconnect();
            require(rig.engine.userSet("distortion-tone", 30) == false, "offline edit claimed a write");
            rig.transport.clearSent();
            require(rig.engine.reconnect(), "reconnect failed");
            rig.confirmIdentity();
            // Device now reports drive 1 and tone 7 (changed while disconnected).
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 30, "read queue did not drain");
                std::vector<std::uint8_t> data(pending->size, 0);
                if (pending->block == std::optional(protocol::BlockId::Distortion)) {
                    const auto& block = rig.engine.registry().block(protocol::BlockId::Distortion);
                    for (const auto& [id, v] : {std::pair {"distortion-drive", 1}, std::pair {"distortion-tone", 7}}) {
                        const auto& parameter = rig.engine.registry().byId(id);
                        const auto encoded = parameter.encodeValue(v);
                        std::copy(encoded.begin(), encoded.end(),
                                  data.begin() + (parameter.address->linear() - block.start.linear()));
                    }
                }
                rig.transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
            }
            checkEqual(rig.transport.writeCount(), std::size_t {0}, "reconnect diff caused a device write");
            const auto& diff = rig.engine.reconnectDiff();
            require(diff.active && !diff.collecting, "diff not active/finished after the first read cycle");
            checkEqual(diff.generation, rig.engine.connectionGeneration(), "diff not bound to the new session");
            const auto find = [&](const char* id) {
                return std::find_if(diff.entries.begin(), diff.entries.end(), [&](const auto& e) { return e.id == id; });
            };
            const auto drive = find("distortion-drive");
            require(drive != diff.entries.end(), "R16: drive change 0 -> 1 not kept as reconnect difference");
            checkEqual(drive->before, std::optional(0), "drive before");
            checkEqual(drive->beforeDevice, std::optional(0), "drive earlier device value");
            checkEqual(drive->after, 1, "drive after");
            require(!drive->keptIntent, "drive had no local intent");
            const auto tone = find("distortion-tone");
            require(tone != diff.entries.end(), "tone change not in diff");
            checkEqual(tone->before, std::optional(30), "tone before = local pending edit");
            checkEqual(tone->keptIntent, std::optional(30), "local intent not kept as conflict");
            require(rig.state.get("distortion-tone").conflict, "local intent silently replaced");
            for (const auto& e : diff.entries) require(e.before != std::optional(e.after), "unchanged value listed");
            // A later manual read cycle does not extend the reconnect comparison.
            const auto count = diff.entries.size();
            rig.engine.startInitialRead();
            rig.drainReads();
            checkEqual(rig.engine.reconnectDiff().entries.size(), count, "manual read extended the reconnect diff");
            checkEqual(rig.transport.writeCount(), std::size_t {0}, "manual read wrote");
            rig.engine.dismissReconnectDiff();
            require(!rig.engine.reconnectDiff().active && rig.engine.reconnectDiff().entries.empty(), "dismiss failed");
        }},
        {"E1/F10 a reconnect without device answers keeps an empty, unfinished diff (no false 'unchanged')", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.simulateDisconnect();
            require(rig.engine.reconnect(), "reconnect failed");
            const auto& diff = rig.engine.reconnectDiff();
            require(diff.active && diff.collecting && diff.entries.empty(), "unanswered reconnect looked finished");
            rig.engine.disconnect();
            require(!rig.engine.reconnectDiff().collecting, "disconnect left the comparison running");
        }},
        {"C1/F02 disconnect cancels queued writes and keeps their values pending, not WRITTEN", [] {
            CallbackTransport transport;
            core::StateStore state;
            diagnostics::SessionLog log;
            diagnostics::CapabilityReport capabilities;
            tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
            require(engine.connect("in", "out"), "connect failed");
            transport.messageHandler(Rig::identityReply());
            require(engine.userSet("cutoff", 101), "write not accepted into the queue");
            checkEqual(state.get("cutoff").confidence, core::Confidence::Written, "queued write not WRITTEN");
            transport.discardOnClose = 1; // the CC never left the sender queue
            engine.disconnect();
            require(!transport.isOpen(), "disconnect did not close (cancel) the transport");
            const auto value = state.get("cutoff");
            require(value.confidence != core::Confidence::Written && value.confidence != core::Confidence::Observed,
                    "cancelled write still claims WRITTEN/OBSERVED");
            require(value.pending, "cancelled write was not kept as a pending change");
            checkEqual(value.intendedValue, std::optional(101), "cancelled intent was lost");
            const auto events = log.snapshot();
            require(std::any_of(events.begin(), events.end(), [](const auto& event) {
                        return event.decoded.find("cancelled before reaching the device") != std::string::npos;
                    }),
                    "cancelled writes were not reported");
        }},
        {"C1/F02 a failed send after a started transfer is not reported as complete", [] {
            CallbackTransport transport;
            core::StateStore state;
            diagnostics::SessionLog log;
            diagnostics::CapabilityReport capabilities;
            tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
            require(engine.connect("in", "out"), "connect failed");
            transport.messageHandler(Rig::identityReply());
            while (engine.pendingRequest()) {
                const auto pending = *engine.pendingRequest();
                transport.messageHandler(protocol::encodeDt1(protocol::defaultDeviceId, pending.address,
                                                             std::vector<std::uint8_t>(pending.size, 0)));
            }
            engine.setPatchSendReleased(true); // send logic under test, see Rig
            const auto progress = engine.sendToDevice(fourBlockPatch(engine.registry()));
            require(progress.sentMessages > 0, "precondition: transfer started");
            transport.discardOnClose = 2;
            engine.disconnect();
            const auto after = engine.sendProgress();
            require(after.incomplete && !after.complete, "cancelled transfer still reported complete");
        }},
        {"C1/F02 session log is bounded and reports dropped events", [] {
            diagnostics::SessionLog log(100);
            for (int i = 0; i < 1000; ++i)
                log.add({core::Clock::now(), diagnostics::Direction::System, {}, "event " + std::to_string(i), std::nullopt});
            const auto events = log.snapshot();
            require(events.size() <= 100, "session log exceeded its capacity");
            checkEqual(static_cast<std::uint64_t>(events.size()) + log.droppedCount(), std::uint64_t(1000),
                       "dropped events not counted exactly");
            checkEqual(events.back().decoded, std::string("event 999"), "newest event was dropped");
            require(log.exportText(false).find("older event(s) discarded") != std::string::npos,
                    "export hides that events were dropped");
        }},
        {"C2/F05 R02 invalid repeat read neither completes the cycle nor replaces old raw data", [] {
            Rig rig;
            rig.connectAndRead();
            const auto before = rig.engine.captureCurrentPatch("a", "a").deviceData.rawBlocks;
            const auto driveBefore = rig.state.get("distortion-drive").workingValue;
            rig.engine.startInitialRead();
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 40, "read did not settle");
                std::vector<std::uint8_t> data(pending->size, 0);
                if (pending->block == protocol::BlockId::Distortion) data = invalidDriveBlock(rig.engine.registry());
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address, data));
            }
            require(!rig.engine.readCycleValidBlocks().contains(protocol::BlockId::Distortion),
                    "invalid block counted as validly read");
            require(rig.engine.readCycleFailedBlocks().contains(protocol::BlockId::Distortion),
                    "invalid block not reported as failed");
            checkEqual(rig.state.get("distortion-drive").workingValue, driveBefore, "invalid read changed drive");
            require(rig.state.get("distortion-drive").confidence != core::Confidence::Observed,
                    "old value counted as freshly observed");
            const auto after = rig.engine.captureCurrentPatch("b", "b").deviceData.rawBlocks;
            checkEqual(after.at(protocol::BlockId::Distortion), before.at(protocol::BlockId::Distortion),
                       "invalid raw block was cached");
            require(rig.engine.syncSummary() != "Synchron", "failed read reported as synchron");
        }},
        {"C2/F05 R06 invalid verify answer is not a verified block", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.userSet("distortion-drive", 50), "write failed");
            auto now = std::chrono::steady_clock::now() + std::chrono::seconds(1);
            rig.engine.tick(now);
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 10, "verify did not settle");
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address,
                                                         invalidDriveBlock(rig.engine.registry())));
            }
            const auto progress = rig.engine.sendProgress();
            require(!progress.verifiedBlocks.contains(protocol::BlockId::Distortion), "invalid answer verified the block");
            require(progress.verifyFailedBlocks.contains(protocol::BlockId::Distortion), "verify failure not recorded");
            checkEqual(rig.state.get("distortion-drive").confidence, core::Confidence::Written,
                       "unverified write claimed OBSERVED");
            require(rig.engine.syncSummary().find("Verifikation fehlgeschlagen") != std::string::npos,
                    "failed verify not visible in sync status");
        }},
        {"C2/F06 R01 read timeouts never produce Synchron", [] {
            Rig rig;
            rig.connectAndRead();
            rig.engine.startInitialRead(); // demotes to Assumed; device stays silent
            auto now = std::chrono::steady_clock::now();
            for (int i = 0; i < 40 && rig.engine.pendingRequest(); ++i) {
                now += std::chrono::seconds(1);
                rig.engine.tick(now);
            }
            require(!rig.engine.pendingRequest(), "reads did not finish");
            const auto summary = rig.engine.syncSummary();
            require(summary != "Synchron", "all-Assumed state after timeouts reported Synchron");
            require(!rig.engine.readCycleFailedBlocks().empty(), "timed-out reads not reported as failed");
        }},
        {"C2/F06 R05 verify timeouts stay unconfirmed", [] {
            Rig rig;
            rig.connectAndRead();
            const auto progress = rig.engine.sendToDevice(fourBlockPatch(rig.engine.registry()));
            require(progress.complete && progress.sentBlocks.size() == 4, "precondition: four blocks dispatched");
            auto now = std::chrono::steady_clock::now();
            for (int i = 0; i < 60 && rig.engine.pendingRequest(); ++i) {
                now += std::chrono::seconds(1);
                rig.engine.tick(now);
            }
            const auto after = rig.engine.sendProgress();
            checkEqual(after.verifiedBlocks.size(), std::size_t(0), "timeouts produced verified blocks");
            checkEqual(after.verifyFailedBlocks.size(), std::size_t(4), "verify timeouts not recorded as failed");
            require(rig.engine.syncSummary() != "Synchron", "verify timeouts reported Synchron");
        }},
        {"S1 send verify compares the read-back content with the bytes sent", [] {
            // Andy, 17 Nov 2026: "4/4 blocks verified" must mean content equality.
            Rig rig;
            rig.connectAndRead();
            rig.engine.setPatchSendReleased(true); // send logic under test, see Rig
            const auto progress = rig.engine.sendToDevice(fourBlockPatch(rig.engine.registry()));
            require(progress.complete && progress.sentBlocks.size() == 4, "precondition: four blocks dispatched");
            for (const auto& [block, data] : progress.sentBlockData)
                checkEqual(data, std::vector<std::uint8_t>(rig.engine.registry().block(block).size, 0),
                           "sent bytes not recorded exactly");
            // The device answers Distortion with a valid but different drive value, the rest as sent.
            const auto& drive = rig.engine.registry().byId("distortion-drive");
            const auto& distortion = rig.engine.registry().block(protocol::BlockId::Distortion);
            auto changed = std::vector<std::uint8_t>(distortion.size, 0);
            const auto encoded = drive.encodeValue(50);
            std::copy(encoded.begin(), encoded.end(),
                      changed.begin() + (drive.address->linear() - distortion.start.linear()));
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 10, "verify did not settle");
                const auto size = rig.engine.registry().block(*pending->block).size;
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address,
                    *pending->block == protocol::BlockId::Distortion ? changed : std::vector<std::uint8_t>(size, 0)));
            }
            const auto after = rig.engine.sendProgress();
            checkEqual(after.verifiedBlocks.size(), std::size_t(3), "identical read-backs not verified");
            require(!after.verifiedBlocks.contains(protocol::BlockId::Distortion), "different read-back counted as verified");
            require(after.verifyMismatchBlocks.contains(protocol::BlockId::Distortion)
                        && after.verifyFailedBlocks.contains(protocol::BlockId::Distortion),
                    "different read-back not reported as content difference");
            const auto events = rig.log.snapshot();
            require(std::any_of(events.begin(), events.end(), [](const auto& event) {
                        return event.decoded.find("Verify content differs for") != std::string::npos;
                    }),
                    "content difference not logged");
            require(rig.engine.syncSummary() != "Synchron", "content difference reported Synchron");
        }},
        {"S1 a later single write drops the send reference; the block is not verified for that send", [] {
            Rig rig;
            rig.connectAndRead();
            rig.engine.setPatchSendReleased(true);
            (void)rig.engine.sendToDevice(fourBlockPatch(rig.engine.registry()));
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 10, "verify did not settle");
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address,
                    std::vector<std::uint8_t>(rig.engine.registry().block(*pending->block).size, 0)));
            }
            checkEqual(rig.engine.sendProgress().verifiedBlocks.size(), std::size_t(4), "precondition: 4 identical");
            require(rig.engine.userSet("distortion-drive", 50), "single write failed");
            auto now = std::chrono::steady_clock::now() + std::chrono::seconds(1);
            rig.engine.tick(now);
            guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 10, "single-write verify did not settle");
                const auto& drive = rig.engine.registry().byId("distortion-drive");
                const auto& block = rig.engine.registry().block(*pending->block);
                std::vector<std::uint8_t> data(block.size, 0);
                const auto encoded = drive.encodeValue(50);
                std::copy(encoded.begin(), encoded.end(), data.begin() + (drive.address->linear() - block.start.linear()));
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address, data));
            }
            const auto after = rig.engine.sendProgress();
            require(!after.verifiedBlocks.contains(protocol::BlockId::Distortion)
                        && after.verifyFailedBlocks.contains(protocol::BlockId::Distortion)
                        && !after.sentBlockData.contains(protocol::BlockId::Distortion),
                    "block changed after the send still verified for that send");
            checkEqual(after.verifiedBlocks.size(), std::size_t(3), "other blocks lost their verification");
        }},
        {"C2/F04 R03 raw block outside the parameter range is rejected before the first write", [] {
            Rig rig;
            rig.connectAndRead();
            auto patch = fourBlockPatch(rig.engine.registry());
            patch.deviceData.rawBlocks[protocol::BlockId::Distortion] = invalidDriveBlock(rig.engine.registry());
            rig.transport.clearSent();
            const auto progress = rig.engine.sendToDevice(patch);
            checkEqual(rig.transport.writeCount(), std::size_t(0), "invalid raw block was written");
            require(progress.incomplete && progress.sentMessages == 0, "rejected send not reported as not started");
        }},
        {"C2/F04 R04 a late wrong-length block causes zero writes, not a partial transfer", [] {
            Rig rig;
            rig.connectAndRead();
            auto patch = fourBlockPatch(rig.engine.registry());
            patch.deviceData.rawBlocks[protocol::BlockId::Distortion].push_back(0);
            rig.transport.clearSent();
            const auto progress = rig.engine.sendToDevice(patch);
            checkEqual(rig.transport.writeCount(), std::size_t(0), "a valid early block was written before rejection");
            require(progress.incomplete && progress.sentMessages == 0, "partial transfer reported");
        }},
        {"C2/F04 R13 patch file raw bytes are lexed strictly", [] {
            const auto registry = protocol::ParameterRegistry {};
            auto text = library::PatchCodec::encode(fourBlockPatch(registry));
            const auto blocks = text.find("\"blocks\"");
            const auto value = text.find(":\"", blocks + 9);
            require(blocks != std::string::npos && value != std::string::npos, "fixture: blocks not found");
            auto oversized = text;
            oversized.insert(value + 2, "1"); // "00" -> "100"
            throws([&] { (void) library::PatchCodec::decode(oversized); }, "oversized raw token accepted");
            auto junk = text;
            junk.insert(value + 4, "junk"); // "00junk"
            throws([&] { (void) library::PatchCodec::decode(junk); }, "raw token with trailing junk accepted");
            (void) library::PatchCodec::decode(text); // the unmodified file still loads
        }},
        {"C2/F09 R07 a failed preset load changes nothing", [] {
            Rig rig;
            rig.connectAndRead();
            const auto before = rig.state.get("distortion-drive");
            library::Patch patch;
            patch.deviceData.officialValues["distortion-drive"] = 50; // valid, iterated first
            patch.deviceData.officialValues["patch-volume"] = 9999;   // invalid, iterated later
            rig.transport.clearSent();
            throws([&] { rig.engine.loadPreset(patch); }, "invalid preset was accepted");
            const auto after = rig.state.get("distortion-drive");
            checkEqual(after.workingValue, before.workingValue, "failed load changed an earlier value");
            checkEqual(after.confidence, before.confidence, "failed load changed confidence");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "preset load wrote MIDI");
        }},
        {"G2 3.4 a patch saved by the app loads again: unused EFX slots are leftover bytes", [] {
            // Fixture: the file from the G2 run on 9a18101 (artifacts/G2/a1/g2test.tb3patch),
            // EFX1 = compressor (8 slots), saved with logical values for slots 9..12.
            const auto fixture = library::PatchCodec::decode(g2SavedPatchFixture);
            checkEqual(fixture.deviceData.officialValues.at("efx1-type"), 1, "fixture: EFX1 type");
            require(fixture.deviceData.officialValues.contains("efx1-parameter-10"), "fixture: unused slot not in the file");
            {
                Rig offline; // as in the G2 run: Load locally without a connection
                offline.engine.loadPreset(fixture);
                checkEqual(offline.state.get("patch-decay").workingValue, std::optional(62), "fixture value not loaded");
                checkEqual(offline.state.get("efx1-parameter-8").workingValue, std::optional(50), "used EFX slot not loaded");
                require(offline.state.get("patch-decay").confidence == core::Confidence::Assumed, "loaded value not ASSUMED");
                for (const auto& [id, value] : offline.state.snapshot())
                    require(!value.dirty, ("dirty after loading a saved patch: " + id).c_str());
                require(offline.transport.sent().empty(), "load sent MIDI");
            }
            // Save -> Load of the same working state: device read with the fixture blocks,
            // an offline edit, save to disk, load from disk.
            const auto root = freshDirectory("g2-34");
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            rig.confirmIdentity();
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard < 30 && pending->block.has_value(), "read queue did not drain");
                rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address,
                                                         fixture.deviceData.rawBlocks.at(*pending->block)));
            }
            checkEqual(rig.state.get("efx1-type").workingValue, std::optional(1), "device read: EFX1 type");
            require(rig.state.get("efx1-parameter-10").workingValue.has_value(), "device read: unused slot byte not kept");
            rig.engine.disconnect();
            rig.transport.clearSent();
            rig.state.setIntended("patch-decay", 70, core::ValueSource::Application, false);
            library::PatchLibrary library(root);
            const auto saved = rig.engine.captureCurrentPatch("g2test", "G2 Test");
            require(saved.deviceData.officialValues.contains("efx1-parameter-10"), "save no longer carries the unused slot");
            library.save(saved);
            rig.engine.adoptSavedReference(saved);
            rig.state.setIntended("patch-decay", 71, core::ValueSource::Application, false);
            const auto reloaded = library.load("g2test");
            require(!rig.engine.preflightPatch(reloaded).has_value(), "saved patch fails its own preflight");
            rig.engine.loadPreset(reloaded);
            checkEqual(rig.state.get("patch-decay").workingValue, std::optional(70), "Save->Load did not restore the saved value");
            for (const auto& [id, value] : rig.state.snapshot())
                require(!value.dirty, ("dirty after Save->Load: " + id).c_str());
            checkEqual(rig.transport.writeCount(), std::size_t(0), "Save->Load wrote MIDI");
            std::filesystem::remove_all(root);
        }},
        {"G2 3.4 negative: used EFX slots and generic ranges stay strict on load and send", [] {
            const auto fixture = library::PatchCodec::decode(g2SavedPatchFixture);
            const auto rejected = [&](const library::Patch& patch, const std::string& what) {
                Rig rig;
                rig.connectAndRead();
                const auto before = rig.state.snapshot();
                rig.transport.clearSent();
                require(rig.engine.preflightPatch(patch).has_value(), (what + ": preflight accepted").c_str());
                throws([&] { rig.engine.loadPreset(patch); }, (what + ": load accepted").c_str());
                const auto progress = rig.engine.sendToDevice(patch);
                require(progress.incomplete && progress.sentMessages == 0, (what + ": send started").c_str());
                checkEqual(rig.transport.writeCount(), std::size_t(0), (what + ": bytes written").c_str());
                for (const auto& [id, value] : rig.state.snapshot())
                    require(value.workingValue == before.at(id).workingValue, (what + ": state changed: " + id).c_str());
            };
            // Compressor Ratio (slot 5) allows 0..13.
            auto usedLogical = fixture;
            usedLogical.deviceData.rawBlocks.clear();
            usedLogical.deviceData.officialValues["efx1-parameter-5"] = 14;
            rejected(usedLogical, "used slot out of range (logical)");
            auto usedRaw = fixture;
            usedRaw.deviceData.officialValues.clear();
            const protocol::ParameterRegistry registry;
            {
                const auto& slot = registry.byId("efx1-parameter-5");
                const auto encoded = slot.encodeValue(14);
                const auto offset = slot.address->linear() - registry.block(protocol::BlockId::Efx1).start.linear();
                auto& data = usedRaw.deviceData.rawBlocks.at(protocol::BlockId::Efx1);
                std::copy(encoded.begin(), encoded.end(), data.begin() + offset);
            }
            rejected(usedRaw, "used slot out of range (raw)");
            auto unusedOutOfGenericRange = fixture;
            unusedOutOfGenericRange.deviceData.rawBlocks.clear();
            unusedOutOfGenericRange.deviceData.officialValues["efx1-parameter-10"] = 9999;
            rejected(unusedOutOfGenericRange, "unused slot outside the parameter range");
            auto disagree = fixture;
            disagree.deviceData.officialValues["efx1-parameter-10"] = 5; // raw block says 0
            rejected(disagree, "unused slot: raw and logical value disagree");
            auto noType = fixture;
            noType.deviceData.rawBlocks.clear();
            noType.deviceData.officialValues.erase("efx1-type");
            {
                Rig offline; // EFX type unknown anywhere: a slot value cannot be judged
                require(offline.engine.preflightPatch(noType).has_value(), "slot value accepted without any EFX type");
            }
        }},
        {"G2 3.4 send: an unused EFX slot is never written as a single value", [] {
            auto patch = library::PatchCodec::decode(g2SavedPatchFixture);
            patch.deviceData.rawBlocks.clear(); // logical values only: every value is a single write
            patch.deviceData.includedBlocks.clear();
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            const auto progress = rig.engine.sendToDevice(patch);
            require(!progress.incomplete, "send of a saved patch did not start or broke off");
            const auto& registry = rig.engine.registry();
            const auto writeTo = [&](const std::string& id, int value) {
                const auto& parameter = registry.byId(id);
                return protocol::encodeDt1(protocol::defaultDeviceId, parameter.storedEndpoint->address,
                                           parameter.encodeValue(value));
            };
            // O2/D6 (17 Nov 2026): any DT1 to the address of an unused slot fails, whatever its
            // value (before, only a frame carrying the value 0 was caught).
            const auto sameAddress = [&](const std::vector<std::uint8_t>& frame, const std::string& id) {
                const auto reference = writeTo(id, 0);
                const auto prefix = reference.size() - 2 - registry.byId(id).byteLength(); // drop data, checksum, F7
                return frame.size() == reference.size()
                    && std::equal(reference.begin(), reference.begin() + static_cast<std::ptrdiff_t>(prefix), frame.begin());
            };
            std::size_t usedWrites = 0;
            for (const auto& frame : rig.transport.sent()) {
                for (int slot = 9; slot <= 12; ++slot)
                    require(!sameAddress(frame, "efx1-parameter-" + std::to_string(slot)),
                            "unused EFX1 slot was written as a single value");
                if (frame == writeTo("efx1-parameter-8", 50)) ++usedWrites;
            }
            checkEqual(usedWrites, std::size_t(1), "used EFX1 slot 8 was not written exactly once");
            checkEqual(progress.sentMessages, progress.totalMessages, "progress counts a value that was not sent");
        }},
        {"G2 closing: whole-patch send is locked by default, zero bytes, single writes unaffected", [] {
            studio::midi::FakeMidiTransport transport;
            studio::core::StateStore state;
            studio::diagnostics::SessionLog log;
            studio::diagnostics::CapabilityReport capabilities;
            tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
            require(!engine.patchSendReleased(), "whole-patch send is released by default");
            require(engine.connect("fake-in", "fake-out"), "connect failed");
            transport.inject(Rig::identityReply());
            int guard = 0;
            while (auto pending = engine.pendingRequest()) {
                require(++guard < 30, "read queue did not drain");
                std::vector<std::uint8_t> data(pending->size, 0);
                transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address, data));
            }
            require(engine.writesAllowed(), "precondition: identity not confirmed");
            const auto before = state.snapshot();
            transport.clearSent();
            // A valid patch on a confirmed TB-3: everything else would let it through.
            const auto progress = engine.sendToDevice(fourBlockPatch(engine.registry()));
            checkEqual(transport.writeCount(), std::size_t(0), "locked send wrote MIDI");
            require(transport.sent().empty(), "locked send sent anything at all");
            require(progress.incomplete && progress.sentMessages == 0 && progress.totalMessages == 0 && progress.sentBlocks.empty(),
                    "locked send reports a started transfer");
            for (const auto& [id, value] : state.snapshot())
                require(value.workingValue == before.at(id).workingValue && value.confidence == before.at(id).confidence,
                        ("locked send changed state: " + id).c_str());
            const auto events = log.snapshot();
            require(std::any_of(events.begin(), events.end(), [](const auto& e) {
                        return e.decoded.find("whole-patch send is not released") != std::string::npos;
                    }), "locked send is not logged with its reason");
            // Also locked without a connection (the lock comes first).
            engine.disconnect();
            require(engine.sendToDevice(fourBlockPatch(engine.registry())).incomplete && transport.sent().empty(),
                    "locked send acted while disconnected");
            // The single-value write path is unchanged: one DT1 for one parameter.
            require(engine.connect("fake-in", "fake-out"), "reconnect failed");
            transport.inject(Rig::identityReply());
            guard = 0;
            while (auto pending = engine.pendingRequest()) {
                require(++guard < 30, "read queue did not drain");
                std::vector<std::uint8_t> data(pending->size, 0);
                transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, pending->address, data));
            }
            transport.clearSent();
            require(engine.userSet("patch-decay", 64), "single write refused although only the patch send is locked");
            checkEqual(transport.writeCount(), std::size_t(1), "single write did not send exactly one message");
            // Unlocking is explicit and reversible.
            engine.setPatchSendReleased(true);
            require(engine.patchSendReleased(), "release flag not set");
            engine.setPatchSendReleased(false);
            transport.clearSent();
            require(engine.sendToDevice(fourBlockPatch(engine.registry())).incomplete && transport.sent().empty(),
                    "send acted after the release was taken back");
        }},
        {"C1/F01 inbound queue is bounded and reports overflow", [] {
            Rig rig;
            rig.connectAndRead();
            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 10};
            const std::size_t extra = 7;
            std::thread midiThread([&] {
                for (std::size_t i = 0; i < tb3::engine::Tb3Engine::maxPendingInbound + extra; ++i)
                    rig.transport.inject(deviceCc);
            });
            midiThread.join();
            checkEqual(rig.engine.pendingInboundCount(), tb3::engine::Tb3Engine::maxPendingInbound,
                       "inbound queue exceeded its bound");
            checkEqual(rig.engine.droppedInboundCount(), std::uint64_t(extra), "overflow not counted");
            rig.engine.tick();
            const auto events = rig.log.snapshot();
            require(std::any_of(events.begin(), events.end(), [](const auto& event) {
                        return event.decoded.find("Inbound MIDI overflow: 7") != std::string::npos;
                    }),
                    "overflow was not reported");
        }},
        {"C1/F01 concurrent device DT1 input and UI writes stay consistent", [] {
            // The R2 race was recentDt1Writes_ written by sendParameter (UI thread)
            // while applyDt1 erased it from the MIDI callback. Both now run on the
            // owner thread. Without a sanitizer this is a smoke check; the TSan
            // proof of this path is tracked separately (G1).
            Rig rig;
            rig.connectAndRead();
            const auto& block = rig.engine.registry().block(protocol::BlockId::Distortion);
            const auto& drive = rig.engine.registry().byId("distortion-drive");
            std::atomic<bool> stop {false};
            std::thread midiThread([&] {
                int value = 0;
                for (int sent = 0; sent < 2000 && !stop.load(); ++sent) {
                    std::vector<std::uint8_t> data(block.size, 0);
                    const auto encoded = drive.encodeValue(value);
                    const auto offset = drive.address->linear() - block.start.linear();
                    std::copy(encoded.begin(), encoded.end(), data.begin() + offset);
                    rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, block.start, data));
                    value = (value + 1) % 100;
                }
            });
            for (int i = 0; i < 400; ++i) {
                rig.engine.userSet("distortion-drive", i % 100);
                rig.engine.tick();
            }
            stop.store(true);
            midiThread.join();
            rig.engine.tick();
            checkEqual(rig.engine.pendingInboundCount(), std::size_t(0), "inbound queue not drained after join");
        }},
        {"duplicate observed response does not add history", [] {
            core::StateStore state;
            state.registerParameter("p");
            state.observe("p", 12, core::ValueProvenance::DeviceDt1, core::ObservationScope::Stored);
            const auto before = state.get("p").history.size();
            state.observe("p", 12, core::ValueProvenance::DeviceDt1, core::ObservationScope::Stored);
            checkEqual(state.get("p").history.size(), before, "duplicate response changed state history");
        }},
        {"CC send uses confirmed channel and remains written until device input", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            require(rig.engine.userSet("cutoff", 100), "CC write failed");
            checkEqual(rig.transport.sent().back(), midi::IMidiTransport::Bytes({0xb1, 74, 100}),
                       "CC did not use channel 2");
            auto state = rig.state.get("cutoff");
            checkEqual(state.confidence, core::Confidence::Written, "successful CC send claimed observation");
            checkEqual(state.provenance, core::ValueProvenance::EditorCc, "CC write provenance wrong");
            require(!state.observedDeviceValue, "CC send invented observed device value");

            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 100};
            rig.transport.inject(deviceCc);
            state = rig.state.get("cutoff");
            checkEqual(state.confidence, core::Confidence::Observed, "real incoming CC was not observed");
            checkEqual(state.provenance, core::ValueProvenance::DeviceCc, "incoming CC provenance wrong");
            checkEqual(state.observedDeviceScope, core::ObservationScope::Live, "incoming CC not LIVE");
            require(!state.conflict, "matching device CC created conflict");
        }},
        {"all confirmed performance CC inputs become observed live device values", [] {
            Rig rig;
            rig.connectAndRead();
            const std::array<std::tuple<const char*, std::uint8_t, std::uint8_t>, 6> cases {{
                {"cutoff", 74, 11}, {"resonance", 71, 22}, {"accent", 16, 33},
                {"effect", 17, 44}, {"env-mod-x", 12, 55}, {"env-mod-y", 13, 66}
            }};
            for (const auto& [id, cc, value] : cases) {
                const std::array<std::uint8_t, 3> message {0xb1, cc, value};
                rig.transport.inject(message);
                const auto state = rig.state.get(id);
                checkEqual(state.workingValue, std::optional(static_cast<int>(value)),
                           "DEVICE_CC updated wrong value");
                checkEqual(state.confidence, core::Confidence::Observed,
                           "DEVICE_CC did not become OBSERVED");
                checkEqual(state.provenance, core::ValueProvenance::DeviceCc,
                           "DEVICE_CC provenance missing");
                checkEqual(state.observedDeviceScope, core::ObservationScope::Live,
                           "DEVICE_CC did not become LIVE");
            }
        }},
        {"all confirmed Performance, Tuning and Scatter outputs send CC and remain written", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            const std::array<std::tuple<const char*, std::uint8_t, std::uint8_t>, 9> cases {{
                {"cutoff", 74, 101}, {"resonance", 71, 87}, {"accent", 16, 65},
                {"effect", 17, 73}, {"env-mod-x", 12, 41}, {"env-mod-y", 13, 109},
                {"tuning", 104, 64}, {"scatter-type", 68, 96}, {"scatter-depth", 69, 64}
            }};
            for (const auto& [id, cc, value] : cases) {
                require(rig.engine.userSet(id, value), "confirmed performance write was blocked");
                checkEqual(rig.transport.sent().back(), midi::IMidiTransport::Bytes({0xb1, cc, value}),
                           "confirmed performance write encoded incorrectly");
                const auto state = rig.state.get(id);
                checkEqual(state.confidence, core::Confidence::Written,
                           "successful performance write did not remain WRITTEN");
                checkEqual(state.provenance, core::ValueProvenance::EditorCc,
                           "performance write provenance wrong");
                require(!state.observedDeviceValue, "performance write invented observation");
            }
            checkEqual(rig.transport.writeCount(), std::size_t(9), "wrong number of confirmed CC writes");
        }},
        {"other untested CC outputs remain blocked before transport and state", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            for (const auto* id : {"modulation", "expression"}) {
                require(!rig.engine.canUserSet(id), "untested CC output reported writable");
                require(!rig.engine.userSet(id, 64), "untested CC output was accepted");
                checkEqual(rig.state.get(id).confidence, core::Confidence::Unknown,
                           "blocked write changed parameter state");
            }
            checkEqual(rig.transport.writeCount(), std::size_t(0), "blocked CC write reached transport");
            const auto log = rig.log.exportText(false);
            for (const auto* id : {"modulation", "expression"})
                require(log.find(std::string("Outbound parameter write blocked by capability: ") + id)
                            != std::string::npos,
                        "blocked CC write was not logged");
        }},
        {"CC conflict retains editor intent and device observation provenance", [] {
            Rig rig;
            rig.connectAndRead();
            require(rig.engine.userSet("cutoff", 100), "CC write failed");
            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 90};
            rig.transport.inject(deviceCc);
            const auto state = rig.state.get("cutoff");
            checkEqual(state.intendedValue, std::optional(100), "CC intent lost on conflict");
            checkEqual(state.intendedProvenance, std::optional(core::ValueProvenance::EditorCc),
                       "CC intent provenance lost");
            checkEqual(state.observedDeviceValue, std::optional(90), "CC observation lost on conflict");
            checkEqual(state.observedDeviceProvenance, std::optional(core::ValueProvenance::DeviceCc),
                       "CC observation provenance lost");
            require(state.conflict, "different incoming CC did not create conflict");
        }},
        {"disconnect preserves last device provenance", [] {
            core::StateStore state;
            state.registerParameter("p");
            state.observe("p", 42, core::ValueProvenance::DeviceCc, core::ObservationScope::Live);
            state.markDisconnected();
            const auto retained = state.get("p");
            checkEqual(retained.confidence, core::Confidence::Assumed, "disconnect did not demote knowledge");
            checkEqual(retained.source, core::ValueSource::Device, "disconnect rewrote device source");
            checkEqual(retained.observedDeviceProvenance,
                       std::optional(core::ValueProvenance::DeviceCc), "disconnect lost device provenance");
            checkEqual(retained.observedDeviceScope, core::ObservationScope::Live,
                       "disconnect lost observation scope");
        }},
        {"wrong-channel CC, clock and notes do not change parameter state", [] {
            Rig rig;
            rig.connectAndRead();
            const std::array<std::uint8_t, 3> wrongChannel {0xb0, 74, 99};
            const std::array<std::uint8_t, 1> clock {0xf8};
            const std::array<std::uint8_t, 3> noteOn {0x91, 37, 64};
            rig.transport.inject(wrongChannel);
            rig.transport.inject(clock);
            rig.transport.inject(noteOn);
            checkEqual(rig.state.get("cutoff").confidence, core::Confidence::Unknown,
                       "non-parameter MIDI changed Cutoff state");
            const auto log = rig.log.exportText(false);
            require(log.find("MIDI Clock receiving") != std::string::npos, "clock not routed semantically");
            require(log.find("NOTE_ON channel=2 note=37") != std::string::npos, "note not routed semantically");
        }},
        {"continuous MIDI Clock does not flood the session log or evict diagnostics", [] {
            // G2 2.2 regression: the TB-3 sends F8 continuously over USB. Logging every tick
            // filled the 20000-event session log and discarded identity, read and CC evidence.
            Rig rig;
            rig.connectAndRead();
            const auto countOf = [](const std::string& text, const std::string& needle) {
                std::size_t count = 0;
                for (auto at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) ++count;
                return count;
            };
            const std::array<std::uint8_t, 1> clock {0xf8};
            const std::array<std::uint8_t, 1> start {0xfa};
            const std::array<std::uint8_t, 1> stop {0xfc};
            const std::array<std::uint8_t, 3> deviceCc {0xb1, 74, 33};
            const std::array<std::uint8_t, 3> noteOn {0x91, 37, 64};
            const std::array<std::uint8_t, 3> noteOff {0x81, 37, 0};
            constexpr std::size_t ticks = 3 * 20000; // three times the log capacity
            rig.transport.clearSent();
            for (std::size_t i = 0; i < ticks; ++i) {
                rig.transport.inject(clock);
                if (i == 10) rig.transport.inject(start);
                if (i == 20000) rig.transport.inject(deviceCc);
                if (i == 30000) rig.transport.inject(noteOn);
                if (i == 30001) rig.transport.inject(noteOff);
                if (i == 40000) require(rig.engine.userSet("cutoff", 100), "fake CC write rejected");
                if (i == 59000) rig.transport.inject(stop);
            }
            checkEqual(rig.engine.midiClockCount(), std::uint64_t(ticks), "clock ticks not counted");
            checkEqual(rig.log.droppedCount(), std::uint64_t(0), "MIDI Clock evicted older diagnostics");
            require(rig.log.snapshot().size() < 200, "MIDI Clock still floods the session log");
            const auto log = rig.log.exportText(false);
            checkEqual(countOf(log, "MIDI Clock receiving"), std::size_t(1), "clock not logged exactly once");
            require(log.find("Identity request") != std::string::npos, "identity request evicted");
            require(log.find("Identity reply: Roland TB-3 confirmed") != std::string::npos, "identity reply evicted");
            require(log.find("DEVICE_CC channel=2 controller=74") != std::string::npos, "device CC not logged");
            require(log.find("NOTE_ON channel=2 note=37") != std::string::npos, "note on not logged");
            require(log.find("NOTE_OFF channel=2 note=37") != std::string::npos, "note off not logged");
            checkEqual(countOf(log, "MIDI Realtime"), std::size_t(2), "start/stop realtime not logged");
            // Every outgoing message is still logged, also while the clock runs.
            const auto events = rig.log.snapshot();
            const auto outputs = static_cast<std::size_t>(std::count_if(events.begin(), events.end(),
                [](const auto& event) { return event.direction == diagnostics::Direction::Output; }));
            require(!rig.transport.sent().empty(), "fake CC write did not reach the transport");
            require(outputs >= rig.transport.sent().size(), "outgoing MIDI not fully logged");
            for (const auto& bytes : rig.transport.sent())
                require(std::any_of(events.begin(), events.end(), [&](const auto& event) {
                    return event.direction == diagnostics::Direction::Output && event.bytes == bytes;
                }), "an outgoing message is missing from the session log");
            // Disconnect reports the count once; the next connection starts counting again.
            rig.engine.disconnect();
            const auto afterDisconnect = rig.log.exportText(false);
            require(afterDisconnect.find("MIDI Clock: " + std::to_string(ticks) + " F8 tick(s) received")
                        != std::string::npos, "clock summary missing after disconnect");
            checkEqual(rig.engine.midiClockCount(), std::uint64_t(0), "clock count survived disconnect");
            rig.connectAndRead();
            rig.transport.inject(clock);
            checkEqual(countOf(rig.log.exportText(false), "MIDI Clock receiving"), std::size_t(2),
                       "first clock tick of a new connection not logged");
        }},
        {"controller RQ1-style DT1 is not accepted as stored or live state", [] {
            Rig rig;
            rig.connectAndRead();
            const auto& cutoff = rig.engine.registry().byId("cutoff");
            rig.transport.inject(protocol::encodeDt1(protocol::defaultDeviceId, *cutoff.address,
                                                     cutoff.encodeValue(64)));
            const auto state = rig.state.get("cutoff");
            checkEqual(state.confidence, core::Confidence::Unknown,
                       "semantically invalid controller DT1 became observed state");
        }},
        {"parameter endpoints preserve per-direction hardware evidence", [] {
            protocol::ParameterRegistry registry;
            const auto& cutoff = registry.byId("cutoff");
            require(cutoff.liveEndpoint.has_value(), "Cutoff live endpoint missing");
            checkEqual(cutoff.liveEndpoint->channel, std::uint8_t(2), "Cutoff channel wrong");
            checkEqual(cutoff.liveEndpoint->deviceToHost, core::CapabilityStatus::Available,
                       "Cutoff input evidence missing");
            checkEqual(cutoff.liveEndpoint->hostToDevice, core::CapabilityStatus::Available,
                       "Cutoff output evidence missing");
            checkEqual(cutoff.storedEndpoint->read, core::CapabilityStatus::Unavailable,
                       "controller RQ1 was treated as readable state");

            const auto& resonance = registry.byId("resonance");
            checkEqual(resonance.liveEndpoint->deviceToHost, core::CapabilityStatus::Available,
                       "Resonance input evidence missing");
            checkEqual(resonance.liveEndpoint->hostToDevice, core::CapabilityStatus::Available,
                       "confirmed Resonance output evidence missing");
            checkEqual(resonance.liveEndpoint->echo, core::CapabilityStatus::Unavailable,
                       "confirmed Resonance non-echo evidence missing");
            for (const auto* id : {"accent", "env-mod-x", "env-mod-y"}) {
                const auto& endpoint = *registry.byId(id).liveEndpoint;
                checkEqual(endpoint.hostToDevice, core::CapabilityStatus::Available,
                           "confirmed Performance output evidence missing");
                checkEqual(endpoint.echo, core::CapabilityStatus::Unavailable,
                           "confirmed Performance non-echo evidence missing");
            }
            const auto& tuning = *registry.byId("tuning").liveEndpoint;
            checkEqual(tuning.deviceToHost, core::CapabilityStatus::Untested,
                       "Tuning input capability was inferred from the output test");
            checkEqual(tuning.hostToDevice, core::CapabilityStatus::Available,
                       "confirmed Tuning output evidence missing");
            checkEqual(tuning.echo, core::CapabilityStatus::Unavailable,
                       "confirmed Tuning non-echo evidence missing");
            for (const auto* id : {"scatter-type", "scatter-depth"}) {
                const auto& endpoint = *registry.byId(id).liveEndpoint;
                checkEqual(endpoint.deviceToHost, core::CapabilityStatus::Unavailable,
                           "Scatter output evidence was incorrectly promoted to hardware input mapping");
                checkEqual(endpoint.hostToDevice, core::CapabilityStatus::Available,
                           "confirmed Scatter output evidence missing");
                checkEqual(endpoint.echo, core::CapabilityStatus::Unavailable,
                           "confirmed Scatter non-echo evidence missing");
            }

            const auto& drive = registry.byId("distortion-drive");
            checkEqual(drive.storedEndpoint->read, core::CapabilityStatus::Available,
                       "Distortion read evidence missing");
            checkEqual(drive.storedEndpoint->write, core::CapabilityStatus::Available,
                       "Distortion Drive write evidence missing");
            checkEqual(drive.storedEndpoint->verify, core::CapabilityStatus::Available,
                       "Distortion Drive verify evidence missing");
            checkEqual(registry.byId("distortion-tone").storedEndpoint->write,
                       core::CapabilityStatus::Untested, "untested DT1 write was promoted");
        }},
        {"ENV MOD axes are independent state values in one logical presentation control", [] {
            Rig rig;
            rig.connectAndRead();
            const std::array<std::uint8_t, 3> xMessage {0xb1, 12, 17};
            rig.transport.inject(xMessage);
            checkEqual(rig.state.get("env-mod-x").workingValue, std::optional(17), "ENV X not updated");
            checkEqual(rig.state.get("env-mod-y").confidence, core::Confidence::Unknown,
                       "ENV X invented a simultaneous Y value");
            const std::array<std::uint8_t, 3> yMessage {0xb1, 13, 93};
            rig.transport.inject(yMessage);
            checkEqual(rig.state.get("env-mod-x").workingValue, std::optional(17), "ENV Y overwrote X");
            checkEqual(rig.state.get("env-mod-y").workingValue, std::optional(93), "ENV Y not updated");

            const auto items = rig.engine.presentation().section(protocol::PresentationSection::Performance);
            const auto find = [&](const char* id) -> const protocol::PresentationItem& {
                const auto it = std::find_if(items.begin(), items.end(),
                    [&](const auto& item) { return item.parameter == id; });
                if (it == items.end()) throw std::runtime_error("ENV presentation item missing");
                return *it;
            };
            const auto& x = find("env-mod-x");
            const auto& y = find("env-mod-y");
            checkEqual(x.logicalControl, std::optional<std::string>("env-mod-xy"), "ENV X group missing");
            checkEqual(y.logicalControl, x.logicalControl, "ENV axes not grouped together");
            checkEqual(x.dimension, std::optional(protocol::ControlDimension::X), "ENV X dimension missing");
            checkEqual(y.dimension, std::optional(protocol::ControlDimension::Y), "ENV Y dimension missing");
        }},
        {"disconnect retains edits and reconnect does not resend", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.simulateDisconnect();
            rig.engine.userSet("cutoff", 77);
            const auto local = rig.state.get("cutoff");
            require(local.pending && local.workingValue == 77, "offline edit not pending");
            require(rig.engine.reconnect(), "reconnect failed");
            checkEqual(rig.transport.writeCount(), std::size_t(0), "pending change auto-sent");
            checkEqual(rig.state.get("cutoff").intendedValue, std::optional(77), "pending intent lost");
        }},
        {"incomplete send marks only completed prefix", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            rig.transport.disconnectAfterSuccessfulSends(2);
            const auto progress = rig.engine.sendToDevice(fourBlockPatch(rig.engine.registry()));
            require(progress.incomplete && !progress.complete, "partial send reported complete");
            checkEqual(progress.sentBlocks.size(), std::size_t(2), "wrong completed block count");
            checkEqual(progress.verifiedBlocks.size(), std::size_t(0), "unsolicited verification claimed");
        }},
        {"unexpected response remains correlated and logged", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            const auto& wrongBlock = rig.engine.registry().block(protocol::BlockId::Efx2);
            rig.transport.inject(protocol::encodeDt1(0x10, wrongBlock.start, std::vector<std::uint8_t>(wrongBlock.size, 0)));
            require(rig.engine.pendingRequest().has_value(), "unexpected response consumed request");
            require(rig.log.exportText(false).find("request=") != std::string::npos, "request id not logged");
        }},
        {"wrong response length cannot complete a request", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            const auto pending = rig.engine.pendingRequest();
            require(pending.has_value(), "initial request missing");
            rig.transport.inject(protocol::encodeDt1(0x10, pending->address, std::vector<std::uint8_t>{0}));
            require(rig.engine.pendingRequest().has_value(), "wrong-length response consumed request");
            require(rig.log.exportText(false).find("Unexpected DT1") != std::string::npos, "unexpected length not logged");
        }},
        {"read timeout retries are bounded and never write", [] {
            Rig rig;
            require(rig.engine.connect("fake-in", "fake-out"), "connect failed");
            for (int attempt = 0; attempt <= rig.engine.timingPolicy().readRetries; ++attempt) {
                const auto pending = rig.engine.pendingRequest();
                require(pending.has_value(), "request vanished before retry budget");
                rig.engine.tick(pending->deadline + std::chrono::milliseconds(1));
            }
            checkEqual(rig.transport.writeCount(), std::size_t(0), "timeout path wrote MIDI");
            require(rig.log.exportText(false).find("Timeout request=") != std::string::npos, "timeout not logged");
        }},
        {"monitor log export stays bounded while idle MIDI Clock grows the session log", [] {
            // Regression: the 10 Hz GUI refresh re-exported the whole log, which grows with every
            // inbound F8. The bounded export must not depend on how long the connection has been idle.
            const auto countLines = [](const std::string& value) {
                return static_cast<std::size_t>(std::count(value.begin(), value.end(), '\n'));
            };
            const auto clock = [](std::size_t index) {
                return diagnostics::MidiEvent{core::TimePoint{}, diagnostics::Direction::Input, {0xF8},
                                              "MIDI Clock #" + std::to_string(index), std::nullopt};
            };
            constexpr std::size_t tail = 200;
            diagnostics::SessionLog shortLog;
            diagnostics::SessionLog longLog;
            for (std::size_t i = 0; i < 1000; ++i) shortLog.add(clock(i + 99000));
            for (std::size_t i = 0; i < 100000; ++i) longLog.add(clock(i));

            const auto bounded = longLog.exportText(false, tail);
            checkEqual(countLines(bounded), tail, "bounded export is not limited to the newest events");
            require(bounded.find("MIDI Clock #99800\n") != std::string::npos, "oldest retained event missing");
            require(bounded.find("MIDI Clock #99799\n") == std::string::npos, "event older than the tail exported");
            require(bounded.size() >= std::string("MIDI Clock #99999\n").size()
                        && bounded.compare(bounded.size() - 18, 18, "MIDI Clock #99999\n") == 0,
                    "newest event is not last");
            checkEqual(bounded, shortLog.exportText(false, tail), "bounded export depends on total log length");
            // C1-02/F02: the session log itself is bounded; the full export holds at
            // most the capacity plus one line stating how many older events were dropped.
            const auto full = longLog.exportText(false);
            require(countLines(full) <= longLog.capacity() + 1, "full diagnostics export is unbounded");
            require(full.find(std::to_string(longLog.droppedCount()) + " older event(s) discarded") != std::string::npos,
                    "full export hides dropped events");
            checkEqual(static_cast<std::uint64_t>(longLog.snapshot().size()) + longLog.droppedCount(),
                       std::uint64_t(100000), "dropped events not counted exactly");
            checkEqual(shortLog.exportText(true, 5000), shortLog.exportText(true), "tail larger than log changed export");
            const auto before = shortLog.revision();
            shortLog.add(clock(0));
            require(shortLog.revision() != before, "add did not change the log revision");
            const auto afterAdd = shortLog.revision();
            require(shortLog.revision() == afterAdd, "revision changed without a log change");
            shortLog.clear();
            require(shortLog.revision() != afterAdd, "clear did not change the log revision");
            require(longLog.exportText(false, 0).empty(), "zero-event export was not empty");
        }},
        {"patch codec roundtrips metadata separately from device data", [] {
            library::Patch patch;
            patch.metadata = {"acid-1", "Acid One", {"acid", "live"}, true, "Bass", "note", "Software", "a", "b"};
            patch.deviceData.officialValues["distortion-drive"] = 42;
            patch.deviceData.performanceSnapshot["cutoff"] = 91;
            patch.deviceData.rawBlocks[protocol::BlockId::Distortion] = std::vector<std::uint8_t>(7, 1);
            patch.completeness = library::Completeness::Complete;
            const auto encoded = library::PatchCodec::encode(patch);
            require(encoded.find("\"extended\"") == std::string::npos,
                    "official-only patch was forcibly migrated to Extended format");
            const auto decoded = library::PatchCodec::decode(encoded);
            checkEqual(decoded.metadata.name, patch.metadata.name, "metadata lost");
            checkEqual(decoded.deviceData.officialValues, patch.deviceData.officialValues, "device data lost");
            checkEqual(decoded.deviceData.performanceSnapshot, patch.deviceData.performanceSnapshot, "performance data lost");
            require(!decoded.extended.has_value(), "official-only patch invented Extended data");
        }},
        {"patch codec roundtrips optional versioned Extended data", [] {
            library::Patch patch;
            patch.metadata = {"extended-fixture", "Extended Fixture", {}, false, {}, {}, "Test", {}, {}};
            patch.deviceData.officialValues["distortion-drive"] = 12;
            patch.extended = library::ExtendedDeviceData {};
            patch.extended->values["test-only-re-parameter"] = 37;
            const auto encoded = library::PatchCodec::encode(patch);
            require(encoded.find("\"extended\"") != std::string::npos
                        && encoded.find("\"protocolVersion\":1") != std::string::npos,
                    "Extended patch section or protocol version missing");
            const auto decoded = library::PatchCodec::decode(encoded);
            require(decoded.extended.has_value(), "Extended patch data was dropped");
            checkEqual(decoded.extended->protocolVersion, library::extendedProtocolVersion,
                       "Extended patch protocol version changed");
            checkEqual(decoded.extended->values, patch.extended->values,
                       "Extended patch values did not roundtrip");

            patch.extended->protocolVersion = library::extendedProtocolVersion + 1;
            throws([&] { (void) library::PatchCodec::decode(library::PatchCodec::encode(patch)); },
                   "unsupported Extended patch protocol was accepted");
        }},
        {"Extended patch data is inert while disabled and enabled writes remain verified-only", [] {
            Rig rig;
            rig.connectAndRead();
            rig.transport.clearSent();
            library::Patch patch;
            patch.metadata.id = "re-inert";
            patch.metadata.name = "RE inert fixture";
            patch.extended = library::ExtendedDeviceData {};
            patch.extended->values["test-only-re-parameter"] = 64;
            patch.extended->values["extended-lfo-retrigger"] = 1;
            const auto beforeSize = rig.state.snapshot().size();
            const auto beforeCutoff = rig.state.get("cutoff");
            rig.engine.loadPreset(patch);
            checkEqual(rig.state.snapshot().size(), beforeSize,
                       "disabled Extended patch changed the canonical state shape");
            checkEqual(rig.state.get("cutoff").workingValue, beforeCutoff.workingValue,
                       "disabled Extended patch mutated official state");
            checkEqual(rig.state.get("extended-lfo-retrigger").confidence, core::Confidence::Unknown,
                       "disabled Extended patch applied verified RE data locally");
            const auto disabledSend = rig.engine.sendToDevice(patch);
            require(disabledSend.complete && !disabledSend.incomplete
                        && disabledSend.totalMessages == 0 && rig.transport.sent().empty(),
                    "disabled Extended patch produced a device write");

            rig.engine.setExtendedLayerEnabled(true);
            rig.engine.loadPreset(patch);
            checkEqual(rig.state.get("extended-lfo-retrigger").workingValue, std::optional(1),
                       "enabled Extended patch did not load verified RE data");
            const auto enabledSend = rig.engine.sendToDevice(patch);
            require(enabledSend.complete && enabledSend.totalMessages == 1 && enabledSend.sentMessages == 1,
                    "verified Extended patch write was not narrowly gated");
            checkEqual(rig.transport.sent().size(), std::size_t(1),
                       "unknown or read-only Extended patch data produced a write");
            const auto& retrigger = rig.engine.registry().byId("extended-lfo-retrigger");
            checkEqual(rig.transport.sent().front(),
                       protocol::encodeDt1(protocol::defaultDeviceId, *retrigger.address,
                                           std::array<std::uint8_t, 1>{1}),
                       "enabled Extended patch sent anything other than verified LFO Retrigger");
        }},
        {"working state autosave survives restart without MIDI", [] {
            const auto root = freshDirectory("autosave");
            Rig first;
            first.state.setIntended("cutoff", 72, core::ValueSource::Application, false);
            library::PatchLibrary library(root);
            library.saveRecovery(library::captureRecovery(first.state, first.engine.registry(), false));
            Rig restarted;
            library::PatchLibrary reopened(root);
            const auto load = reopened.loadRecovery();
            require(load.status == library::RecoveryStatus::Restored && load.snapshot, "autosave not restored");
            restarted.engine.restoreRecovery(*load.snapshot);
            checkEqual(restarted.state.get("cutoff").workingValue, std::optional(72), "autosaved edit lost");
            require(restarted.transport.sent().empty(), "restore produced MIDI");
            std::filesystem::remove_all(root);
        }},
        {"E1/MVP library search finds name and tags, filters tag and favorites; compare lists only differences", [] {
            const auto root = freshDirectory("e1-mvp");
            library::PatchLibrary library(root);
            const auto make = [](std::string id, std::string name, std::set<std::string> tags, bool favorite, int drive) {
                library::Patch patch;
                patch.metadata.id = std::move(id);
                patch.metadata.name = std::move(name);
                patch.metadata.tags = std::move(tags);
                patch.metadata.favorite = favorite;
                patch.deviceData.officialValues["distortion-drive"] = drive;
                return patch;
            };
            library.save(make("acid", "Acid Line", {"bass", "squelch"}, true, 10));
            library.save(make("pad", "Soft Pad", {"ambient"}, false, 20));
            library.save(make("lead", "Lead", {"bass"}, false, 30));
            const auto names = [](const std::vector<library::Patch>& patches) {
                std::string out;
                for (const auto& p : patches) out += p.metadata.name + ";";
                return out;
            };
            checkEqual(names(library.search("")), std::string("Acid Line;Lead;Soft Pad;"), "empty search not all, sorted");
            checkEqual(names(library.search("soft")), std::string("Soft Pad;"), "name search");
            checkEqual(names(library.search("SQUELCH")), std::string("Acid Line;"), "tag text not searchable");
            checkEqual(names(library.search("", std::string("bass"))), std::string("Acid Line;Lead;"), "tag filter");
            checkEqual(names(library.search("", std::nullopt, true)), std::string("Acid Line;"), "favorites filter");
            checkEqual(names(library.search("lead", std::string("bass"), true)), std::string(""), "combined filters");
            // The recovery file is never listed as a patch.
            library.saveRecovery({});
            checkEqual(library.search("").size(), std::size_t {3}, "recovery file listed in the library");
            // E1b/S3: a defective patch file is reported (independent of filters), not skipped silently.
            require(library.searchReport("").unreadable.empty(), "S3: valid library reports unreadable files");
            { std::ofstream broken(root / "broken.tb3patch", std::ios::binary); broken << "{\"schema\":"; }
            const auto report = library.searchReport("soft", std::nullopt, true);
            require(report.unreadable.size() == 1 && report.unreadable.front().path.filename() == "broken.tb3patch"
                        && !report.unreadable.front().error.empty(),
                    "S3: defective patch file not reported");
            checkEqual(library.search("").size(), std::size_t {3}, "S3: defective file changed the valid results");

            core::StateStore state;
            state.registerParameter("distortion-drive");
            state.registerParameter("distortion-tone");
            auto patch = make("x", "X", {}, false, 10);
            patch.deviceData.officialValues["distortion-tone"] = 5;
            state.setFromPreset("distortion-drive", 10);
            auto differences = library::compare(patch, state);
            checkEqual(differences.size(), std::size_t {1}, "compare listed equal values or missed the unknown one");
            checkEqual(differences.front().parameter, std::string("distortion-tone"), "compare wrong parameter");
            require(!differences.front().currentValue, "unknown working value invented");
            checkEqual(differences.front().currentConfidence, core::Confidence::Unknown, "compare trust wrong");
            std::filesystem::remove_all(root);
        }},
        {"C3/F07 R10: injected I/O failure at every save stage reports an error and keeps the predecessor", [] {
            const auto root = freshDirectory("f07-inject");
            library::PatchLibrary library(root);
            library::Patch original;
            original.metadata.id = "lead";
            original.metadata.name = "Lead v1";
            library.save(original);
            const auto target = root / "lead.tb3patch";
            const auto before = fileText(target);
            require(!before.empty(), "initial save wrote nothing");
            for (const auto stage : {library::SaveStage::Prepare, library::SaveStage::Open, library::SaveStage::Write,
                                     library::SaveStage::Flush, library::SaveStage::Close, library::SaveStage::Verify,
                                     library::SaveStage::Replace}) {
                library.setFaultInjectorForTesting([stage](library::SaveStage current) { return current != stage; });
                auto changed = original;
                changed.metadata.name = "Lead v2";
                bool reported = false;
                try {
                    library.replace(library.verify(target, {}), changed);
                } catch (const library::SaveError& error) {
                    reported = error.stage() == stage;
                }
                require(reported, "a failed save stage returned normally (would show Saved)");
                require(fileText(target) == before, "failed save changed the previous patch file");
                require(fileNames(root) == std::set<std::string>({"lead.tb3patch"}), "failed save left a temporary file");
            }
            library.setFaultInjectorForTesting({});
            checkEqual(library.load("lead").metadata.name, std::string("Lead v1"), "predecessor no longer loads");
            std::filesystem::remove_all(root);
        }},
        {"C3/F07: real file-system errors (read-only target, directory in the way, no library dir) never report success", [] {
            const auto root = freshDirectory("f07-real");
            library::PatchLibrary library(root);
            library::Patch patch;
            patch.metadata.id = "bass";
            patch.metadata.name = "Bass v1";
            library.save(patch);
            const auto target = root / "bass.tb3patch";
            const auto before = fileText(target);
            patch.metadata.name = "Bass v2";
#ifdef _WIN32
            // Windows: a read-only target cannot be replaced (MoveFileEx: access denied).
            std::filesystem::permissions(target, std::filesystem::perms::owner_write | std::filesystem::perms::group_write
                                                     | std::filesystem::perms::others_write,
                                         std::filesystem::perm_options::remove);
            throws([&] { library.replace(library.verify(target, {}), patch); }, "replace over a read-only file reported success");
            std::filesystem::permissions(target, std::filesystem::perms::owner_write, std::filesystem::perm_options::add);
            require(fileText(target) == before, "failed save over a read-only file changed it");
            require(fileNames(root) == std::set<std::string>({"bass.tb3patch", "Trash"}), "read-only failure left a temporary file or lost the backup");
#endif
            // A directory occupies the target name.
            std::filesystem::create_directories(root / "blocked.tb3patch");
            library::Patch blocked;
            blocked.metadata.id = "blocked";
            blocked.metadata.name = "Blocked";
            throws([&] { library.save(blocked); }, "save onto a directory reported success");
            require(std::filesystem::is_directory(root / "blocked.tb3patch"), "blocking directory was replaced");
            require(fileNames(root) == std::set<std::string>({"bass.tb3patch", "blocked.tb3patch", "Trash"}),
                    "failed save onto a directory left a temporary file");
            // The library location is a file, not a directory.
            const auto notADirectory = root / "not-a-directory";
            writeText(notADirectory, "x");
            library::PatchLibrary broken(notADirectory);
            bool prepareFailed = false;
            try { broken.save(blocked); } catch (const library::SaveError& error) { prepareFailed = error.stage() == library::SaveStage::Prepare; }
            require(prepareFailed, "save into an unusable library location was not reported as a prepare error");
            require(fileText(notADirectory) == "x", "failed save touched the file in the library location");
            // A digest-checked replace still works and leaves no temporary file.
            library.replace(library.verify(target, {}), patch);
            checkEqual(library.load("bass").metadata.name, std::string("Bass v2"), "atomic overwrite did not commit");
            std::filesystem::remove_all(root);
        }},
        {"C3/F08 R09: recovery keeps pending, intent, reference and dirty; restores ASSUMED; no MIDI on restore or connect", [] {
            const auto root = freshDirectory("f08-r09");
            Rig before;
            const auto& registry = before.engine.registry();
            const protocol::ParameterDefinition* other = nullptr;
            for (const auto& parameter : registry.all())
                if (parameter.protocol == core::ProtocolClass::Official && parameter.cc && parameter.id != "cutoff") { other = &parameter; break; }
            require(other != nullptr, "no second official CC parameter in the registry");
            before.state.setFromPreset("cutoff", 10);
            before.state.setIntended("cutoff", 42, core::ValueSource::Application, false); // offline edit
            before.state.observe(other->id, other->rawMin, core::ValueProvenance::DeviceCc, core::ObservationScope::Live);
            library::PatchLibrary library(root);
            library.saveRecovery(library::captureRecovery(before.state, registry, false, "lead", "Lead"));

            Rig after;
            library::PatchLibrary reopened(root);
            const auto load = reopened.loadRecovery();
            require(load.status == library::RecoveryStatus::Restored && !load.legacy && load.snapshot, "recovery not loaded");
            checkEqual(load.snapshot->referenceId, std::string("lead"), "reference patch lost");
            after.engine.restoreRecovery(*load.snapshot);
            const auto cutoff = after.state.get("cutoff");
            checkEqual(cutoff.workingValue, std::optional(42), "recovered working value lost");
            checkEqual(cutoff.intendedValue, std::optional(42), "recovered intent lost");
            checkEqual(cutoff.presetReferenceValue, std::optional(10), "recovered reference lost");
            require(cutoff.pending && cutoff.dirty, "R09: pending/dirty lost on restore");
            require(cutoff.confidence == core::Confidence::Assumed && cutoff.source != core::ValueSource::Preset,
                    "R09: recovered edit restored as a preset value");
            const auto observedBefore = after.state.get(other->id);
            require(observedBefore.confidence == core::Confidence::Assumed && !observedBefore.observedDeviceValue
                        && !observedBefore.pending,
                    "old device observation restored as fresh OBSERVED");
            require(after.transport.sent().empty(), "restore sent MIDI");
            // Connecting afterwards reads only; the recovered intent is not replayed.
            after.connectAndRead();
            require(onlyReadsSent(after.transport.sent(), registry), "recovered intent was replayed to the device");
            // A differing device read may flag a conflict, but the user's intent is retained, not overwritten.
            checkEqual(after.state.get("cutoff").intendedValue, std::optional(42), "connect discarded the recovered intent");
            std::filesystem::remove_all(root);
        }},
        {"C3/F08 R12: truncated or defective recovery is isolated, never thrown, and the next start is clean", [] {
            const auto root = freshDirectory("f08-r12");
            Rig rig;
            rig.state.setIntended("cutoff", 55, core::ValueSource::Application, false);
            library::PatchLibrary library(root);
            library.saveRecovery(library::captureRecovery(rig.state, rig.engine.registry(), false));
            const auto full = fileText(library.recoveryPath());
            const auto truncated = full.substr(0, full.size() / 2);
            writeText(library.recoveryPath(), truncated);
            library::RecoveryLoad load;
            try { load = library.loadRecovery(); } catch (const std::exception&) { throw std::runtime_error("R12: defective recovery threw"); }
            require(load.status == library::RecoveryStatus::Corrupt && !load.snapshot && !load.error.empty(),
                    "truncated recovery not reported as corrupt");
            require(!std::filesystem::exists(library.recoveryPath()), "defective recovery left in place");
            require(!load.quarantinedAs.empty() && fileText(load.quarantinedAs) == truncated,
                    "defective recovery not kept aside for diagnosis");
            require(library.loadRecovery().status == library::RecoveryStatus::None, "next start not clean after quarantine");

            // Legacy autosave (pre-C3 patch format), truncated: same controlled path.
            writeText(library.legacyRecoveryPath(), "{\n  \"schema\":1,\n  \"metadata\":{\"id\":\"working-st");
            const auto legacy = library.loadRecovery();
            require(legacy.status == library::RecoveryStatus::Corrupt && !std::filesystem::exists(library.legacyRecoveryPath()),
                    "truncated legacy autosave not isolated");

            // Parseable but invalid values: rejected as a whole, nothing changed.
            // The valid entry sorts before the invalid one, so a non-atomic restore would apply it.
            std::vector<const protocol::ParameterDefinition*> official;
            for (const auto& parameter : rig.engine.registry().all())
                if (parameter.protocol == core::ProtocolClass::Official) official.push_back(&parameter);
            std::sort(official.begin(), official.end(), [](const auto* a, const auto* b) { return a->id < b->id; });
            require(official.size() >= 2, "registry has fewer than two official parameters");
            library::RecoverySnapshot invalid;
            invalid.parameters[official[0]->id] = library::RecoveredParameter {official[0]->rawMin, std::nullopt, std::nullopt, false};
            invalid.parameters[official[1]->id] = library::RecoveredParameter {official[1]->rawMax + 1000, std::nullopt, std::nullopt, false};
            Rig fresh;
            throws([&] { fresh.engine.restoreRecovery(invalid); }, "out-of-range recovery value accepted");
            require(!fresh.state.get(official[0]->id).workingValue, "rejected recovery changed an earlier value");
            require(fresh.transport.sent().empty(), "rejected recovery sent MIDI");
            library.saveRecovery(invalid);
            const auto aside = library.quarantineRecovery();
            require(!aside.empty() && !std::filesystem::exists(library.recoveryPath()), "rejected recovery not moved aside");
            std::filesystem::remove_all(root);
        }},
        {"C3/F08: legacy autosave restores values as reference only; a new recovery supersedes it", [] {
            const auto root = freshDirectory("f08-legacy");
            library::PatchLibrary library(root);
            library::Patch legacy;
            legacy.metadata.id = "working-state";
            legacy.metadata.name = "Working State";
            legacy.deviceData.performanceSnapshot["cutoff"] = 33;
            writeText(library.legacyRecoveryPath(), library::PatchCodec::encode(legacy));
            const auto load = library.loadRecovery();
            require(load.status == library::RecoveryStatus::Restored && load.legacy, "legacy autosave not recognised");
            Rig rig;
            rig.engine.restoreRecovery(*load.snapshot);
            const auto cutoff = rig.state.get("cutoff");
            require(cutoff.workingValue == std::optional(33) && !cutoff.pending && !cutoff.dirty
                        && cutoff.confidence == core::Confidence::Assumed,
                    "legacy autosave not restored as unconfirmed reference value");
            library.saveRecovery(library::captureRecovery(rig.state, rig.engine.registry(), false));
            require(!std::filesystem::exists(library.legacyRecoveryPath()), "superseded legacy autosave kept as stale fallback");
            std::filesystem::remove_all(root);
        }},
        {"C3/F08: autosave loss boundary and crash during autosave keep the last valid recovery", [] {
            static_assert(library::autosaveInterval == std::chrono::seconds(5), "documented loss boundary changed");
            const auto root = freshDirectory("f08-boundary");
            Rig rig;
            library::PatchLibrary library(root);
            rig.state.setIntended("cutoff", 30, core::ValueSource::Application, false);
            library.saveRecovery(library::captureRecovery(rig.state, rig.engine.registry(), false));
            // A change after the last autosave, then abrupt process loss: inside the boundary, may be lost.
            rig.state.setIntended("cutoff", 31, core::ValueSource::Application, false);
            // The next autosave is interrupted while replacing the file (crash window).
            library.setFaultInjectorForTesting([](library::SaveStage stage) { return stage != library::SaveStage::Replace; });
            throws([&] { library.saveRecovery(library::captureRecovery(rig.state, rig.engine.registry(), false)); },
                   "interrupted autosave reported success");
            library::PatchLibrary restarted(root);
            const auto load = restarted.loadRecovery();
            require(load.status == library::RecoveryStatus::Restored, "interrupted autosave destroyed the last recovery");
            checkEqual(load.snapshot->parameters.at("cutoff").working, 30, "recovery is not the last committed autosave");
            require(fileNames(root) == std::set<std::string>({"working-state.tb3recovery"}), "interrupted autosave left a temporary file");
            std::filesystem::remove_all(root);
        }},
        {"E1b/R08 AC5 decision A: a partial load leaves no foreign dirty rest and invents no value", [] {
            Rig rig;
            // Local edits before the load: resonance and accent are not in the patch.
            rig.state.setIntended("resonance", 77, core::ValueSource::Application, false);
            rig.state.setIntended("accent", 12, core::ValueSource::Application, false);
            require(rig.state.get("resonance").dirty && rig.state.get("accent").dirty, "precondition: edits not dirty");
            library::Patch partial;
            partial.metadata.id = "partial";
            partial.metadata.name = "Partial";
            partial.deviceData.performanceSnapshot["cutoff"] = 10;
            rig.engine.loadPreset(partial);
            require(rig.transport.sent().empty(), "R08: load sent MIDI");
            for (const auto& [id, value] : rig.state.snapshot())
                require(!value.dirty, ("R08: dirty rest after partial load: " + id).c_str());
            const auto cutoff = rig.state.get("cutoff");
            require(cutoff.workingValue == std::optional(10) && cutoff.presetReferenceValue == std::optional(10)
                        && cutoff.confidence == core::Confidence::Assumed && !cutoff.outsideReference,
                    "R08: contained value is not the clean ASSUMED patch value");
            auto resonance = rig.state.get("resonance");
            require(resonance.workingValue == std::optional(77) && resonance.outsideReference
                        && !resonance.presetReferenceValue && resonance.pending
                        && resonance.intendedValue == std::optional(77),
                    "R08: value outside the patch lost its working value or intent, or got a reference");
            require(!rig.state.get("patch-decay").workingValue, "R08: load invented a value for an unknown parameter");
            // A device observation is no local change; a later local edit is.
            rig.state.observe("accent", 20, core::ValueProvenance::DeviceCc, core::ObservationScope::Live);
            require(!rig.state.get("accent").dirty, "R08: device observation outside the patch made it dirty");
            rig.state.setIntended("resonance", 78, core::ValueSource::Application, false);
            require(rig.state.get("resonance").dirty, "R08: local edit after load not dirty");
            // Recovery keeps the clean outside-reference state across restart.
            const auto snapshot = library::captureRecovery(rig.state, rig.engine.registry(), false, "partial", "Partial");
            const auto decoded = library::RecoveryCodec::decode(library::RecoveryCodec::encode(snapshot));
            Rig restarted;
            restarted.engine.restoreRecovery(decoded);
            require(!restarted.state.get("accent").dirty && restarted.state.get("accent").outsideReference,
                    "R08: recovery made a clean outside value dirty");
            require(restarted.state.get("resonance").dirty, "R08: recovery lost a pending local edit outside the patch");
            require(!restarted.state.get("cutoff").dirty && !restarted.state.get("cutoff").outsideReference,
                    "R08: recovery changed a referenced value");
            // A committed save makes the saved values the reference again.
            auto saved = rig.engine.captureCurrentPatch("partial-2", "Partial 2");
            rig.engine.adoptSavedReference(saved);
            require(!rig.state.get("resonance").outsideReference && !rig.state.get("resonance").dirty,
                    "R08: save did not reference a value outside the old patch");
        }},
        {"C3/F09: a committed save becomes the reference; intent and confidence stay", [] {
            const auto root = freshDirectory("f09-ref");
            Rig rig;
            library::Patch loaded;
            loaded.metadata.id = "lead";
            loaded.metadata.name = "Lead";
            loaded.deviceData.performanceSnapshot["cutoff"] = 10;
            rig.engine.loadPreset(loaded);
            rig.state.setIntended("cutoff", 20, core::ValueSource::Application, false);
            require(rig.state.get("cutoff").dirty, "edit after load not dirty");
            library::PatchLibrary library(root);
            auto saved = rig.engine.captureCurrentPatch("lead-2", "Lead 2");
            // A failed save must not move the reference.
            library.setFaultInjectorForTesting([](library::SaveStage stage) { return stage != library::SaveStage::Write; });
            throws([&] { library.save(saved); }, "failed save reported success");
            require(rig.state.get("cutoff").dirty && rig.state.get("cutoff").presetReferenceValue == std::optional(10),
                    "reference moved although nothing was saved");
            library.setFaultInjectorForTesting({});
            library.save(saved);
            rig.engine.adoptSavedReference(saved);
            const auto cutoff = rig.state.get("cutoff");
            require(!cutoff.dirty && cutoff.presetReferenceValue == std::optional(20), "saved patch did not become the reference");
            require(cutoff.pending && cutoff.intendedValue == std::optional(20) && cutoff.confidence == core::Confidence::Assumed,
                    "save changed device-confirmation state");
            std::filesystem::remove_all(root);
        }},
        {"automated CC test sends configured sequence, captures both inputs and restores", [] {
            diagnostics::CapabilityReport capabilities;
            tb3::engine::initializeTb3Capabilities(capabilities);
            const auto capabilityBefore = capabilities.status("T2.host-to-device-cc.tuning");

            FakeCcTestIo io;
            io.echoPorts.insert("TB-3");
            io.addUnrelatedTraffic = true;
            tb3::diagnostics::CcTestConfig config;
            config.testId = "tuning-cc104";
            config.outputPort = "TB-3";
            config.inputPorts = {"TB-3", "TB-3 CTRL"};
            config.channel = 2;
            config.controller = 104;
            config.values = {32, 64, 96};
            config.hold = std::chrono::milliseconds(1000);
            config.restoreMode = tb3::diagnostics::RestoreMode::UserSuppliedInitial;
            config.initialValue = 64;

            const auto result = tb3::diagnostics::runCcTest(config, io);
            checkEqual(result.status, tb3::diagnostics::CcTestStatus::Completed, "CC test did not complete");
            checkEqual(io.openedOutput, std::string("TB-3"), "wrong CC test output opened");
            checkEqual(io.openedInputs, std::vector<std::string>({"TB-3", "TB-3 CTRL"}),
                       "both capture inputs were not opened");
            const std::vector<midi::IMidiTransport::Bytes> expected {
                {0xb1, 104, 32}, {0xb1, 104, 64}, {0xb1, 104, 96}, {0xb1, 104, 64}
            };
            checkEqual(io.sent, expected, "configured CC sequence or restore was wrong");
            require(result.restoreSent, "USER_SUPPLIED_INITIAL was not restored");
            require(!result.restoreVerified, "MIDI restore send was misrepresented as hardware verification");
            checkEqual(result.resolvedInitialValue, std::optional<std::uint8_t>(64), "initial value lost");
            checkEqual(result.inputs.size(), std::size_t(2), "per-input summaries missing");
            const auto tb3Input = std::find_if(result.inputs.begin(), result.inputs.end(),
                [](const auto& input) { return input.inputPort == "TB-3"; });
            const auto ctrlInput = std::find_if(result.inputs.begin(), result.inputs.end(),
                [](const auto& input) { return input.inputPort == "TB-3 CTRL"; });
            require(tb3Input != result.inputs.end() && tb3Input->echoFound, "TB-3 echo not detected");
            require(ctrlInput != result.inputs.end() && !ctrlInput->echoFound, "unrelated CTRL traffic became echo");
            checkEqual(ctrlInput->unexpectedRelevantCount, std::size_t(1),
                       "unrelated CC diagnostic was not separated");
            require(std::none_of(result.received.begin(), result.received.end(), [](const auto& message) {
                return (message.decodedType == "CLOCK" || message.decodedType == "REALTIME"
                        || message.decodedType == "NOTE_ON") && message.echo;
            }), "Clock, Realtime or Note was classified as CC echo");
            checkEqual(io.waited, std::chrono::milliseconds(4000), "hold interval sequence wrong");
            require(!result.capabilitiesUpdated, "CC evidence runner claimed a capability update");
            checkEqual(capabilities.status("T2.host-to-device-cc.tuning"), capabilityBefore,
                       "fake CC test mutated hardware capability report");
            const auto json = tb3::diagnostics::toJson(result);
            require(json.find("\"schema\": \"tb3-cc-test-v1\"") != std::string::npos,
                    "historical CC JSON schema identifier changed");
            require(json.find("\"capabilities_updated\": false") != std::string::npos,
                    "JSON omitted capability separation");
            require(json.find("does not prove audible or parameter effect") != std::string::npos,
                    "JSON omitted evidence warning");
            const auto harnessResult = tb3::diagnostics::makeCcTestHarnessResult(result);
            checkEqual(harnessResult.status, tb3::diagnostics::ResultStatus::Pass,
                       "completed CC runner was not adapted as a successful execution");
            const auto harnessJson = tb3::diagnostics::renderJson(harnessResult);
            require(validJson(harnessJson), "adapted CC result is not valid canonical JSON");
            require(harnessJson.find("\"capabilitiesUpdated\":\"false\"") != std::string::npos,
                    "canonical CC result claimed hardware capability evidence");
            require(harnessJson.find("\"outputPort\":\"TB-3\"") != std::string::npos,
                    "canonical CC result lost the selected output port");
            require(harnessJson.find("\"restoreSent\":\"true\"") != std::string::npos,
                    "canonical CC result lost the restore outcome");
        }},
        {"automated CC test supports an explicit WRITTEN test baseline", [] {
            diagnostics::CapabilityReport capabilities;
            tb3::engine::initializeTb3Capabilities(capabilities);
            const auto capabilityBefore = capabilities.status("T2.host-to-device-cc.tuning");

            FakeCcTestIo io;
            tb3::diagnostics::CcTestConfig config;
            config.testId = "tuning-cc104-baseline";
            config.outputPort = "TB-3";
            config.inputPorts = {"TB-3", "TB-3 CTRL"};
            config.channel = 2;
            config.controller = 104;
            config.values = {32, 64, 96};
            config.hold = std::chrono::milliseconds(1000);
            config.restoreMode = tb3::diagnostics::RestoreMode::WrittenTestBaseline;
            config.baselineValue = 64;

            const auto result = tb3::diagnostics::runCcTest(config, io);
            checkEqual(result.status, tb3::diagnostics::CcTestStatus::Completed,
                       "WRITTEN test baseline did not complete");
            const std::vector<midi::IMidiTransport::Bytes> expected {
                {0xb1, 104, 64}, {0xb1, 104, 32}, {0xb1, 104, 64},
                {0xb1, 104, 96}, {0xb1, 104, 64}
            };
            checkEqual(io.sent, expected, "baseline setup/test/final sequence was wrong");
            checkEqual(io.waited, std::chrono::milliseconds(5000), "baseline hold sequence was wrong");
            require(result.baselineWritten, "test baseline was not marked WRITTEN");
            require(result.finalWriteIsBaseline, "final write was not identified as test baseline");
            require(!result.originalStateKnown && !result.originalStateRestored,
                    "unknown original state was misrepresented as known or restored");
            require(!result.restoreSent && !result.restoreVerified,
                    "test baseline was misrepresented as restoration");
            require(!result.capabilitiesUpdated, "test baseline changed a capability");
            checkEqual(capabilities.status("T2.host-to-device-cc.tuning"), capabilityBefore,
                       "baseline test mutated hardware capability report");

            const auto json = tb3::diagnostics::toJson(result);
            require(json.find("\"restore_mode\": \"WRITTEN_TEST_BASELINE\"") != std::string::npos,
                    "JSON omitted baseline mode");
            require(json.find("\"original_state\": \"UNKNOWN\"") != std::string::npos,
                    "JSON did not mark original state unknown");
            require(json.find("\"baseline_value\": 64") != std::string::npos,
                    "JSON omitted baseline value");
            require(json.find("\"baseline_written\": true") != std::string::npos,
                    "JSON omitted baseline write");
            require(json.find("\"baseline_confidence\": \"WRITTEN\"") != std::string::npos,
                    "JSON promoted baseline beyond WRITTEN");
            require(json.find("\"original_state_restored\": false") != std::string::npos,
                    "JSON claimed original state restoration");
            require(json.find("\"final_write_is_test_baseline\": true") != std::string::npos,
                    "JSON omitted final baseline write");
            require(json.find("original state intentionally not restored") != std::string::npos,
                    "JSON described the final baseline as an original-state restore");
        }},
        {"WRITTEN test baseline requires an explicit baseline value", [] {
            FakeCcTestIo io;
            tb3::diagnostics::CcTestConfig config;
            config.testId = "missing-baseline";
            config.outputPort = "TB-3";
            config.inputPorts = {"TB-3", "TB-3 CTRL"};
            config.channel = 2;
            config.controller = 104;
            config.values = {32, 64, 96};
            config.restoreMode = tb3::diagnostics::RestoreMode::WrittenTestBaseline;

            const auto result = tb3::diagnostics::runCcTest(config, io);
            checkEqual(result.status, tb3::diagnostics::CcTestStatus::RefusedNoSafeRestore,
                       "missing test baseline was not refused");
            checkEqual(io.openCount, 0, "missing test baseline opened hardware ports");
            require(io.sent.empty(), "missing test baseline sent MIDI");
        }},
        {"automated CC test refuses NO_SAFE_RESTORE before opening ports", [] {
            FakeCcTestIo io;
            tb3::diagnostics::CcTestConfig config;
            config.testId = "unsafe";
            config.outputPort = "TB-3";
            config.inputPorts = {"TB-3", "TB-3 CTRL"};
            config.channel = 2;
            config.controller = 104;
            config.values = {32, 64, 96};
            config.restoreMode = tb3::diagnostics::RestoreMode::NoSafeRestore;
            const auto result = tb3::diagnostics::runCcTest(config, io);
            checkEqual(result.status, tb3::diagnostics::CcTestStatus::RefusedNoSafeRestore,
                       "unsafe test was not refused");
            checkEqual(io.openCount, 0, "unsafe test opened hardware ports");
            require(io.sent.empty() && !result.restoreSent, "unsafe test sent MIDI");
        }},
        {"automated CC test accepts only a validated readable initial value", [] {
            FakeCcTestIo readable;
            readable.readableInitial = 71;
            tb3::diagnostics::CcTestConfig config;
            config.testId = "readable";
            config.outputPort = "fake-out";
            config.inputPorts = {"fake-in-a", "fake-in-b"};
            config.channel = 2;
            config.controller = 22;
            config.values = {20, 80};
            config.restoreMode = tb3::diagnostics::RestoreMode::ReadableInitial;
            const auto completed = tb3::diagnostics::runCcTest(config, readable);
            checkEqual(completed.status, tb3::diagnostics::CcTestStatus::Completed,
                       "validated readable initial was rejected");
            checkEqual(readable.sent.back(), midi::IMidiTransport::Bytes({0xb1, 22, 71}),
                       "read initial was not restored");

            FakeCcTestIo unreadable;
            const auto refused = tb3::diagnostics::runCcTest(config, unreadable);
            checkEqual(refused.status, tb3::diagnostics::CcTestStatus::RefusedNoSafeRestore,
                       "missing validated read did not refuse test");
            require(unreadable.sent.empty(), "unreadable initial allowed a sweep");
        }},
        {"capabilities default to untested", [] {
            diagnostics::CapabilityReport report;
            engine::initializeTb3Capabilities(report);
            checkEqual(report.status("T3.patch-rq1-response"), core::CapabilityStatus::Untested, "untested capability invented");
            checkEqual(report.status("T3.controller-rq1.response-present"), core::CapabilityStatus::Untested,
                       "controller response presence invented");
            checkEqual(report.status("T3.controller-rq1.live-state-readable"), core::CapabilityStatus::Untested,
                       "controller live-state semantics invented");
            checkEqual(report.status("T3.distortion-drive.dt1-roundtrip-restore"), core::CapabilityStatus::Untested,
                       "DT1 roundtrip invented");
            checkEqual(report.status("T4.extended.lfo.read"), core::CapabilityStatus::Untested,
                       "Extended LFO read capability was invented");
            checkEqual(report.status("T4.extended.vcf.read"), core::CapabilityStatus::Untested,
                       "Extended VCF read capability was invented");
            checkEqual(report.status("T4.extended.lfo-retrigger.write-roundtrip-restore"),
                       core::CapabilityStatus::Untested, "Extended write capability was invented");
            checkEqual(report.status("T2.echo.resonance"), core::CapabilityStatus::Untested,
                       "Resonance echo default was invented");
            checkEqual(report.status("T2.host-to-device-cc.tuning"), core::CapabilityStatus::Untested,
                       "Tuning output default was invented");
            checkEqual(report.status("T2.echo.tuning"), core::CapabilityStatus::Untested,
                       "Tuning echo default was invented");
            checkEqual(report.status("T2.cc-mapping.tuning"), core::CapabilityStatus::Untested,
                       "Tuning input default was invented");
            checkEqual(report.status("T2.host-to-device-cc.scatter-type"), core::CapabilityStatus::Untested,
                       "Scatter Type output default was invented");
            checkEqual(report.status("T2.host-to-device-cc.scatter-depth"), core::CapabilityStatus::Untested,
                       "Scatter Depth output default was invented");
            checkEqual(report.status("T2.echo.scatter-type"), core::CapabilityStatus::Untested,
                       "Scatter Type echo default was invented");
            checkEqual(report.status("T2.echo.scatter-depth"), core::CapabilityStatus::Untested,
                       "Scatter Depth echo default was invented");
            require(report.exportText().find("UNTESTED") != std::string::npos, "untested missing from export");
        }},
        {"recorded hardware findings preserve capability semantics", [] {
            diagnostics::CapabilityReport report;
            engine::initializeTb3Capabilities(report);
            engine::applyRecordedTb3HardwareFindings(report);
            checkEqual(report.status("T1.identity"), core::CapabilityStatus::Available, "real identity evidence missing");
            checkEqual(report.status("T1.port-ownership"), core::CapabilityStatus::Untested,
                       "tool support or unrelated hardware findings changed port ownership");
            checkEqual(report.status("T3.patch-rq1-response"), core::CapabilityStatus::Available, "real block response missing");
            checkEqual(report.status("T3.controller-rq1.response-present"), core::CapabilityStatus::Available,
                       "controller response presence missing");
            checkEqual(report.status("T3.controller-rq1.live-state-readable"), core::CapabilityStatus::Unavailable,
                       "controller reply incorrectly treated as live state");
            checkEqual(report.status("T3.distortion-drive.dt1-roundtrip-restore"), core::CapabilityStatus::Available,
                       "real reversible DT1 evidence missing");
            checkEqual(report.status("T4.extended.lfo.read"), core::CapabilityStatus::Available,
                       "real Extended LFO read evidence missing");
            checkEqual(report.status("T4.extended.vcf.read"), core::CapabilityStatus::Available,
                       "real Extended VCF read evidence missing");
            checkEqual(report.status("T4.extended.lfo-retrigger.write-roundtrip-restore"),
                       core::CapabilityStatus::Available,
                       "real Extended LFO Retrigger restore evidence missing");
            checkEqual(report.status("T2.cc-direction"), core::CapabilityStatus::Available,
                       "real device-to-host direction evidence missing");
            checkEqual(report.status("T2.cc-mapping"), core::CapabilityStatus::Untested,
                       "per-controller evidence was incorrectly promoted to an aggregate");
            for (const auto* capability : {"T2.cc-mapping.cutoff", "T2.cc-mapping.resonance",
                                           "T2.cc-mapping.accent", "T2.cc-mapping.effect",
                                           "T2.cc-mapping.env-mod-x", "T2.cc-mapping.env-mod-y"})
                checkEqual(report.status(capability), core::CapabilityStatus::Available,
                           "confirmed controller mapping missing");
            checkEqual(report.status("T2.cc-mapping.scatter"), core::CapabilityStatus::Unavailable,
                       "negative Scatter observation missing");
            checkEqual(report.status("T2.port-duplication"), core::CapabilityStatus::Available,
                       "dual-port observation missing");
            for (const auto* capability : {"T2.echo.cutoff", "T2.echo.resonance", "T2.echo.accent",
                                           "T2.echo.effect", "T2.echo.env-mod-x", "T2.echo.env-mod-y",
                                           "T2.echo.tuning", "T2.echo.scatter-type",
                                           "T2.echo.scatter-depth"})
                checkEqual(report.status(capability), core::CapabilityStatus::Unavailable,
                           "confirmed Performance non-echo evidence missing");
            checkEqual(report.status("T2.echo"), core::CapabilityStatus::Untested,
                       "Performance echo result was incorrectly generalized to other CCs");
            checkEqual(report.status("T2.host-to-device-cc"), core::CapabilityStatus::Available,
                       "confirmed Host-to-Device CC control missing");
            for (const auto* capability : {"T2.host-to-device-cc.cutoff", "T2.host-to-device-cc.resonance",
                                           "T2.host-to-device-cc.accent", "T2.host-to-device-cc.effect",
                                           "T2.host-to-device-cc.env-mod-x", "T2.host-to-device-cc.env-mod-y",
                                           "T2.host-to-device-cc.tuning",
                                           "T2.host-to-device-cc.scatter-type",
                                           "T2.host-to-device-cc.scatter-depth"})
                checkEqual(report.status(capability), core::CapabilityStatus::Available,
                           "confirmed Performance/Tuning output evidence missing");
            checkEqual(report.status("T2.cc-mapping.tuning"), core::CapabilityStatus::Untested,
                       "Tuning hardware-to-app capability was inferred from the output test");
            checkEqual(report.status("T2.cc-mapping.scatter"), core::CapabilityStatus::Unavailable,
                       "Scatter hardware-to-app capability changed after output evidence");
            const auto exported = report.exportText();
            require(exported.find("no audible effect with Scatter Depth near 0") != std::string::npos,
                    "context-dependent negative CC68 observation was lost");
            require(exported.find("with controlled WRITTEN Depth 64") != std::string::npos,
                    "confirmed CC68 effect at Depth 64 was lost");
            checkEqual(report.status("T2.effective-output.tb3"), core::CapabilityStatus::Available,
                       "effective TB-3 output missing");
            checkEqual(report.status("T2.effective-output.tb3-ctrl"), core::CapabilityStatus::Available,
                       "effective TB-3 CTRL output missing");
            require(exported.find("firmware: -") != std::string::npos, "unknown firmware was invented");
        }},
        {"E1b/F13 a harness measurement carries CURRENT_SESSION context (port, platform, build, date)", [] {
            diagnostics::CapabilityReport report;
            engine::initializeTb3Capabilities(report);
            const auto at = core::Clock::now();
            const auto context = diagnostics::currentSessionContext("in=TB-3 out=TB-3", "Windows 10", "harness 1.2 @ abc", at);
            checkEqual(context.origin, diagnostics::EvidenceOrigin::CurrentSession, "origin not CURRENT_SESSION");
            checkEqual(context.measuredOn, diagnostics::formatTimestamp(at).substr(0, 10), "measurement date missing");
            require(context.measuredOn.size() == 10 && context.measuredOn[4] == '-' && context.measuredOn[7] == '-',
                    "measurement date is not YYYY-MM-DD");
            report.record({"T3.patch-rq1-response", core::CapabilityStatus::Available, "Official RQ1 block response",
                           "Selected MIDI endpoints", {}, at, "valid DT1", context});
            const auto exported = report.exportText();
            require(exported.find("Measured in this session: 1 entry") != std::string::npos,
                    "session measurement not counted");
            require(exported.find("origin: CURRENT_SESSION (measured " + context.measuredOn + " in this session)")
                        != std::string::npos,
                    "session measurement date not exported");
            require(exported.find("context: port in=TB-3 out=TB-3; platform Windows 10; build harness 1.2 @ abc")
                        != std::string::npos,
                    "session measurement context not exported");
        }},
        {"E1/F13 historical capability records carry their context and never read as current measurements", [] {
            diagnostics::CapabilityReport report;
            engine::initializeTb3Capabilities(report);
            const auto defaults = report.exportText();
            require(defaults.find("AVAILABLE from historical records: 0") != std::string::npos,
                    "defaults counted as historical evidence");
            engine::applyRecordedTb3HardwareFindings(report);
            for (const auto& entry : report.entries()) {
                if (entry.status != core::CapabilityStatus::Available) continue;
                checkEqual(entry.context.origin, diagnostics::EvidenceOrigin::HistoricalRecord,
                           "positive capability without historical origin");
                require(entry.context.measuredOn.size() == 10, "historical record without its measurement date");
                require(entry.context.platform.empty() && entry.context.build.empty(),
                        "platform/build were assumed for a historical record");
            }
            checkEqual(report.status("T1.port-ownership"), core::CapabilityStatus::Untested, "ownership invented");
            report.setSessionContext({"TB-3 Standalone Editor 0.1.0 @ abc1234 (Release)", "Windows 10",
                                      "in-1", "out-1", "UNCONFIRMED"});
            const auto exported = report.exportText();
            require(exported.find("Exported from: build TB-3 Standalone Editor 0.1.0 @ abc1234 (Release); platform Windows 10;"
                                  " ports in-1 / out-1; device UNCONFIRMED") != std::string::npos,
                    "session context missing from export");
            require(exported.find("Measured in this session: 0 entries") != std::string::npos,
                    "export claims current measurements");
            require(exported.find("origin: HISTORICAL_RECORD (measured 2026-09-16; not re-measured in this session)")
                        != std::string::npos,
                    "historical T2 record not marked with date and 'not re-measured'");
            require(exported.find("context: port Direct USB '3- TB-3'; platform not recorded; build not recorded")
                        != std::string::npos,
                    "T4 port context lost or platform/build invented");
            require(exported.find("AVAILABLE from historical records: 0") == std::string::npos,
                    "historical positives not counted");
        }}
    };
}

} // namespace

int main() {
    int failures = 0;
    for (const auto& [name, test] : tests()) {
        try {
            test();
            std::cout << "[PASS] " << name << std::endl; // flush so a crash still shows the last passed case
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
        }
    }
    std::cout << (failures == 0 ? "All tests passed\n" : std::to_string(failures) + " test(s) failed\n");
    return failures == 0 ? 0 : 1;
}
