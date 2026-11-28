#include "MainComponent.h"
#include "PatternLabBridge.h"
#include "PatternLabController.h"
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/pattern/StepTransfer.h"
#include "tb3/protocol/RolandCodec.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace {
using namespace tb3::pattern;
using namespace tb3::patternlab;
using Bytes = std::vector<std::uint8_t>;

void require(bool condition, const std::string& message) { if (!condition) throw std::runtime_error(message); }
template <typename F> void rejects(F&& f, const std::string& message) {
    try { f(); } catch (const std::exception&) { return; }
    throw std::runtime_error(message);
}
std::string read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary); std::ostringstream out; out << in.rdbuf(); return out.str();
}
void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc); out << text; require(out.good(), "fixture write failed");
}
juce::var obj(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject(); for (const auto& [k, v] : properties) o->setProperty(k, v); return juce::var(o);
}
juce::var dto(const PatternData& pattern, const juce::String& id) {
    juce::Array<juce::var> steps;
    for (const auto& s : pattern.steps)
        steps.add(obj({{"e", juce::String::charToString(s.e)}, {"p", s.p}, {"a", s.a}, {"s", s.s}}));
    return obj({{"format", "apl-pattern"}, {"version", 1}, {"id", id}, {"length", static_cast<int>(pattern.steps.size())},
                {"stepsPerBeat", pattern.stepsPerBeat}, {"tempo", pattern.tempoBpm}, {"steps", steps}});
}
void save(Controller& c, const PatternData& a, const std::optional<PatternData>& b) {
    const auto view = c.attachView([](const juce::String&) { return true; });
    auto* request = new juce::DynamicObject();
    request->setProperty("v", 1); request->setProperty("id", "save"); request->setProperty("type", "savePattern");
    request->setProperty("payload", obj({{"pattern", dto(a, "A")}, {"candidatePattern", b ? dto(*b, "B") : juce::var()}, {"slot", "A"}}));
    auto response = std::make_shared<juce::String>();
    c.receiveFromView(view, juce::JSON::toString(juce::var(request)), [response](const juce::String& text) { *response = text; });
    require(response->isEmpty() || response->contains("\"ok\": true"), "controller save failed: " + response->toStdString());
}
bool same(const PatternData& a, const PatternData& b) {
    if (a.stepsPerBeat != b.stepsPerBeat || a.steps.size() != b.steps.size()) return false;
    for (std::size_t i = 0; i < a.steps.size(); ++i)
        if (a.steps[i].e != b.steps[i].e || (a.steps[i].e != 'r' && a.steps[i].p != b.steps[i].p)
            || a.steps[i].a != b.steps[i].a || a.steps[i].s != b.steps[i].s) return false;
    return true;
}
PrmDocument blank() {
    PrmDocument d; d.lastStep = 7; d.gateWidth = 67; d.patch = -1;
    for (auto& s : d.steps) s = {36, 0, 1, 0};
    return d;
}
void makeBackup(const std::filesystem::path& directory) {
    std::filesystem::create_directories(directory);
    for (int slot = 1; slot <= 64; ++slot) {
        auto d = blank(); d.steps[0].pitch = 12 + slot % 12;
        write(prmPath(directory, slot), serializePrm(d));
    }
}
struct Rig {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    Rig() {
        require(engine.connect("fake-in", "fake-out"), "connect");
        transport.inject(Bytes {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0, 0, 0, 1, 0, 0, 0xf7});
        int guard = 0;
        while (auto pending = engine.pendingRequest()) {
            require(++guard < 30, "read drain");
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
        transport.clearSent();
    }
};
void expectThrow(const std::function<void()>& f, const std::string& message) { rejects(f, message); }

void prmRoundtrip(const std::filesystem::path&) {
    const std::filesystem::path corpus = TB3_TEST_PRM_CORPUS_DIR;
    for (int slot = 1; slot <= 64; ++slot) {
        const auto text = read(prmPath(corpus, slot));
        require(serializePrm(parsePrm(text)) == text, "64er PRM corpus not byte-identical at slot " + std::to_string(slot));
    }
    auto invalid = read(prmPath(corpus, 1)); invalid += "UNKNOWN(1);\n";
    expectThrow([&] { (void)parsePrm(invalid); }, "unknown PRM field accepted");
    auto noNewline = read(prmPath(corpus, 1));
    while (!noNewline.empty() && (noNewline.back() == '\n' || noNewline.back() == '\r')) noNewline.pop_back();
    require(serializePrm(parsePrm(noNewline)) == noNewline, "missing final newline not preserved");
    auto crlf = read(prmPath(corpus, 1));
    if (crlf.find("\r\n") == std::string::npos) {
        std::string converted; for (char c : crlf) { if (c == '\n') converted += "\r\n"; else converted += c; }
        require(serializePrm(parsePrm(converted)) == converted, "CRLF not preserved");
    }
}

void mapping(const std::filesystem::path&) {
    const auto probe = recordingProbePattern();
    const auto result = prepareStepTransfer(probe, blank(), 34, "A");
    const PrmStep expected[] {{36,0,0,0},{36,1,0,0},{36,0,0,0},{36,0,1,0},{48,0,0,1},{55,1,0,0},{60,0,0,0},{36,0,1,0}};
    for (std::size_t i = 0; i < 8; ++i) require(result.document.steps[i] == expected[i], "independent mapping table mismatch at step " + std::to_string(i + 1));
    require(result.document.lastStep == 7 && result.document.triplet == 0, "length/grid mapping wrong");
    require(same(patternFromPrm(result.document), probe), "PRM mapping roundtrip lost musical intent");
    const auto guide = prepareStepGuide(probe, 34, "A");
    require(guide.find("Bank 5, Platz 2") != std::string::npos && guide.find("F2 ist quellseitig") != std::string::npos,
            "guide lacks target or source-side articulation explanation");
    PatternData one; one.steps = {{'n', 12, false, false}};
    require(prepareStepTransfer(one, blank(), 1, "A").document.lastStep == 0, "length 1 rejected");
    one.steps[0].p = 96; (void)prepareStepTransfer(one, blank(), 64, "B");
    one.steps[0].p = 11; expectThrow([&] { (void)prepareStepTransfer(one, blank(), 1, "A"); }, "pitch 11 accepted");
    one.steps[0].p = 97; expectThrow([&] { (void)prepareStepTransfer(one, blank(), 1, "A"); }, "pitch 97 accepted");
    one.steps.resize(33, {'r', 36, false, false}); expectThrow([&] { (void)prepareStepTransfer(one, blank(), 1, "A"); }, "33 steps accepted");
    PatternData triplet; triplet.stepsPerBeat = 3; triplet.steps = {{'r', 36, false, false}};
    require(prepareStepTransfer(triplet, blank(), 1, "A").document.triplet == 1, "triplet grid not mapped");
    triplet.stepsPerBeat = 2; expectThrow([&] { (void)prepareStepTransfer(triplet, blank(), 1, "A"); }, "unsupported grid accepted");
    triplet.stepsPerBeat = 4; triplet.steps = {{'t', 36, false, false}};
    expectThrow([&] { (void)prepareStepTransfer(triplet, blank(), 1, "A"); }, "tie without source accepted");
    PatternData loop; loop.steps = {{'n',36,false,false},{'r',36,false,false},{'r',36,false,false},{'n',40,false,true}};
    require(prepareStepTransfer(loop, blank(), 1, "A").document.steps[3].field2 == 1, "loop slide edge missing");
}

void abSelection(const std::filesystem::path& root) {
    Rig rig; Controller c(rig.engine, rig.transport, root / "store", 2);
    auto other = recordingProbePattern(); other.steps[0].p = 40;
    save(c, recordingProbePattern(), other);
    c.setPlaybackSource("TB3");
    const auto beforeSource = c.playbackSource();
    const auto guideA = c.exportStepGuide("A", 34, root / "guide-a.md");
    require(read(root / "guide-a.md") == guideA && guideA.find("Quelle A") != std::string::npos,
            "guide A was not written directly from the selected pattern");
    require(c.playbackSource() == beforeSource, "guide A changed playback source");
    const auto guideB = c.exportStepGuide("B", 34, root / "guide-b.md");
    require(read(root / "guide-b.md") == guideB && guideB.find("Quelle B") != std::string::npos
                && guideB.find("| 1 | Note | 40 (E2) |") != std::string::npos,
            "guide B does not contain the selected B pattern");
    require(c.playbackSource() == beforeSource && c.hasCandidate(), "guide B without Keep changed state");
    require(!std::filesystem::exists(root / "backup") && !std::filesystem::exists(root / "manifest.json")
                && !std::filesystem::exists(prmPath(root, 34)),
            "guide required a backup or produced PRM/manifest output");
    std::function<void()> pending;
    c.setPostFunction([&](std::function<void()> work) { pending = std::move(work); });
    save(c, other, other);
    expectThrow([&] { c.exportStepGuide("A", 34, root / "stale.md"); }, "pending bridge edit did not block guide");
    require(pending != nullptr, "bridge edit was not deferred for the guard test");
    pending();
    c.setPostFunction({});
    c.exportStepGuide("A", 34, root / "synchronized.md");
    Rig missingRig; Controller missing(missingRig.engine, missingRig.transport, root / "missing", 2);
    save(missing, recordingProbePattern(), std::nullopt);
    expectThrow([&] { missing.exportStepGuide("B", 34, root / "missing-b.md"); }, "missing B guide not blocked");
    require(!std::filesystem::exists(root / "missing-b.md"), "failed B guide created a file");
}

void targetGuard(const std::filesystem::path& root) {
    const auto backup = root / "backup"; makeBackup(backup);
    std::array<std::string, 64> before;
    for (int i = 1; i <= 64; ++i) before[i - 1] = tb3::library::sha256Hex(read(prmPath(backup, i)));
    const auto output = root / "export";
    const auto result = exportStepTransfer(recordingProbePattern(), 34, "A", backup, output);
    require(!std::filesystem::exists(output / "STEP-GUIDE.md") && std::filesystem::exists(output / "manifest.json"),
            "PRM export did not remain separate from the step guide");
    require(serializePrm(parsePrm(read(prmPath(output, 34)))) == result.prmText, "export roundtrip failed");
    for (int i = 1; i <= 64; ++i) require(before[i - 1] == tb3::library::sha256Hex(read(prmPath(backup, i))), "original backup changed");
    const auto manifest = read(output / "manifest.json");
    require(manifest.find("\"route\": \"prm-export\"") != std::string::npos
                && manifest.find("\"slot\": 34") != std::string::npos && manifest.find("\"restoreAllowed\": false") != std::string::npos,
            "manifest route/target/restore guard missing");
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 34, "A", backup, output); }, "nonempty output overwritten");
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 0, "A", backup, root / "slot0"); }, "slot 0 accepted");
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 65, "A", backup, root / "slot65"); }, "slot 65 accepted");
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 34, "A", backup, backup / "inside"); }, "output inside backup accepted");
    const auto missing = root / "missing"; makeBackup(missing); std::filesystem::remove(prmPath(missing, 17));
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 34, "A", missing, root / "missing-output"); }, "incomplete backup accepted");
    require(!std::filesystem::exists(root / "missing-output"), "invalid backup produced output");
    const auto corrupt = root / "corrupt"; makeBackup(corrupt); write(prmPath(corrupt, 34), "invalid");
    expectThrow([&] { (void)exportStepTransfer(recordingProbePattern(), 34, "A", corrupt, root / "corrupt-output"); }, "corrupt backup accepted");
    PatternData invalid = recordingProbePattern(); invalid.steps.resize(33, {'r', 36, false, false});
    expectThrow([&] { (void)exportStepTransfer(invalid, 34, "A", backup, root / "length-output"); }, "33-step export accepted");
    invalid = recordingProbePattern(); invalid.stepsPerBeat = 2;
    expectThrow([&] { (void)exportStepTransfer(invalid, 34, "A", backup, root / "grid-output"); }, "invalid grid export accepted");
    require(!std::filesystem::exists(root / "length-output") && !std::filesystem::exists(root / "grid-output"), "invalid pattern produced output");
    (void)exportStepTransfer(recordingProbePattern(), 34, "A", backup, root / "roundtrip-output");
}

void importCase(const std::filesystem::path& root) {
    Rig rig; Controller c(rig.engine, rig.transport, root / "store", 2);
    PatternData other = recordingProbePattern(); other.steps[0].p = 40;
    save(c, recordingProbePattern(), other);
    const auto source = prepareStepTransfer(other, blank(), 34, "A").prmText;
    const auto file = root / "input.PRM"; write(file, source);
    const auto beforeA = juce::JSON::toString(c.patternDto());
    const auto beforeB = juce::JSON::toString(c.candidatePatternDto());
    require(!c.importPrm(file, "A", false), "cancel imported A");
    require(juce::JSON::toString(c.patternDto()) == beforeA && juce::JSON::toString(c.candidatePatternDto()) == beforeB, "cancel changed pattern");
    c.setPlaybackSource("B");
    require(c.importPrm(file, "A", true), "confirmed A import failed");
    require(c.playbackSource() == "B" && juce::JSON::toString(c.candidatePatternDto()) == beforeB, "A import changed B or playback");
    require(same(toPatternData(c.patternDto()), other), "A import not musically equal");
    require(c.importPrm(file, "B", true), "confirmed B import failed");
    require(same(toPatternData(c.patternDto()), other) && same(toPatternData(c.candidatePatternDto()), other), "B import changed counterpart");
    write(file, "broken"); require(!c.importPrm(file, "A", true), "invalid PRM imported");
    require(same(toPatternData(c.patternDto()), other), "invalid import changed A");
}

void noMidi(const std::filesystem::path& root) {
    const auto backup = root / "backup"; makeBackup(backup);
    Rig rig; Controller c(rig.engine, rig.transport, root / "store", 2);
    save(c, recordingProbePattern(), std::nullopt);
    c.setPlaybackSource("TB3");
    c.exportStepGuide("A", 34, root / "guide.md");
    c.exportPrm("A", 34, backup, root / "out");
    const auto file = prmPath(root / "out", 34);
    require(c.importPrm(file, "A", true), "import in no-midi test failed");
    require(rig.transport.sent().empty() && c.playbackSource() == "TB3", "file actions emitted MIDI or changed hearing source");
#ifdef _WIN32
    _putenv_s("TB3EDITOR_OFFLINE", ""); _putenv_s("TB3EDITOR_DATA_DIR", "");
#else
    unsetenv("TB3EDITOR_OFFLINE"); unsetenv("TB3EDITOR_DATA_DIR");
#endif
    juce::String error;
    const auto isolated = root / "isolated";
    require(tb3::app::configureOfflineDataDirectory({"--offline-data-dir", juce::String(isolated.wstring().c_str())}, error), "valid offline path rejected: " + error.toStdString());
    require(juce::SystemStats::getEnvironmentVariable("TB3EDITOR_DATA_DIR", {}) == juce::String(isolated.wstring().c_str()), "offline data dir not applied");
    JuceMidiTransport transport;
    require(transport.enumeratePorts().empty(), "offline mode enumerated real MIDI ports");
    require(!transport.open("fake", "fake"), "offline mode opened real MIDI");
    require(transport.openWithSendFunctionForTesting([](const auto&) {}), "test transport setup failed");
    const std::array<std::uint8_t, 1> stop {0xfc};
    require(!transport.send(stop), "offline mode allowed a MIDI send");
    require(!tb3::app::configureOfflineDataDirectory({"--offline-data-dir"}, error), "missing offline path accepted");
    require(!tb3::app::configureOfflineDataDirectory({"--offline-data-dir", "relative"}, error), "relative offline path accepted");
    transport.close();
#ifdef _WIN32
    _putenv_s("TB3EDITOR_OFFLINE", ""); _putenv_s("TB3EDITOR_DATA_DIR", "");
#else
    unsetenv("TB3EDITOR_OFFLINE"); unsetenv("TB3EDITOR_DATA_DIR");
#endif
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string name = argv[1];
    const std::pair<const char*, void(*)(const std::filesystem::path&)> cases[] {
        {"tb3_r2_prm_roundtrip", prmRoundtrip}, {"tb3_r2_mapping", mapping}, {"tb3_r2_ab_selection", abSelection},
        {"tb3_r2_target_guard", targetGuard}, {"tb3_r2_no_midi", noMidi}, {"tb3_r2_import", importCase}};
    const auto found = std::find_if(std::begin(cases), std::end(cases), [&](const auto& item) { return name == item.first; });
    if (found == std::end(cases)) return 2;
    const auto root = std::filesystem::temp_directory_path() / ("tb3-r2-" + name);
    std::filesystem::remove_all(root); std::filesystem::create_directories(root);
    try {
        juce::ScopedJuceInitialiser_GUI juce;
        found->second(root);
        std::filesystem::remove_all(root);
        std::cout << "PASS " << name << '\n'; return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        std::filesystem::remove_all(root); return 1;
    }
}
