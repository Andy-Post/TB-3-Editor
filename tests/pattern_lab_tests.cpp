// I1: native Pattern Lab units without a WebView: bridge protocol v1 (+importSMF),
// pattern persistence (separate from PatchLibrary), controller lifecycle and the
// function chain against the Fake transport. A scripted "view" stands in for the
// generator page (the real page is covered by vitest and the native self-test).
#include "AsyncMidiSender.h"
#include "PatternLabBridge.h"
#include "PatternLabController.h"
#include "PatternStore.h"
#include "studio/midi/FakeMidiTransport.h"
#include "tb3/library/PatchLibrary.h"
#include "tb3/pattern/PrmFile.h"
#include "tb3/protocol/RolandCodec.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using namespace tb3::patternlab;
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

int passed = 0;
void run(const std::string& name, const std::function<void()>& test) {
    test();
    ++passed;
    std::cout << "PASS " << name << '\n';
}

std::filesystem::path freshDir(const std::string& name) {
    const auto dir = std::filesystem::temp_directory_path()
        / ("tb3-pattern-lab-tests-" + std::to_string(juce::Time::currentTimeMillis()) + "-" + std::to_string(std::rand()) + "-" + name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

juce::var parse(const juce::String& text) {
    juce::var v;
    require(juce::JSON::parse(text, v).wasOk(), "not JSON: " + text.toStdString());
    return v;
}

juce::String req(const juce::String& id, const juce::String& type, const juce::var& payload = juce::var(new juce::DynamicObject())) {
    auto* o = new juce::DynamicObject();
    o->setProperty("v", 1);
    o->setProperty("id", id);
    o->setProperty("type", type);
    o->setProperty("payload", payload);
    return juce::JSON::toString(juce::var(o), true);
}

juce::var obj(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject();
    for (const auto& [k, v] : properties) o->setProperty(k, v);
    return juce::var(o);
}

// A Pattern-DTO v1 as the generator writes it (apl-pattern v1 + tempo/engine/generator).
juce::var dto(int seed, int length = 16, double tempo = 130.0) {
    juce::Array<juce::var> steps;
    for (int i = 0; i < length; ++i) {
        auto* s = new juce::DynamicObject();
        const int kind = (i * 7 + seed) % 5;
        s->setProperty("e", kind < 3 ? "n" : kind == 3 ? "t" : "r");
        s->setProperty("p", 36 + (i * seed) % 12);
        if (i % 4 == 0) s->setProperty("a", true);
        if (kind == 1) s->setProperty("s", true);
        steps.add(juce::var(s));
    }
    return obj({{"format", "apl-pattern"}, {"version", 1}, {"id", "seed-" + juce::String(seed)}, {"length", length},
                {"stepsPerBeat", 4}, {"tempo", tempo},
                {"context", obj({{"root", 36}, {"scale", juce::var(juce::Array<juce::var>({0, 2, 3, 5, 7, 8, 10}))}})},
                {"steps", juce::var(steps)},
                {"engine", obj({{"version", "0.1.0"}, {"weightsHash", "v2-r35p30a20s15-shift45"}})},
                {"generator", obj({{"seed", seed}, {"params", obj({{"fraction", 0.3}, {"semantics", "step"}})}})},
                {"meta", obj({{"name", "Test " + juce::String(seed)}})},
                {"ext", obj({{"futureField", "kept"}})}});
}

juce::String json(const juce::var& v) { return juce::JSON::toString(v, true); }

bool isNoteOn(const Bytes& b);

juce::var noteDto(const juce::String& id, const std::vector<int>& pitches) {
    juce::Array<juce::var> steps;
    for (const auto pitch : pitches) {
        auto* step = new juce::DynamicObject();
        step->setProperty("e", "n");
        step->setProperty("p", pitch);
        steps.add(juce::var(step));
    }
    return obj({{"format", "apl-pattern"}, {"version", 1}, {"id", id},
                {"length", static_cast<int>(pitches.size())}, {"stepsPerBeat", 4}, {"tempo", 120.0},
                {"steps", juce::var(steps)}, {"meta", obj({{"name", id}})}});
}

std::vector<int> noteOnPitches(const std::vector<Bytes>& messages) {
    std::vector<int> pitches;
    for (const auto& message : messages) if (isNoteOn(message)) pitches.push_back(message[1]);
    return pitches;
}

Bytes minimalSmf() {
    return {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 0x60, 'M', 'T', 'r', 'k', 0, 0, 0, 4, 0, 0xff, 0x2f, 0};
}

// Scripted stand-in for the generator page.
struct ScriptedView {
    Controller& controller;
    std::uint64_t id {};
    bool visible { true };
    std::vector<juce::var> received;           // everything native sent to the page
    std::vector<juce::var> responses;          // answers to page requests
    std::function<juce::var(const juce::var&)> answer; // page-side handler for native requests
    bool autoAnswer { true };
    int counter { 0 };

    explicit ScriptedView(Controller& c) : controller(c) {
        answer = [](const juce::var& request) -> juce::var {
            const auto type = request.getProperty("type", "").toString();
            if (type == "loadPattern") return obj({{"applied", true}});
            if (type == "exportSMF") {
                const auto smf = minimalSmf();
                return obj({{"smfBase64", juce::Base64::toBase64(smf.data(), smf.size())}, {"bytes", static_cast<int>(smf.size())}});
            }
            if (type == "importSMF")
                return obj({{"pattern", dto(42, 16, 128.0)},
                            {"losses", juce::var(juce::Array<juce::var>({"Velocity -> Accent (Schwelle 100)", "Timing auf 1/16 gerastert"}))}});
            return {};
        };
        attach();
    }
    void attach() {
        id = controller.attachView([this](const juce::String& text) {
            if (!visible) return false;
            const auto message = parse(text);
            received.push_back(message);
            if (autoAnswer && message.hasProperty("type")) reply(message);
            return true;
        });
    }
    void reply(const juce::var& request) {
        const auto result = answer(request);
        auto* o = new juce::DynamicObject();
        o->setProperty("v", 1);
        o->setProperty("id", request.getProperty("id", ""));
        o->setProperty("ok", !result.isVoid());
        if (result.isVoid()) o->setProperty("error", obj({{"code", "HANDLER_ERROR"}, {"message", "scripted failure"}}));
        else o->setProperty("result", result);
        controller.receiveFromView(id, json(juce::var(o)), [](const juce::String&) {});
    }
    juce::var send(const juce::String& type, const juce::var& payload = juce::var(new juce::DynamicObject())) {
        juce::var response;
        controller.receiveFromView(id, req("w-" + juce::String(counter++), type, payload),
                                   [&](const juce::String& text) { response = parse(text); });
        return response;
    }
    int countReceived(const juce::String& type) const {
        int n = 0;
        for (const auto& m : received) if (m.getProperty("type", "").toString() == type) ++n;
        return n;
    }
    juce::var lastOf(const juce::String& type) const {
        for (auto it = received.rbegin(); it != received.rend(); ++it)
            if (it->getProperty("type", "").toString() == type) return *it;
        return {};
    }
    juce::var lastEvent(const juce::String& name) const {
        for (auto it = received.rbegin(); it != received.rend(); ++it)
            if (it->getProperty("event", "").toString() == name) return *it;
        return {};
    }
};

struct EngineRig {
    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine {transport, state, log, capabilities};
    void connect(bool confirm = true) {
        require(engine.connect("fake-in", "fake-out"), "connect");
        if (confirm)
            transport.inject(Bytes {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7});
        int guard = 0;
        while (auto pending = engine.pendingRequest()) {
            require(++guard < 30, "reads did not drain");
            std::vector<std::uint8_t> data(pending->size, 0);
            transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
        }
    }
};

bool isNoteOn(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0x90 && b[2] != 0; }
bool isNoteOff(const Bytes& b) { return b.size() == 3 && ((b[0] & 0xf0) == 0x80 || ((b[0] & 0xf0) == 0x90 && b[2] == 0)); }
bool isAllNotesOff(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0xb0 && b[1] == 123; }
bool isAllSoundOff(const Bytes& b) { return b.size() == 3 && (b[0] & 0xf0) == 0xb0 && b[1] == 120; }
std::size_t clockCount(const std::vector<Bytes>& messages) {
    return static_cast<std::size_t>(std::count(messages.begin(), messages.end(), Bytes {0xf8}));
}
bool waitForClocks(studio::midi::FakeMidiTransport& transport, std::size_t start, std::size_t count) {
    const auto deadline = Clock::now() + std::chrono::seconds(2);
    while (Clock::now() < deadline) {
        if (clockCount(transport.sent()) >= start + count) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}
void requireNoClockAfterLastStop(const std::vector<Bytes>& messages) {
    const auto stop = std::find_if(messages.rbegin(), messages.rend(), [](const Bytes& b) { return b == Bytes {0xfc}; });
    require(stop != messages.rend(), "FC missing");
    require(std::none_of(stop.base(), messages.end(), [](const Bytes& b) { return b == Bytes {0xf8}; }), "F8 after FC");
}
int openNotes(const std::vector<Bytes>& messages) {
    std::vector<int> open(128, 0);
    for (const auto& m : messages) {
        if (isNoteOn(m)) ++open[m[1]];
        else if (isNoteOff(m) && open[m[1]] > 0) --open[m[1]];
        else if (isAllNotesOff(m)) std::fill(open.begin(), open.end(), 0);
    }
    int total = 0;
    for (const auto c : open) total += c;
    return total;
}

// ---------------------------------------------------------------- bridge

void bridgeTests() {
    run("I1/bridge: BAD_JSON with salvaged id, BAD_SCHEMA without id (id null)", [] {
        Bridge bridge([](const juce::String&, const juce::var&) { return juce::var(); });
        const auto view = bridge.attachView([](const juce::String&) { return true; });
        juce::var r;
        bridge.receive(view, R"({"v":1,"id":"w-7","type":"hello",)", [&](const juce::String& t) { r = parse(t); });
        require(r["ok"].equals(false) && r["error"]["code"] == "BAD_JSON" && r["id"] == "w-7", "BAD_JSON wrong");
        bridge.receive(view, R"({"v":1,"type":"hello"})", [&](const juce::String& t) {
            r = parse(t);
            require(t.contains("\"id\": null") || t.contains("\"id\":null"), "id is not null: " + t.toStdString());
        });
        require(r["error"]["code"] == "BAD_SCHEMA", "BAD_SCHEMA wrong");
        bridge.receive(view, "[1,2]", [&](const juce::String& t) { r = parse(t); });
        require(r["error"]["code"] == "BAD_SCHEMA", "array envelope accepted");
    });

    run("I1/bridge: VERSION_MISMATCH for v=2, v=0 and a missing v; nothing processed", [] {
        int handled = 0;
        Bridge bridge([&](const juce::String&, const juce::var&) { ++handled; return juce::var(); });
        const auto view = bridge.attachView([](const juce::String&) { return true; });
        for (const auto* text : {R"({"v":2,"id":"a","type":"hello","payload":{}})", R"({"v":0,"id":"b","type":"hello"})",
                                 R"({"id":"c","type":"hello"})"}) {
            juce::var r;
            bridge.receive(view, text, [&](const juce::String& t) { r = parse(t); });
            require(r["error"]["code"] == "VERSION_MISMATCH", std::string("no VERSION_MISMATCH for ") + text);
        }
        require(bridge.pump() == 0 && handled == 0, "a mismatched message was processed");
    });

    run("I1/bridge: PAYLOAD_TOO_LARGE above 256 KiB, UNKNOWN_TYPE, NOT_IMPLEMENTED via handler", [] {
        Bridge bridge([](const juce::String& type, const juce::var&) -> juce::var {
            throw BridgeError("NOT_IMPLEMENTED", "no " + type);
        });
        const auto view = bridge.attachView([](const juce::String&) { return true; });
        juce::var r;
        const auto big = juce::String(R"({"v":1,"id":"big","type":"savePattern","payload":{"x":")")
                         + juce::String::repeatedString("a", 300 * 1024) + "\"}}";
        bridge.receive(view, big, [&](const juce::String& t) { r = parse(t); });
        require(r["error"]["code"] == "PAYLOAD_TOO_LARGE" && r["id"] == "big", "PAYLOAD_TOO_LARGE wrong");
        bridge.receive(view, req("u", "deleteDeviceMemory"), [&](const juce::String& t) { r = parse(t); });
        require(r["error"]["code"] == "UNKNOWN_TYPE", "UNKNOWN_TYPE wrong");
        bridge.receive(view, req("g", "generate"), [&](const juce::String& t) { r = parse(t); });
        bridge.pump();
        require(r["error"]["code"] == "NOT_IMPLEMENTED" && r["id"] == "g", "NOT_IMPLEMENTED wrong");
        require(isKnownMessageType("importSMF"), "importSMF is not a known type (additive v1)");
    });

    run("I1/bridge: bounded FIFO, the 33rd waiting request gets HANDLER_ERROR \"queue full\"", [] {
        int handled = 0;
        Bridge bridge([&](const juce::String&, const juce::var&) { ++handled; return juce::var(obj({})); });
        const auto view = bridge.attachView([](const juce::String&) { return true; });
        int ok = 0;
        juce::var overflow;
        for (int i = 0; i < 33; ++i)
            bridge.receive(view, req("q" + juce::String(i), "ready"), [&, i](const juce::String& t) {
                if (i == 32) overflow = parse(t);
                else if (parse(t)["ok"].equals(true)) ++ok;
            });
        require(overflow["error"]["code"] == "HANDLER_ERROR" && overflow["error"]["message"] == "queue full", "no queue full");
        require(bridge.pump() == 32 && ok == 32 && handled == 32, "FIFO did not answer every accepted request once");
    });

    run("I1/bridge: native->JS request times out after 2000 ms; a late answer is ignored", [] {
        Bridge bridge([](const juce::String&, const juce::var&) { return juce::var(); });
        juce::String sentId;
        const auto view = bridge.attachView([&](const juce::String& t) { sentId = parse(t)["id"].toString(); return true; });
        int calls = 0;
        juce::var error;
        const auto t0 = Clock::now();
        bridge.request("exportSMF", obj({}), [&](bool ok, const juce::var& e) { ++calls; require(!ok, "ok"); error = e; }, t0);
        bridge.tick(t0 + std::chrono::milliseconds(1999));
        require(calls == 0, "timed out too early");
        bridge.tick(t0 + std::chrono::milliseconds(2000));
        require(calls == 1 && error["code"] == "TIMEOUT", "no TIMEOUT");
        bridge.receive(view, R"({"v":1,"id":")" + sentId + R"(","ok":true,"result":{}})", [](const juce::String&) {});
        require(calls == 1 && bridge.timeouts() == 1, "late answer reached the callback");
    });

    run("I1/bridge: WebView recreate = one listener; old completions never called; old outbound failed", [] {
        Bridge bridge([](const juce::String&, const juce::var&) { return juce::var(obj({})); });
        int oldCompletions = 0;
        int failedOutbound = 0;
        auto view = bridge.attachView([](const juce::String&) { return true; });
        bridge.receive(view, req("a", "ready"), [&](const juce::String&) { ++oldCompletions; });
        bridge.request("loadPattern", obj({}), [&](bool ok, const juce::var&) { if (!ok) ++failedOutbound; });
        for (int i = 0; i < 5; ++i) {
            view = bridge.attachView([](const juce::String&) { return true; });
            require(bridge.listenerCount() == 1, "more than one listener after recreate");
        }
        require(bridge.pump() == 0 && oldCompletions == 0, "completion of a destroyed view was called");
        require(failedOutbound == 1 && bridge.pendingOutbound() == 0, "outbound of the old view not failed");
        bridge.receive(view - 1, req("stale", "ready"), [&](const juce::String&) { ++oldCompletions; });
        require(oldCompletions == 0 && bridge.droppedFromOldViews() >= 2, "message of an old view accepted");
        bridge.detachView(view);
        require(bridge.listenerCount() == 0, "listener left after detach");
    });

    run("I1/bridge: shutdown with open requests calls no completion and fails callbacks once", [] {
        int completions = 0;
        int callbacks = 0;
        {
            Bridge bridge([](const juce::String&, const juce::var&) { return juce::var(obj({})); });
            const auto view = bridge.attachView([](const juce::String&) { return true; });
            bridge.receive(view, req("open", "ready"), [&](const juce::String&) { ++completions; });
            bridge.request("exportSMF", obj({}), [&](bool, const juce::var&) { ++callbacks; });
        }
        require(completions == 0 && callbacks == 1, "shutdown left a callback or called a dead completion");
    });
}

// ---------------------------------------------------------------- store

void storeTests() {
    run("I1/store: own folder, atomic save, exact DTO roundtrip incl. unknown fields", [] {
        const auto root = freshDir("store");
        PatternStore store(root / "PatternLab");
        require(store.load().status == LoadStatus::None, "empty store not None");
        const auto pattern = dto(7);
        store.save(pattern);
        const auto loaded = store.load();
        require(loaded.status == LoadStatus::Loaded && json(loaded.dto) == json(pattern), "roundtrip changed the DTO");
        require(loaded.dto["ext"]["futureField"] == "kept" && loaded.dto["generator"]["seed"].equals(7), "fields lost");
        require(!std::filesystem::exists(root / "Library"), "store touched the Library folder");
        for (const auto& entry : std::filesystem::directory_iterator(root / "PatternLab"))
            require(entry.path().filename().string().find(".tmp-") == std::string::npos, "temporary file left");
        std::filesystem::remove_all(root);
    });

    run("I1/store: invalid DTO is rejected before writing; failed replace keeps the previous file", [] {
        const auto root = freshDir("store-fail");
        PatternStore store(root);
        store.save(dto(1));
        const auto before = store.load();
        auto bad = dto(2);
        bad.getDynamicObject()->setProperty("steps", juce::var(juce::Array<juce::var>()));
        bool rejected = false;
        try { store.save(bad); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "empty pattern accepted");
        store.setFaultInjectorForTesting([](tb3::library::SaveStage stage) { return stage != tb3::library::SaveStage::Replace; });
        bool failed = false;
        try { store.save(dto(3)); } catch (const tb3::library::SaveError&) { failed = true; }
        require(failed, "injected replace failure not reported");
        store.setFaultInjectorForTesting({});
        require(json(store.load().dto) == json(before.dto), "failed save changed the stored pattern");
        std::filesystem::remove_all(root);
    });

    run("I1/store recovery: corrupt current -> previous restored and the bad file moved aside", [] {
        const auto root = freshDir("store-recovery");
        PatternStore store(root);
        store.save(dto(1));
        store.save(dto(2)); // previous = seed 1
        { std::ofstream out(store.currentPath(), std::ios::binary | std::ios::trunc); out << R"({"format":"tb3-pattern-project","version":1,"pattern":{)"; }
        const auto loaded = store.load();
        require(loaded.status == LoadStatus::RecoveredFromPrevious && loaded.dto["generator"]["seed"].equals(1),
                "previous state not recovered");
        require(!loaded.quarantinedAs.empty() && std::filesystem::exists(loaded.quarantinedAs), "bad file not kept aside");
        require(store.load().status == LoadStatus::Loaded, "recovered state not written back as current");
        { std::ofstream out(store.currentPath(), std::ios::binary | std::ios::trunc); out << "x"; }
        { std::ofstream out(store.previousPath(), std::ios::binary | std::ios::trunc); out << "y"; }
        const auto broken = store.load();
        require(broken.status == LoadStatus::Corrupt && broken.dto.isVoid() && broken.problem.isNotEmpty(), "corrupt not reported");
        std::filesystem::remove_all(root);
    });

    run("U2/store: source and manually edited candidate survive independently, v1 stays readable", [] {
        const auto root = freshDir("store-ab");
        PatternStore store(root);
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b-edited", {60, 62, 63, 65});
        store.save(a, b, "A", "A");
        auto loaded = store.load();
        require(loaded.dto["id"] == "source-a" && loaded.candidateDto["id"] == "candidate-b-edited"
                    && loaded.playbackSlot == "A" && loaded.playbackSource == "A",
                "A/B project did not roundtrip");
        store.save(a, b, "B", "TB3");
        loaded = store.load();
        require(loaded.playbackSlot == "B" && loaded.playbackSource == "TB3", "selection was not persisted");
        auto previous = store.previousPath();
        require(std::filesystem::exists(previous), "valid previous A/B project missing");
        const auto v1 = juce::String(R"({"format":"tb3-pattern-project","version":1,"pattern":)") + json(a) + "}";
        require(PatternStore::decode(v1)["id"] == "source-a", "version 1 is no longer readable");
        auto invalid = b;
        invalid["steps"][0].getDynamicObject()->setProperty("p", 999);
        bool rejected = false;
        try { store.save(noteDto("new-source", {1}), invalid, "B", "B"); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected && store.load().dto["id"] == "source-a" && store.load().candidateDto["id"] == "candidate-b-edited",
                "invalid candidate damaged the saved project");
        std::filesystem::remove_all(root);
    });

    run("UX-006/store: named A/B files roundtrip every DTO field without recovery state", [] {
        const auto root = freshDir("named-store-roundtrip");
        PatternStore store(root / "PatternLab");
        auto a = dto(17, 64, 137.25);
        a.getDynamicObject()->setProperty("stepsPerBeat", 3);
        a["meta"].getDynamicObject()->setProperty("name", juce::String::fromUTF8("A – vollständig"));
        for (int i = 0; i < 64; ++i) {
            auto* step = a["steps"][i].getDynamicObject();
            step->setProperty("e", i % 3 == 0 ? "n" : i % 3 == 1 ? "t" : "r");
            step->setProperty("p", (127 - i) % 128);
            step->setProperty("a", i % 2 == 0);
            step->setProperty("s", i % 5 == 0);
        }
        auto b = dto(23, 1, 40.5);
        b.getDynamicObject()->setProperty("stepsPerBeat", 16);
        b["steps"][0].getDynamicObject()->setProperty("a", false);
        b["steps"][0].getDynamicObject()->setProperty("s", true);
        const auto aPath = root / "named" / "A – full.tb3pattern";
        const auto bPath = root / "named" / "B.tb3pattern";
        store.saveNamed(aPath, a, "A", false);
        store.saveNamed(bPath, b, "B", false);
        const auto loadedA = store.loadNamed(aPath);
        const auto loadedB = store.loadNamed(bPath);
        require(loadedA.slot == "A" && loadedB.slot == "B", "named slots changed");
        require(json(loadedA.dto) == json(a) && json(loadedB.dto) == json(b), "named DTO roundtrip was lossy");
        require(loadedA.dto["length"].equals(64) && loadedA.dto["stepsPerBeat"].equals(3)
                    && loadedA.dto["tempo"].equals(137.25) && loadedA.dto["ext"]["futureField"] == "kept",
                "length, grid, tempo or extension data changed");
        for (int i = 0; i < 64; ++i) {
            require(json(loadedA.dto["steps"][i]) == json(a["steps"][i]), "step event/pitch/accent/slide changed at " + std::to_string(i));
        }
        const auto document = parse(PatternStore::encodeNamed(a, "A"));
        require(document["format"] == "tb3-pattern" && document["version"].equals(1)
                    && !document.hasProperty("candidatePattern") && !document.hasProperty("source")
                    && document.hasProperty("slot"),
                "named envelope is not the versioned single-pattern format");
        require(!std::filesystem::exists(store.currentPath()) && !std::filesystem::exists(store.previousPath())
                    && !std::filesystem::exists(root / "Library"),
                "named save touched recovery or sound presets");
        std::filesystem::remove_all(root);
    });

    run("UX-006/store: no-clobber, confirmed atomic replace and strict named-file validation", [] {
        const auto root = freshDir("named-store-overwrite");
        PatternStore store(root);
        const auto path = root / "one.tb3pattern";
        store.saveNamed(path, dto(1), "A", false);
        bool refused = false;
        try { store.saveNamed(path, dto(2), "A", false); } catch (const std::runtime_error&) { refused = true; }
        require(refused && store.loadNamed(path).dto["generator"]["seed"].equals(1), "unconfirmed overwrite changed the file");
        store.setFaultInjectorForTesting([](tb3::library::SaveStage stage) { return stage != tb3::library::SaveStage::Replace; });
        bool failed = false;
        try { store.saveNamed(path, dto(3), "A", true); } catch (const tb3::library::SaveError&) { failed = true; }
        require(failed && store.loadNamed(path).dto["generator"]["seed"].equals(1), "failed replace damaged the named file");
        store.setFaultInjectorForTesting({});
        store.saveNamed(path, dto(4), "A", true);
        require(store.loadNamed(path).dto["generator"]["seed"].equals(4), "confirmed replace did not commit");
        for (const auto* invalid : {
                 R"({"format":"tb3-pattern","version":2,"slot":"A","pattern":{}})",
                 R"({"format":"tb3-pattern","version":1,"slot":"C","pattern":{}})",
                 R"({"format":"tb3-pattern-project","version":2,"pattern":{}})"}) {
            bool rejected = false;
            try { (void)PatternStore::decodeNamed(juce::String(invalid)); } catch (const std::runtime_error&) { rejected = true; }
            require(rejected, std::string("invalid named document accepted: ") + invalid);
        }
        std::filesystem::remove_all(root);
    });

    run("UX-006/review: atomic no-clobber loses a race without replacing the new target", [] {
        const auto root = freshDir("named-store-race");
        PatternStore store(root);
        const auto target = root / "late.tb3pattern";
        const juce::String externalBytes = "created-by-another-writer\n";
        store.setFaultInjectorForTesting([&](tb3::library::SaveStage stage) {
            if (stage == tb3::library::SaveStage::Replace) {
                std::ofstream out(target, std::ios::binary | std::ios::trunc);
                out << externalBytes.toStdString();
            }
            return true;
        });
        bool failed = false;
        try { store.saveNamed(target, dto(8), "A", false); } catch (const tb3::library::SaveError& error) {
            failed = error.stage() == tb3::library::SaveStage::Replace;
        }
        require(failed, "target created during the write was not rejected at the atomic commit");
        require(juce::File(juce::String(target.wstring().c_str())).loadFileAsString() == externalBytes,
                "no-clobber race replaced the other writer's bytes");
        for (const auto& entry : std::filesystem::directory_iterator(root))
            require(entry.path().filename().string().find(".tmp-") == std::string::npos, "race left a temporary file");
        std::filesystem::remove_all(root);
    });

    run("UX-006/review: named Save never replaces current/previous recovery, even with consent", [] {
        const auto root = freshDir("named-store-reserved");
        PatternStore store(root / "PatternLab");
        store.save(dto(1));
        store.save(dto(2));
        const std::vector<std::filesystem::path> reserved {
            store.currentPath(), store.previousPath(), store.directory() / "subdir" / ".." / "current.tb3pattern"};
        for (const auto& target : reserved) {
            const auto canonical = store.directory() / target.filename();
            const auto before = juce::File(juce::String(canonical.wstring().c_str())).loadFileAsString();
            bool rejected = false;
            try { store.saveNamed(target, dto(99), "A", true); } catch (const std::invalid_argument&) { rejected = true; }
            require(rejected, "reserved recovery target accepted: " + target.string());
            require(juce::File(juce::String(canonical.wstring().c_str())).loadFileAsString() == before,
                    "reserved recovery bytes changed: " + target.string());
        }
#ifdef _WIN32
        bool caseAliasRejected = false;
        try { store.saveNamed(store.directory() / "CURRENT.TB3PATTERN", dto(99), "A", true); }
        catch (const std::invalid_argument&) { caseAliasRejected = true; }
        require(caseAliasRejected, "case-insensitive recovery alias accepted on Windows");
#endif
        std::filesystem::remove_all(root);
    });
}

// ---------------------------------------------------------------- controller

void controllerTests() {
    run("UX-006/controller: A/B named save/load are lossless, independent and send zero MIDI", [] {
        const auto root = freshDir("named-controller");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto originalA = dto(51, 16, 121.5);
        const auto originalB = dto(52, 12, 132.0);
        const auto changedA = dto(61, 8, 141.0);
        const auto changedB = dto(62, 20, 142.0);
        require(view.send("savePattern", obj({{"pattern", originalA}, {"candidatePattern", originalB}, {"slot", "B"}}))["ok"].equals(true),
                "initial A/B setup failed");
        const auto aPath = root / "A-name.tb3pattern";
        const auto bPath = root / "B-name.tb3pattern";
        const auto recoveryFile = juce::File(juce::String(c.store().currentPath().wstring().c_str()));
        const auto recoveryBefore = recoveryFile.loadFileAsString();
        const auto before = rig.transport.sent().size();
        require(c.saveNamedPattern("A", aPath, false) && c.saveNamedPattern("B", bPath, false),
                "named saves failed: " + c.lastStatus().text.toStdString());
        require(json(PatternStore(root).loadNamed(aPath).dto) == json(originalA)
                    && json(PatternStore(root).loadNamed(bPath).dto) == json(originalB),
                "controller did not save the complete selected DTOs");
        require(c.namedPatternPath("A") == aPath && c.namedPatternPath("B") == bPath, "Save As references missing");
        require(recoveryFile.loadFileAsString() == recoveryBefore, "named save rewrote the recovery project");
        require(c.playbackSource() == "B" && c.playbackSlot() == "B", "named save changed playback selection");

        require(view.send("savePattern", obj({{"pattern", changedA}, {"candidatePattern", changedB}, {"slot", "B"}}))["ok"].equals(true),
                "A/B edit setup failed");
        require(!c.loadNamedPattern(aPath, "A", false), "cancelled Load replaced A");
        require(json(c.patternDto()) == json(changedA) && json(c.candidatePatternDto()) == json(changedB),
                "cancelled Load changed working patterns");
        require(c.loadNamedPattern(aPath, "A", true), "confirmed A load failed: " + c.lastStatus().text.toStdString());
        require(json(c.patternDto()) == json(originalA) && json(c.candidatePatternDto()) == json(changedB)
                    && c.playbackSource() == "B" && json(c.playbackPatternDto()) == json(changedB),
                "A load changed B, playback selection or KEEP-independent candidate state");
        require(json(view.lastOf("loadPattern")["payload"]["pattern"]) == json(originalA)
                    && json(view.lastOf("loadPattern")["payload"]["candidatePattern"]) == json(changedB)
                    && view.lastOf("loadPattern")["payload"]["source"] == "B",
                "WebView did not receive the independent loaded state");

        c.setPlaybackSource("A");
        require(c.loadNamedPattern(bPath, "B", true), "confirmed B load failed: " + c.lastStatus().text.toStdString());
        require(json(c.patternDto()) == json(originalA) && json(c.candidatePatternDto()) == json(originalB)
                    && c.playbackSource() == "A" && json(c.playbackPatternDto()) == json(originalA),
                "B load changed A or playback selection");
        const auto recovered = PatternStore(root / "PatternLab").load();
        require(recovered.status == LoadStatus::Loaded && json(recovered.dto) == json(originalA)
                    && json(recovered.candidateDto) == json(originalB) && recovered.playbackSource == "A",
                "named load did not persist the complete independent A/B state");
        require(!c.saveNamedPattern("A", aPath, false) && json(PatternStore(root).loadNamed(aPath).dto) == json(originalA),
                "controller Save bypassed overwrite consent");

        const auto broken = root / "broken.tb3pattern";
        { std::ofstream out(broken, std::ios::binary); out << "{"; }
        const auto beforeFailureA = json(c.patternDto());
        const auto beforeFailureB = json(c.candidatePatternDto());
        require(!c.loadNamedPattern(broken, "A", true) && !c.loadNamedPattern(c.store().currentPath(), "A", true),
                "corrupt or recovery file was accepted as a named pattern");
        require(json(c.patternDto()) == beforeFailureA && json(c.candidatePatternDto()) == beforeFailureB,
                "failed named load partially replaced the working state");
        require(rig.transport.sent().size() == before, "named save/load emitted MIDI or SysEx");
        require(!std::filesystem::exists(root / "Library"), "named pattern actions touched sound presets");
        std::filesystem::remove_all(root);
    });

    run("I1/function chain: generate -> vary -> save -> close -> reopen -> same pattern/params -> SMF out -> SMF in -> preview -> stop", [] {
        const auto root = freshDir("chain");
        EngineRig rig;
        rig.connect();
        const auto p1 = dto(7);
        auto p2 = dto(8);
        {
            Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
            ScriptedView view(c);
            const auto hello = view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            require(hello["ok"].equals(true) && hello["result"]["version"].equals(1), "hello failed");
            require(view.countReceived("loadPattern") == 0, "loadPattern without a stored pattern");
            // Generate (page) -> save to native; Vary (page) -> save again.
            require(view.send("savePattern", obj({{"pattern", p1}}))["ok"].equals(true), "save generated failed");
            require(view.send("savePattern", obj({{"pattern", p2}}))["result"]["stored"].equals(true), "save varied failed");
        } // close
        {
            Controller c(rig.engine, rig.transport, root / "PatternLab", 2); // reopen
            require(c.startupLoad().status == LoadStatus::Loaded && json(c.patternDto()) == json(p2), "reopen lost the pattern");
            ScriptedView view(c);
            view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            const auto load = view.lastOf("loadPattern");
            require(!load.isVoid() && json(load["payload"]["pattern"]) == json(p2), "reopened page did not get the same pattern");
            require(load["payload"]["pattern"]["generator"]["params"]["fraction"].equals(0.3), "generator params lost");
            // SMF export through the page's generator logic, native file write.
            const auto smfFile = juce::File(juce::String((root / "out.mid").wstring().c_str()));
            bool exported = false;
            c.exportSmf(smfFile, [&](bool ok) { exported = ok; });
            require(exported && smfFile.existsAsFile(), "SMF export failed: " + c.lastStatus().text.toStdString());
            juce::MemoryBlock written;
            smfFile.loadFileAsData(written);
            require(written.getSize() == minimalSmf().size() && std::memcmp(written.getData(), "MThd", 4) == 0, "SMF bytes wrong");
            // SMF import: native reads the file, the page converts, native stores and pushes it back.
            bool imported = false;
            c.importSmf(smfFile, [&](bool ok) { imported = ok; });
            require(imported, "SMF import failed: " + c.lastStatus().text.toStdString());
            require(c.patternDto()["generator"]["seed"].equals(42), "imported pattern not the native state");
            const auto pushed = view.lastOf("loadPattern");
            require(pushed["payload"]["assumptions"].size() == 2, "import losses not handed to the page");
            require(PatternStore(root / "PatternLab").load().dto["generator"]["seed"].equals(42), "import not persisted");
            // Preview through the core transport (release switch on, identity confirmed), then stop.
            c.setHardwarePlaybackReleased(true);
            const auto start = rig.transport.sent().size();
            const auto t0 = Clock::now();
            require(view.send("play")["result"]["playing"].equals(true), "play failed: " + c.lastStatus().text.toStdString());
            for (int ms = 0; ms <= 1500; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
            require(view.lastEvent("playbackState")["payload"]["playing"].equals(true), "page not told about playback");
            require(view.send("stop")["result"]["playing"].equals(false), "stop failed");
            const auto sent = rig.transport.sent();
            std::vector<Bytes> out(sent.begin() + static_cast<std::ptrdiff_t>(start), sent.end());
            require(std::count_if(out.begin(), out.end(), isNoteOn) > 0, "preview sent no notes");
            require(openNotes(out) == 0 && isAllNotesOff(out.back()), "hanging note after stop");
            require(std::none_of(out.begin(), out.end(), [](const Bytes& b) { return !b.empty() && b[0] == 0xf0; }),
                    "SysEx in the chain (pattern memory write?)");
        }
        std::filesystem::remove_all(root);
    });

    run("I1/controller: play without release or identity -> error, 0 bytes, page told", [] {
        const auto root = freshDir("locked");
        EngineRig rig;
        rig.connect(true);
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(3)}}));
        const auto before = rig.transport.sent().size();
        auto r = view.send("play");
        require(r["ok"].equals(false) && r["error"]["code"] == "HANDLER_ERROR"
                    && r["error"]["message"].toString().contains("gesperrt"), "locked play not refused clearly");
        c.panic();
        require(rig.transport.sent().size() == before, "bytes without release");
        // Release on, but a new session without identity.
        c.setHardwarePlaybackReleased(true);
        rig.connect(false);
        const auto unconfirmed = rig.transport.sent().size();
        r = view.send("play");
        require(r["ok"].equals(false) && r["error"]["message"].toString().contains("Identity"), "unconfirmed play not refused");
        for (int ms = 0; ms < 1000; ms += 10) c.tick(Clock::now() + std::chrono::milliseconds(ms));
        require(rig.transport.sent().size() == unconfirmed, "bytes without identity");
        require(view.lastEvent("playbackState")["payload"]["playing"].equals(false), "page shows playing");
        std::filesystem::remove_all(root);
    });

    run("S3/A-B mutation nuance KEEP history: native transport emits the selected deterministic note sequence", [] {
        const auto root = freshDir("s3-selected-playback");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        c.setHardwarePlaybackReleased(true);
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto mutation = noteDto("mutation-b", {60, 62, 63, 65});
        const auto nuance = noteDto("nuance-b", {48, 50, 51, 53});
        const auto history = noteDto("history-a", {43, 45, 46, 48});
        const auto select = [&](const juce::var& source, const juce::var& playback, const juce::String& slot) {
            const auto response = view.send("savePattern", obj({{"pattern", source}, {"playbackPattern", playback}, {"slot", slot}}));
            require(response["ok"].equals(true), "selected pattern was not accepted: " + json(response).toStdString());
        };
        const auto advance = [&](int fromMs, int toMs) {
            const auto start = rig.transport.sent().size();
            for (int ms = fromMs; ms <= toMs; ms += 5)
                c.tick(Clock::time_point(std::chrono::milliseconds(ms)));
            const auto& sent = rig.transport.sent();
            return std::vector<Bytes>(sent.begin() + static_cast<std::ptrdiff_t>(start), sent.end());
        };
        const auto expectNotes = [](const std::vector<Bytes>& output, const std::vector<int>& expected, const char* phase) {
            const auto actual = noteOnPitches(output);
            std::string detail;
            for (const auto pitch : actual) detail += (detail.empty() ? "" : ",") + std::to_string(pitch);
            require(actual == expected, std::string("wrong outgoing MIDI notes after ") + phase + ": " + detail);
        };

        select(a, a, "A");
        const auto initialStart = rig.transport.sent().size();
        c.play(Clock::time_point(std::chrono::milliseconds(0)));
        require(c.player().playing(), "A did not start");
        (void)advance(0, 490);
        const auto& initialSent = rig.transport.sent();
        const std::vector<Bytes> initialOutput(initialSent.begin() + static_cast<std::ptrdiff_t>(initialStart), initialSent.end());
        expectNotes(initialOutput, {36, 38, 40, 41}, "initial A");

        select(a, mutation, "B"); // MUTATE selects candidate B without interrupting playback.
        require(c.patternDto()["id"] == "source-a" && c.playbackPatternDto()["id"] == "mutation-b" && c.playbackSlot() == "B",
                "native source and playback selection were conflated");
        require(PatternStore(root).load().dto["id"] == "source-a", "unkept candidate B was persisted as source");
        expectNotes(advance(495, 990), {60, 62, 63, 65}, "MUTATE at the next loop");

        select(a, nuance, "B"); // Nuance Explorer replaces candidate B.
        expectNotes(advance(995, 1490), {48, 50, 51, 53}, "Nuance Explorer at the next loop");

        select(a, a, "A"); // Tab returns to the source.
        expectNotes(advance(1495, 1990), {36, 38, 40, 41}, "Tab back to A");

        select(nuance, nuance, "A"); // KEEP makes the heard candidate the new source A.
        expectNotes(advance(1995, 2490), {48, 50, 51, 53}, "KEEP");

        c.stop();
        select(history, history, "A"); // History selection while stopped is authoritative for the next Play.
        const auto beforeHistory = rig.transport.sent().size();
        c.play(Clock::time_point(std::chrono::milliseconds(3000)));
        require(c.player().playing(), "History Play did not start");
        (void)advance(3000, 3490);
        const auto& sent = rig.transport.sent();
        const std::vector<Bytes> historyOutput(sent.begin() + static_cast<std::ptrdiff_t>(beforeHistory), sent.end());
        expectNotes(historyOutput, {43, 45, 46, 48}, "History Play while previously stopped");
        c.stop();
        require(openNotes(rig.transport.sent()) == 0, "A/B or variant selection left a hanging note");
        require(std::none_of(sent.begin() + static_cast<std::ptrdiff_t>(initialStart), sent.end(),
                             [](const Bytes& b) { return !b.empty() && b[0] == 0xf0; }),
                "selected playback emitted SysEx");
        std::filesystem::remove_all(root);
    });

    run("U2-FIX/KEEP and discard: removing the selected candidate falls back to A; TB-3 selection is unchanged", [] {
        const auto root = freshDir("u2-fix-remove-selected-candidate");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b", {60, 62, 63, 65});
        const auto kept = noteDto("kept-a", {48, 50, 51, 53});
        const auto save = [&](const juce::var& source, const juce::var& candidate, const juce::String& slot) {
            return view.send("savePattern", obj({{"pattern", source}, {"candidatePattern", candidate},
                                                {"playbackPattern", slot == "B" ? candidate : source}, {"slot", slot}}));
        };
        const auto requireFallback = [&](const char* operation) {
            require(c.playbackSource() == "A" && c.playbackSlot() == "A" && !c.hasCandidate(),
                    std::string(operation) + " left a missing candidate selected");
            const auto stored = PatternStore(root).load();
            require(stored.playbackSource == "A" && stored.playbackSlot == "A" && stored.candidateDto.isVoid(),
                    std::string(operation) + " did not persist the corrected A selection");
            require(!c.lastStatus().error, std::string(operation) + " left a stale error status");
        };

        require(save(a, b, "B")["ok"].equals(true), "initial candidate selection failed");
        require(save(kept, juce::var(), "A")["ok"].equals(true), "KEEP was rejected");
        require(c.patternDto()["id"] == "kept-a", "KEEP did not promote the candidate to A");
        requireFallback("KEEP");

        require(save(kept, b, "B")["ok"].equals(true), "candidate regeneration failed");
        require(save(kept, juce::var(), "A")["ok"].equals(true), "discard was rejected");
        require(c.patternDto()["id"] == "kept-a", "discard changed source A");
        requireFallback("discard");

        require(save(kept, b, "B")["ok"].equals(true), "second candidate regeneration failed");
        c.setPlaybackSource("TB3");
        require(save(kept, juce::var(), "A")["ok"].equals(true), "candidate removal with TB-3 selected was rejected");
        require(c.playbackSource() == "TB3" && !c.hasCandidate(), "candidate removal unnecessarily changed the TB-3 selection");
        require(PatternStore(root).load().playbackSource == "TB3", "TB-3 selection was not persisted");
        std::filesystem::remove_all(root);
    });

    run("U2-FIX/KEEP and discard during playback preserve the shared player and loop boundary", [] {
        const auto root = freshDir("u2-fix-remove-playing-candidate");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        c.setHardwarePlaybackReleased(true);
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b", {60, 62, 63, 65});
        const auto kept = noteDto("kept-a", {48, 50, 51, 53});
        const auto save = [&](const juce::var& source, const juce::var& candidate, const juce::String& slot) {
            const auto response = view.send("savePattern", obj({{"pattern", source}, {"candidatePattern", candidate},
                                                               {"playbackPattern", slot == "B" ? candidate : source}, {"slot", slot}}));
            require(response["ok"].equals(true), "save failed: " + json(response).toStdString());
        };
        const auto advance = [&](int fromMs, int toMs) {
            const auto start = rig.transport.sent().size();
            for (int ms = fromMs; ms <= toMs; ms += 5) c.tick(Clock::time_point(std::chrono::milliseconds(ms)));
            const auto& sent = rig.transport.sent();
            return std::vector<Bytes>(sent.begin() + static_cast<std::ptrdiff_t>(start), sent.end());
        };

        save(a, b, "B");
        c.play(Clock::time_point(std::chrono::milliseconds(0)));
        save(kept, juce::var(), "A");
        require(c.playing() && c.player().playing() && c.playbackSource() == "A", "KEEP stopped playback or left B selected");
        require(noteOnPitches(advance(0, 490)) == std::vector<int>({62, 63, 65}), "KEEP did not let the current B loop finish");
        require(noteOnPitches(advance(495, 990)) == std::vector<int>({48, 50, 51, 53}), "kept A did not start at the loop boundary");

        save(kept, b, "B");
        require(noteOnPitches(advance(995, 1190)) == std::vector<int>({60, 62}), "regenerated B did not start at the loop boundary");
        save(kept, juce::var(), "A");
        require(c.playing() && c.player().playing() && c.playbackSource() == "A", "discard stopped playback or left B selected");
        require(noteOnPitches(advance(1200, 1490)) == std::vector<int>({63, 65}), "discard did not let the current B loop finish");
        require(noteOnPitches(advance(1495, 1990)) == std::vector<int>({48, 50, 51, 53}), "A did not resume at the loop boundary after discard");
        c.stop();
        require(openNotes(rig.transport.sent()) == 0, "candidate removal left a hanging note");
        std::filesystem::remove_all(root);
    });

    run("S3/WebView recreate: source A and the active candidate B are restored separately", [] {
        const auto root = freshDir("s3-restore-selection");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView first(c);
        first.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b", {60, 62, 63, 65});
        first.send("savePattern", obj({{"pattern", a}, {"playbackPattern", b}, {"slot", "B"}}));
        c.detachView(first.id);
        ScriptedView restored(c);
        restored.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto load = restored.lastOf("loadPattern")["payload"];
        require(load["pattern"]["id"] == "source-a" && load["playbackPattern"]["id"] == "candidate-b" && load["slot"] == "B",
                "WebView recreate lost or conflated the A/B playback state");
        std::filesystem::remove_all(root);
    });

    run("U2/WebView and app restart restore an inactive manually edited candidate B", [] {
        const auto root = freshDir("u2-restore-ab");
        EngineRig rig;
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b-manual", {60, 62, 63, 65});
        {
            Controller c(rig.engine, rig.transport, root, 2);
            ScriptedView view(c);
            view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            view.send("savePattern", obj({{"pattern", a}, {"playbackPattern", a}, {"candidatePattern", b}, {"slot", "A"}}));
            require(c.hasCandidate() && c.playbackPatternDto()["id"] == "source-a", "inactive B changed playback A");
            c.detachView(view.id);
            ScriptedView recreated(c);
            recreated.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            const auto load = recreated.lastOf("loadPattern")["payload"];
            require(load["candidatePattern"]["id"] == "candidate-b-manual" && load["slot"] == "A", "WebView recreate lost inactive B");
        }
        {
            Controller reopened(rig.engine, rig.transport, root, 2);
            require(reopened.patternDto()["id"] == "source-a" && reopened.candidatePatternDto()["id"] == "candidate-b-manual",
                    "app restart lost A or manual B");
            ScriptedView view(reopened);
            view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            require(view.lastOf("loadPattern")["payload"]["candidatePattern"]["id"] == "candidate-b-manual", "restart did not deliver B");
        }
        std::filesystem::remove_all(root);
    });

    run("UX-007 F-02: partial BPM input never slows or stops the running TB-3 clock", [] {
        const auto root = freshDir("ux007-f02-bpm");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto save = [&](double tempo) {
            auto a = noteDto("source-a", {36, 38, 40, 41});
            a.getDynamicObject()->setProperty("tempo", tempo);
            const auto reply = view.send("savePattern", obj({{"pattern", a}, {"slot", "A"}}));
            require(reply["ok"].equals(true), "savePattern refused: " + json(reply).toStdString());
        };
        save(125.0);
        c.setPlaybackSource("TB3");
        const auto start = rig.transport.sent().size();
        c.play();
        require(c.hardwareClockRunning(), "TB-3 clock did not start");
        // What the BPM field delivered while "139" was typed over "125": 1 -> 13 -> 139. At 1 BPM the
        // next F8 would be due after 2.5 s, at 13 BPM after 192 ms: the TB-3 shows "---" and stops.
        for (const double partial : {1.0, 13.0}) {
            save(partial);
            const auto before = rig.transport.sent().size();
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
            const auto clocks = rig.transport.sent().size() - before; // 125 BPM: about 20
            require(clocks >= 10, "partial tempo " + std::to_string(partial) + " starved the clock: "
                                      + std::to_string(clocks) + " F8 in 400 ms");
        }
        save(300.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto before = rig.transport.sent().size();
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        require(rig.transport.sent().size() - before >= 30, "a complete tempo was not taken over by the running clock");
        const auto all = rig.transport.sent();
        require(c.playing() && std::count(all.begin() + static_cast<std::ptrdiff_t>(start), all.end(), Bytes {0xfa}) == 1
                    && std::count(all.begin() + static_cast<std::ptrdiff_t>(start), all.end(), Bytes {0xfc}) == 0,
                "BPM input stopped or restarted the transport");
        c.stop();
        std::filesystem::remove_all(root);
    });

    run("UX-007 F-02: partial BPM input keeps the tempo of a playing software pattern", [] {
        const auto root = freshDir("ux007-f02-software");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto save = [&](double tempo) {
            auto a = noteDto("source-a", {36, 38, 40, 41});
            a.getDynamicObject()->setProperty("tempo", tempo);
            view.send("savePattern", obj({{"pattern", a}, {"slot", "A"}}));
        };
        save(120.0); // 4 steps = 500 ms per loop
        const auto t0 = Clock::now();
        c.play(t0);
        save(1.0);
        for (int ms = 0; ms <= 1900; ms += 10) c.tick(t0 + std::chrono::milliseconds(ms));
        require(c.player().notesOn() == 16, "partial tempo reached the playing pattern: "
                                                + std::to_string(c.player().notesOn()) + " notes instead of 16");
        c.stop();
        std::filesystem::remove_all(root);
    });

    run("U2-FIX2/transport: FA + independent 24 PPQN clock, global tempo and safe stop paths", [] {
        const auto root = freshDir("u2-fix2-hardware-transport");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        auto a = noteDto("source-a", {36, 38, 40, 41});
        a.getDynamicObject()->setProperty("tempo", 90.0);
        const auto b = noteDto("candidate-b", {60, 62, 63, 65});
        c.setPlaybackSource("A");
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", a}, {"candidatePattern", b}, {"slot", "A"}}));
        c.setPlaybackSource("TB3");
        const auto start = rig.transport.sent().size();
        const auto startedAt = Clock::now();
        const auto played = view.send("play");
        require(played["ok"].equals(true) && played["result"]["playing"].equals(true), "WebView TB-3 play returned an error: " + json(played).toStdString());
        require(c.playing() && !c.player().playing() && c.hardwareClockRunning(), "TB-3 clock did not start");
        require(c.lastStatus().text.contains("90") && !c.lastStatus().text.contains("130"),
                "hardware clock did not use the global transport tempo");
        require(waitForClocks(rig.transport, 0, 6), "clock needs UI ticks or did not emit six F8 messages");
        const auto sixClocksMs = std::chrono::duration<double, std::milli>(Clock::now() - startedAt).count();
        require(sixClocksMs >= 100.0 && sixClocksMs < 1000.0,
                "90 BPM / 24 PPQN timing or single-clock guarantee failed: " + std::to_string(sixClocksMs) + " ms");
        auto all = rig.transport.sent();
        std::vector<Bytes> out(all.begin() + static_cast<std::ptrdiff_t>(start), all.end());
        require(!out.empty() && out.front() == Bytes {0xfa}, "FA missing or not first");
        require(std::none_of(out.begin(), out.end(), isNoteOn), "internal TB-3 sequencer emitted software-pattern notes");
        require(!c.lastStatus().text.contains("l\xC3\xA4uft") && c.lastStatus().text.contains("nicht r\xC3\xBC" "ckbest\xC3\xA4tigt")
                    && view.lastEvent("playbackState")["payload"]["hardwarePlaybackConfirmed"].equals(false),
                "TB-3 Start was reported as confirmed hardware playback without device feedback");

        c.setPlaybackSource("A");
        all = rig.transport.sent();
        out.assign(all.begin() + static_cast<std::ptrdiff_t>(start), all.end());
        require(!c.playing() && !c.hardwareClockRunning(), "TB-3 -> A left the hardware clock active");
        requireNoClockAfterLastStop(out);
        require(isAllNotesOff(out.back()), "TB-3 -> A did not end with All Notes Off");

        const auto softwareStart = rig.transport.sent().size();
        c.play(Clock::time_point(std::chrono::milliseconds(1000)));
        require(c.player().playing() && c.playbackSource() == "A", "A did not start after explicit safe transition");
        c.setPlaybackSource("B");
        require(c.player().playing() && c.playbackSlot() == "B" && c.playbackPatternDto()["id"] == "candidate-b",
                "A -> B did not stay on the shared loop-boundary player");
        c.stop();
        all = rig.transport.sent();
        require(clockCount(std::vector<Bytes>(all.begin() + static_cast<std::ptrdiff_t>(softwareStart), all.end())) == 0,
                "Pattern-Lab playback emitted an additional clock");

        c.setPlaybackSource("TB3");
        auto phaseStart = rig.transport.sent().size();
        c.play(Clock::time_point(std::chrono::milliseconds(2000)));
        require(waitForClocks(rig.transport, clockCount(rig.transport.sent()), 2), "no clock before Panic");
        c.panic();
        all = rig.transport.sent();
        out.assign(all.begin() + static_cast<std::ptrdiff_t>(phaseStart), all.end());
        require(!c.playing() && !c.hardwareClockRunning() && std::any_of(out.begin(), out.end(), isAllSoundOff),
                "Panic did not stop the clock and send All Sound Off");
        requireNoClockAfterLastStop(out);

        phaseStart = rig.transport.sent().size();
        c.play(Clock::time_point(std::chrono::milliseconds(3000)));
        require(waitForClocks(rig.transport, clockCount(rig.transport.sent()), 2), "no clock before user Stop");
        c.stop();
        all = rig.transport.sent();
        out.assign(all.begin() + static_cast<std::ptrdiff_t>(phaseStart), all.end());
        require(!c.playing() && !c.hardwareClockRunning(), "user Stop left the hardware clock active");
        requireNoClockAfterLastStop(out);

        c.play(Clock::time_point(std::chrono::milliseconds(4000)));
        require(waitForClocks(rig.transport, clockCount(rig.transport.sent()), 2), "no clock before Disconnect");
        rig.engine.disconnect();
        c.tick(Clock::time_point(std::chrono::milliseconds(4001)));
        require(!c.playing() && !c.hardwareClockRunning() && !rig.engine.patternPlaybackActive(),
                "hardware disconnect left transport or clock active");
        const auto disconnected = rig.transport.sent().size();
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        require(rig.transport.sent().size() == disconnected, "messages emitted after Disconnect");
        std::filesystem::remove_all(root);
    });

    run("U2-FIX2/shutdown: controller destruction ends FA/F8 playback with FC", [] {
        const auto root = freshDir("u2-fix2-shutdown");
        EngineRig rig;
        rig.connect();
        {
            Controller c(rig.engine, rig.transport, root, 2);
            c.setHardwarePlaybackReleased(true);
            c.setPlaybackSource("TB3");
            c.play();
            require(waitForClocks(rig.transport, 0, 2), "no clock before Shutdown");
        }
        require(!rig.engine.patternPlaybackActive(), "Shutdown left pattern playback active");
        const auto out = rig.transport.sent();
        requireNoClockAfterLastStop(out);
        const auto stopped = out.size();
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        require(rig.transport.sent().size() == stopped, "clock survived controller destruction");
        std::filesystem::remove_all(root);
    });

    run("S2/normal mode: each conscious Play grants one playback session; identity stays mandatory", [] {
        const auto root = freshDir("s2-normal-play");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(31)}}));
        const auto t0 = Clock::now();
        for (int ms = 0; ms < 200; ms += 10) c.tick(t0 + std::chrono::milliseconds(ms));
        require(!c.player().playing() && !c.player().hardwarePlaybackReleased() && rig.transport.sent().empty(),
                "normal startup released or started playback");
        auto r = view.send("play");
        require(r["ok"].equals(false) && !c.player().playing() && !c.player().hardwarePlaybackReleased()
                    && rig.transport.sent().empty(),
                "normal Play without a confirmed TB-3 was not refused with zero bytes");
        rig.connect();
        const auto start = rig.transport.sent().size();
        r = view.send("play");
        require(r["ok"].equals(true) && c.player().playing() && c.player().hardwarePlaybackReleased(),
                "conscious normal Play did not grant and start playback: " + c.lastStatus().text.toStdString());
        for (int ms = 0; ms <= 150; ms += 5) c.tick(t0 + std::chrono::milliseconds(200 + ms));
        c.stop();
        require(!c.player().playing() && !c.player().hardwarePlaybackReleased(),
                "normal Stop did not revoke the action-scoped release");
        const auto sent = rig.transport.sent();
        const std::vector<Bytes> out(sent.begin() + static_cast<std::ptrdiff_t>(start), sent.end());
        require(std::count_if(out.begin(), out.end(), isNoteOn) > 0, "normal playback sent no notes");
        require(openNotes(out) == 0 && isAllNotesOff(out.back()), "normal Stop left a hanging note");
        require(std::none_of(out.begin(), out.end(), [](const Bytes& b) { return !b.empty() && b[0] == 0xf0; }),
                "normal playback sent SysEx or a pattern-memory write");
        std::filesystem::remove_all(root);
    });

    run("S2/normal reconnect: cleanup only, no automatic restart and no replay", [] {
        const auto root = freshDir("s2-normal-reconnect");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(37)}}));
        const auto t0 = Clock::now();
        c.play(t0);
        for (int ms = 0; ms <= 30; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        require(c.player().playing(), "normal reconnect test could not start playback");
        rig.engine.disconnect();
        c.tick(t0 + std::chrono::milliseconds(35));
        require(!c.player().playing() && c.player().lastStopReason() == tb3::pattern::StopReason::Disconnected,
                "disconnect did not stop normal playback");
        rig.connect();
        const auto reconnectStart = rig.transport.sent().size();
        for (int ms = 40; ms <= 1000; ms += 10) c.tick(t0 + std::chrono::milliseconds(ms));
        const auto all = rig.transport.sent();
        const std::vector<Bytes> fresh(all.begin() + static_cast<std::ptrdiff_t>(reconnectStart), all.end());
        require(std::none_of(fresh.begin(), fresh.end(), isNoteOn), "Note On replayed after normal reconnect");
        require(fresh.size() <= 1 && (fresh.empty() || isAllNotesOff(fresh.front())),
                "unexpected output after normal reconnect");
        require(!c.player().playing() && !c.player().hardwarePlaybackReleased(),
                "normal reconnect restarted playback or left a permanent release");
        require(openNotes(all) == 0, "normal reconnect left a hanging note");
        std::filesystem::remove_all(root);
    });

    run("G3/controller: identity changes reach the page after disconnect and reconnect", [] {
        const auto root = freshDir("identity-events");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        c.setHardwarePlaybackReleased(true);
        require(view.lastEvent("playbackState")["payload"]["identityConfirmed"].equals(false),
                "disconnected page does not show unconfirmed identity");

        rig.connect();
        require(rig.engine.writesAllowed(), "fake identity not confirmed");
        c.tick();
        require(view.lastEvent("playbackState")["payload"]["identityConfirmed"].equals(true),
                "page kept stale unconfirmed identity after reconnect");

        rig.engine.disconnect();
        c.tick();
        require(view.lastEvent("playbackState")["payload"]["identityConfirmed"].equals(false),
                "page kept confirmed identity after disconnect");

        rig.connect();
        c.tick();
        require(view.lastEvent("playbackState")["payload"]["identityConfirmed"].equals(true),
                "page did not recover after a second reconnect");
        std::filesystem::remove_all(root);
    });

    run("I1/controller: savePattern validates (BAD_SCHEMA), generate is NOT_IMPLEMENTED, hello needs maxVersion", [] {
        const auto root = freshDir("validate");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        auto r = view.send("hello", obj({{"side", "web"}}));
        require(r["error"]["code"] == "VERSION_MISMATCH", "hello without maxVersion accepted");
        auto bad = dto(1);
        bad["steps"][0].getDynamicObject()->setProperty("p", 200);
        r = view.send("savePattern", obj({{"pattern", bad}}));
        require(r["error"]["code"] == "BAD_SCHEMA" && !c.hasPattern(), "invalid DTO stored");
        require(!std::filesystem::exists(root / "current.tb3pattern"), "invalid DTO written");
        const auto valid = dto(2);
        require(view.send("savePattern", obj({{"pattern", valid}, {"playbackPattern", valid}, {"slot", "A"}}))["ok"].equals(true), "valid selection failed");
        r = view.send("savePattern", obj({{"pattern", valid}, {"playbackPattern", bad}, {"slot", "B"}}));
        require(r["error"]["code"] == "BAD_SCHEMA" && c.playbackSlot() == "A", "invalid playback DTO changed the selection");
        r = view.send("savePattern", obj({{"pattern", valid}, {"playbackPattern", valid}, {"slot", "C"}}));
        require(r["error"]["code"] == "BAD_SCHEMA" && c.playbackSlot() == "A", "invalid slot changed the selection");
        require(view.send("generate")["error"]["code"] == "NOT_IMPLEMENTED", "generate not NOT_IMPLEMENTED");
        require(view.send("importSMF")["error"]["code"] == "NOT_IMPLEMENTED", "JS->native importSMF accepted");
        std::filesystem::remove_all(root);
    });

    run("I1/controller: SMF errors are reported (no file, not MThd, too big, page failure, page timeout)", [] {
        const auto root = freshDir("smf-errors");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(5)}}));
        bool ok = true;
        c.importSmf(juce::File(juce::String((root / "missing.mid").wstring().c_str())), [&](bool r) { ok = r; });
        require(!ok && c.lastStatus().error && c.lastStatus().text.contains("nicht gefunden"), "missing file not reported");
        const auto text = juce::File(juce::String((root / "text.mid").wstring().c_str()));
        text.replaceWithText("not a midi file");
        c.importSmf(text, [&](bool r) { ok = r; });
        require(!ok && c.lastStatus().text.contains("MThd"), "non-SMF not reported");
        const auto big = juce::File(juce::String((root / "big.mid").wstring().c_str()));
        juce::MemoryBlock block(maxImportSmfBytes + 1, true);
        std::memcpy(block.getData(), "MThd", 4);
        big.replaceWithData(block.getData(), block.getSize());
        c.importSmf(big, [&](bool r) { ok = r; });
        require(!ok && c.lastStatus().text.contains("128 KiB"), "oversized SMF not reported");
        view.answer = [](const juce::var&) { return juce::var(); }; // page reports an error
        c.exportSmf(juce::File(juce::String((root / "x.mid").wstring().c_str())), [&](bool r) { ok = r; });
        require(!ok && c.lastStatus().text.contains("scripted failure"), "page error not shown");
        require(!std::filesystem::exists(root / "x.mid"), "failed export wrote a file");
        view.autoAnswer = false; // page does not answer
        const auto t0 = Clock::now();
        c.exportSmf(juce::File(juce::String((root / "y.mid").wstring().c_str())), [&](bool r) { ok = r; });
        c.tick(t0 + std::chrono::milliseconds(2100));
        require(!ok && c.lastStatus().text.contains("TIMEOUT"), "export timeout not shown");
        require(json(c.patternDto()) == json(dto(5)), "failed SMF actions changed the pattern");
        std::filesystem::remove_all(root);
    });

    run("S1/E3: hiding continues playback; returning shows the live native state", [] {
        const auto root = freshDir("hide-continues");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        c.setViewVisible(true);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(9)}}));
        c.setHardwarePlaybackReleased(true);
        const auto t0 = Clock::now();
        c.play(t0);
        c.tick(t0 + std::chrono::milliseconds(20));
        require(c.player().playing(), "not playing");
        view.visible = false;
        c.setViewVisible(false);
        const auto hidden = rig.transport.sent().size();
        for (int ms = 30; ms < 500; ms += 10) c.tick(t0 + std::chrono::milliseconds(ms));
        require(c.player().playing() && rig.transport.sent().size() > hidden, "hiding stopped the pattern or its notes");
        view.visible = true;
        c.setViewVisible(true);
        require(view.lastEvent("playbackState")["payload"]["playing"].equals(true), "page did not receive the running state on return");
        c.stop();
        require(openNotes(rig.transport.sent()) == 0 && !c.player().playing(), "stop after returning left a hanging note");
        std::filesystem::remove_all(root);
    });

    run("S1/WebView recreate x5 during playback: one listener, current state, no double delivery", [] {
        const auto root = freshDir("recreate-playing");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView first(c);
        first.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        first.send("savePattern", obj({{"pattern", dto(11)}}));
        c.setHardwarePlaybackReleased(true);
        c.play();
        require(c.player().playing(), "playback did not start before WebView recreation");
        for (int i = 0; i < 5; ++i) {
            auto old = std::make_unique<ScriptedView>(c);
            c.detachView(old->id); // the component destroys the browser
            ScriptedView fresh(c);
            require(c.bridge().listenerCount() == 1, "more than one listener");
            fresh.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            require(fresh.countReceived("loadPattern") == 1, "state not delivered exactly once after recreate");
            require(json(fresh.lastOf("loadPattern")["payload"]["pattern"]) == json(dto(11)), "recreate changed the pattern");
            require(c.player().playing() && fresh.lastEvent("playbackState")["payload"]["playing"].equals(true),
                    "recreate stopped playback or delivered a stale state");
            require(old->received.empty(), "old view got messages after it was replaced");
            c.detachView(fresh.id);
        }
        c.stop();
        require(openNotes(rig.transport.sent()) == 0, "hanging note after WebView recreation test");
        std::filesystem::remove_all(root);
    });

    run("I1/shutdown: controller destroyed while playing with open requests: Note Offs, no dead callbacks", [] {
        const auto root = freshDir("shutdown");
        EngineRig rig;
        rig.connect();
        int doneCalls = 0;
        {
            Controller c(rig.engine, rig.transport, root, 2);
            ScriptedView view(c);
            view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
            view.send("savePattern", obj({{"pattern", dto(4)}}));
            c.setHardwarePlaybackReleased(true);
            const auto t0 = Clock::now();
            c.play(t0);
            c.tick(t0 + std::chrono::milliseconds(10));
            view.autoAnswer = false;
            c.exportSmf(juce::File(juce::String((root / "late.mid").wstring().c_str())), [&](bool) { ++doneCalls; });
            std::vector<std::function<void()>> posted;
            c.setPostFunction([&](std::function<void()> f) { posted.push_back(std::move(f)); });
            c.receiveFromView(view.id, req("never", "ready"), [&](const juce::String&) { ++doneCalls; });
        }
        require(doneCalls == 0, "a callback ran after shutdown");
        require(openNotes(rig.transport.sent()) == 0 && !rig.engine.patternPlaybackActive(), "shutdown left a note or the lock");
        std::filesystem::remove_all(root);
    });

    run("I1/controller: startup with a corrupt pattern file reports it and starts without a pattern", [] {
        const auto root = freshDir("startup-corrupt");
        { std::ofstream out(root / "current.tb3pattern", std::ios::binary); out << "{"; }
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2);
        require(!c.hasPattern() && c.startupLoad().status == LoadStatus::Corrupt, "corrupt file loaded");
        require(c.lastStatus().error && c.lastStatus().text.contains("defekt"), "corrupt file not reported");
        std::filesystem::remove_all(root);
    });
}

// ------------------------------------------------- mixed test with a real outbound queue

// The production queue (AsyncMidiSender, used by JuceMidiTransport) behind a
// test transport whose device write can be held: messages really wait in the queue.
class QueuedTransport final : public studio::midi::IMidiTransport {
public:
    std::vector<studio::midi::MidiPort> enumeratePorts() const override { return {}; }
    bool open(const std::string& in, const std::string& out) override {
        if (in != "q-in" || out != "q-out") return false;
        sender_ = std::make_unique<AsyncMidiSender>([this](const AsyncMidiSender::Message& m) {
            std::unique_lock lock(mutex_);
            changed_.wait(lock, [this] { return !hold_ || releaseAll_; });
            delivered_.push_back(m);
        });
        return true;
    }
    void close() override {
        if (!sender_) return;
        { std::lock_guard lock(mutex_); releaseAll_ = true; }
        changed_.notify_all();
        discarded_ = sender_->cancel();
        sender_.reset();
        { std::lock_guard lock(mutex_); releaseAll_ = false; }
    }
    bool isOpen() const override { return sender_ != nullptr; }
    bool send(std::span<const std::uint8_t> m) override { return sender_ && sender_->send(m); }
    void setMessageHandler(MessageHandler h) override { handler_ = std::move(h); }
    void setDisconnectHandler(DisconnectHandler h) override { disconnect_ = std::move(h); }
    std::size_t discardedOnLastClose() const override { return discarded_; }
    void inject(const Bytes& b) { if (handler_) handler_(b); }
    void hold(bool on) { { std::lock_guard lock(mutex_); hold_ = on; } changed_.notify_all(); }
    void cableUnplugged() { close(); if (disconnect_) disconnect_(); }
    bool flush() { return !sender_ || sender_->flush(); }
    std::vector<Bytes> delivered() { std::lock_guard lock(mutex_); return delivered_; }
private:
    std::unique_ptr<AsyncMidiSender> sender_;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool hold_ { false };
    bool releaseAll_ { false };
    std::vector<Bytes> delivered_;
    std::size_t discarded_ { 0 };
    MessageHandler handler_;
    DisconnectHandler disconnect_;
};

void recordingFallbackTests() {
    run("MIDI-Fallback/controller refuses the recording test without release and sends zero bytes", [] {
        const auto root = freshDir("recording-locked");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        const auto before = rig.transport.sent().size();
        c.startRecordingTest();
        require(!c.recordingTestActive() && c.lastStatus().error, "locked recording test was not refused");
        require(rig.transport.sent().size() == before, "locked recording test sent MIDI");
        std::filesystem::remove_all(root);
    });

    run("MIDI-Fallback/controller sends FA, clock, one eight-step pass and FC", [] {
        const auto root = freshDir("recording-pass");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        const auto before = rig.transport.sent().size();
        const auto t0 = Clock::now();
        c.startRecordingTest(t0);
        require(c.recordingTestActive() && c.player().playing() && c.hardwareClockRunning(), "recording test did not start");
        require(waitForClocks(rig.transport, clockCount(rig.transport.sent()), 1), "recording test sent no MIDI clock");
        for (int ms = 0; ms <= 1700; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        const auto out = rig.transport.sent();
        require(!c.recordingTestActive() && !c.player().playing() && !c.hardwareClockRunning(), "recording test did not finish");
        require(!c.lastStatus().error, "recording test reported an error after a complete pass");
        require(std::count(out.begin(), out.end(), Bytes {0xfa}) == 1, "recording test must send exactly one FA");
        const auto firstStart = std::find(out.begin(), out.end(), Bytes {0xfa});
        const auto firstNote = std::find_if(out.begin(), out.end(), isNoteOn);
        require(firstStart < firstNote, "first Note On was emitted before FA");
        require(std::count(out.begin(), out.end(), Bytes {0xfc}) == 1, "recording test must send exactly one FC");
        require(std::count_if(out.begin(), out.end(), isNoteOn) == 5, "controller recording pass Note On count wrong");
        require(std::count_if(out.begin(), out.end(), [](const Bytes& m) {
                    return m.size() == 3 && m[0] == 0xb1 && (m[1] == 102 || m[1] == 103); }) == 16,
                "controller recording pass articulation CC count wrong");
        require(std::none_of(out.begin() + static_cast<std::ptrdiff_t>(before), out.end(), [](const Bytes& m) {
                    return !m.empty() && m[0] == 0xf0; }), "recording test sent SysEx");
        requireNoClockAfterLastStop(out);
        require(openNotes(out) == 0, "recording test left a hanging note");
        std::filesystem::remove_all(root);
    });

    run("MIDI-Fallback/manual abort stops clock and is never reported as success", [] {
        const auto root = freshDir("recording-abort");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        const auto t0 = Clock::now();
        c.startRecordingTest(t0);
        c.tick(t0 + std::chrono::milliseconds(600));
        c.stop();
        require(!c.recordingTestActive() && !c.hardwareClockRunning() && c.lastStatus().error,
                "manual abort was not handled as an incomplete recording");
        const auto out = rig.transport.sent();
        require(std::count(out.begin(), out.end(), Bytes {0xfc}) == 1, "manual abort did not send FC");
        requireNoClockAfterLastStop(out);
        require(openNotes(out) == 0, "manual abort left a hanging note");
        std::filesystem::remove_all(root);
    });
    run("MIDI-Fallback/disconnect aborts without cleanup writes or replay", [] {
        const auto root = freshDir("recording-disconnect");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        c.setHardwarePlaybackReleased(true);
        const auto t0 = Clock::now();
        c.startRecordingTest(t0);
        c.tick(t0 + std::chrono::milliseconds(600));
        rig.transport.simulateDisconnect();
        const auto disconnected = rig.transport.sent().size();
        c.tick(t0 + std::chrono::milliseconds(605));
        require(!c.recordingTestActive() && !c.hardwareClockRunning() && c.lastStatus().error,
                "disconnect did not abort the recording test");
        require(rig.transport.sent().size() == disconnected, "disconnect cleanup wrote into the lost session");
        for (int ms = 610; ms <= 3000; ms += 10) c.tick(t0 + std::chrono::milliseconds(ms));
        require(rig.transport.sent().size() == disconnected, "recording test replayed after disconnect");
        std::filesystem::remove_all(root);
    });
}

// G1 finding B1: the self-test must never release playback while a MIDI session exists.
void directSysexControllerTests() {
    run("R2/direct SysEx controller: separate pitch release, cancel without DT1 and live result", [] {
        const auto root = freshDir("direct-sysex-probe");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        tb3::pattern::PrmDocument initial;
        initial.lastStep = 7;
        initial.gateWidth = 67;
        initial.patch = -1;
        for (auto& step : initial.steps) step = {36, 0, 0, 0};
        const auto answer = [&](const tb3::pattern::PrmDocument& document) {
            const auto frames = tb3::pattern::encodePatternDump(document);
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard <= 5 && pending->patternBlock, "controller pattern reads did not drain");
                rig.transport.inject(frames[tb3::pattern::patternBlockIndex(*pending->patternBlock)]);
            }
        };
        const auto start = rig.transport.sent().size();
        require(c.requestPitchProbeRead(), "pitch baseline rejected");
        answer(initial);
        c.tick();
        require(c.pitchProbeConfirmationPending() && c.pitchProbeBaseline() == 36 && c.pitchProbeTarget() == 37,
                "probe baseline/target not exposed");
        require(!c.confirmPitchProbeWrite(false), "cancel not reflected in return value");
        require(rig.transport.sent().size() == start + 5 && !c.pitchProbeConfirmationPending(),
                "cancel sent data or retained write confirmation");
        require(c.requestPitchProbeRead(), "fresh baseline after cancel rejected");
        answer(initial);
        c.tick();
        require(c.confirmPitchProbeWrite(true), "released pitch DT1 rejected");
        auto changed = initial;
        changed.steps[0].pitch = 37;
        answer(changed);
        c.tick();
        require(c.patternTransferStatus().state == tb3::engine::PatternTransferState::Verified,
                "controller did not report live verification");
        const auto messages = rig.transport.sent();
        require(std::count_if(messages.begin() + static_cast<std::ptrdiff_t>(start), messages.end(), [](const Bytes& m) {
                    return m.size() > 7 && m[0] == 0xf0 && m[6] == tb3::protocol::dt1Command; }) == 1,
                "controller probe did not send exactly one DT1");
        std::filesystem::remove_all(root);
    });

    run("R2/direct SysEx controller: B to current slot preserves A/playback and sends verified 196 bytes", [] {
        const auto root = freshDir("direct-sysex-full");
        EngineRig rig;
        rig.connect();
        Controller c(rig.engine, rig.transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        const auto a = noteDto("source-a", {36, 38, 40, 41});
        const auto b = noteDto("candidate-b", {48, 50, 51, 53});
        require(view.send("savePattern", obj({{"pattern", a}, {"candidatePattern", b}, {"slot", "A"}}))["ok"].equals(true),
                "A/B setup failed");
        c.setPlaybackSource("TB3");
        const auto beforeA = json(c.patternDto());
        tb3::pattern::PrmDocument initial;
        initial.lastStep = 7;
        initial.gateWidth = 71;
        initial.patch = -1;
        for (std::size_t i = 0; i < initial.steps.size(); ++i)
            initial.steps[i] = {60, 1, static_cast<int>(i >= 4), 1};
        const auto answer = [&](const tb3::pattern::PrmDocument& document) {
            const auto frames = tb3::pattern::encodePatternDump(document);
            int guard = 0;
            while (auto pending = rig.engine.pendingRequest()) {
                require(++guard <= 5 && pending->patternBlock, "full transfer reads did not drain");
                rig.transport.inject(frames[tb3::pattern::patternBlockIndex(*pending->patternBlock)]);
            }
        };
        require(c.prepareDirectTransfer("B", 34), "direct B read rejected");
        answer(initial);
        c.tick();
        require(c.directTransferConfirmationPending(), "full write was not held for separate confirmation");
        const auto writeStart = rig.transport.sent().size();
        require(c.confirmDirectTransfer(true), "confirmed B transfer rejected");
        const auto target = tb3::pattern::prepareStepTransfer(tb3::patternlab::toPatternData(c.candidatePatternDto()),
                                                              initial, 34, "B").document;
        const auto expected = tb3::pattern::encodePatternDump(target);
        const auto sent = rig.transport.sent();
        for (std::size_t i = 0; i < 5; ++i) require(sent[writeStart + i] == expected[i], "controller full DT1 content wrong");
        answer(target);
        c.tick();
        require(c.patternTransferStatus().state == tb3::engine::PatternTransferState::Verified,
                "controller full transfer not verified");
        require(c.lastStatus().text.contains("REALTIME REC") && c.lastStatus().text.contains("rEC")
                    && c.lastStatus().text.contains("kaltstarten"),
                "full transfer completion lacks the guided REALTIME REC cold-start save sequence");
        require(json(c.patternDto()) == beforeA && c.playbackSource() == "TB3", "direct B changed A or playback source");
        require(target.gateWidth == 71 && target.steps[4] == initial.steps[4],
                "read target template did not preserve gate width/inactive steps");
        std::filesystem::remove_all(root);
    });
}

void selfTestGuardTests() {
    const auto prepare = [](Controller& c) {
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        require(view.send("savePattern", obj({{"pattern", dto(7)}}))["ok"].equals(true), "save failed");
        c.detachView(view.id);
    };
    run("B1 self-test playback case is refused while a TB-3 is connected: switch untouched, zero bytes", [&] {
        const auto root = freshDir("b1-connected");
        EngineRig rig;
        rig.connect(); // identity confirmed: with the release switch a play would send notes
        Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
        prepare(c);
        const auto before = rig.transport.sent().size();
        std::vector<std::pair<std::string, bool>> lines;
        const bool ran = c.runSelfTestPlaybackCase([&](const juce::String& line, bool ok) { lines.emplace_back(line.toStdString(), ok); });
        const auto t0 = Clock::now();
        for (int ms = 0; ms <= 1000; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        require(!ran, "self-test playback case ran with a connected device");
        require(rig.transport.sent().size() == before, "self-test sent MIDI to a connected device");
        require(!c.player().hardwarePlaybackReleased() && !c.player().playing(), "self-test touched the release switch");
        require(lines.size() == 1 && !lines[0].second && lines[0].first.find("B1") != std::string::npos,
                "refusal is not reported as one failed self-test line");
        std::filesystem::remove_all(root);
    });
    run("B1 self-test playback case is refused while the identity is still pending", [&] {
        const auto root = freshDir("b1-pending");
        EngineRig rig;
        require(rig.engine.connect("fake-in", "fake-out"), "connect"); // ports open, no identity reply yet
        Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
        prepare(c);
        const auto before = rig.transport.sent().size();
        require(!c.runSelfTestPlaybackCase([](const juce::String&, bool) {}), "case ran with ports open");
        require(rig.transport.sent().size() == before && !c.player().hardwarePlaybackReleased(), "switch or bytes with ports open");
        std::filesystem::remove_all(root);
    });
    run("B1 self-test playback case still runs without any connection and leaves the switch off", [&] {
        const auto root = freshDir("b1-offline");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root / "PatternLab", 2);
        prepare(c);
        std::vector<bool> results;
        require(c.runSelfTestPlaybackCase([&](const juce::String&, bool ok) { results.push_back(ok); }), "case refused offline");
        require(results.size() == 2 && results[0] && results[1], "offline self-test lines are not both PASS");
        require(rig.transport.sent().empty() && !c.player().hardwarePlaybackReleased() && !c.player().playing(),
                "offline self-test left the switch on or sent bytes");
        std::filesystem::remove_all(root);
    });
}

void mixedQueueTests() {
    run("I1/mixed (real queue): pattern + editor CC + disconnect with waiting queue -> no hanging note, no old queue", [] {
        const auto root = freshDir("mixed");
        QueuedTransport transport;
        studio::core::StateStore state;
        studio::diagnostics::SessionLog log;
        studio::diagnostics::CapabilityReport capabilities;
        tb3::engine::Tb3Engine engine(transport, state, log, capabilities);
        const Bytes identity {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
        const auto connect = [&] {
            require(engine.connect("q-in", "q-out"), "connect");
            transport.inject(identity);
            int guard = 0;
            while (auto pending = engine.pendingRequest()) {
                require(++guard < 30, "drain");
                std::vector<std::uint8_t> data(pending->size, 0);
                transport.inject(tb3::protocol::encodeDt1(tb3::protocol::defaultDeviceId, pending->address, data));
            }
            require(transport.flush(), "flush");
        };
        connect();
        Controller c(engine, transport, root, 2);
        ScriptedView view(c);
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", dto(6)}}));
        c.setHardwarePlaybackReleased(true);
        const auto t0 = Clock::now();
        c.play(t0);
        for (int ms = 0; ms <= 300; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        require(transport.flush(), "flush 1");
        const auto beforeHold = transport.delivered().size();
        // The device write stalls; pattern events and an editor CC wait in the queue.
        transport.hold(true);
        require(engine.userSet("cutoff", 77), "editor change refused during playback");
        for (int ms = 305; ms <= 900; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        transport.cableUnplugged(); // disconnect with a waiting queue
        engine.tick();
        for (int ms = 905; ms <= 3000; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        require(!c.player().playing() && c.player().lastStopReason() == tb3::pattern::StopReason::Disconnected,
                "playback survived the disconnect");
        require(transport.discardedOnLastClose() > 0, "nothing was waiting in the queue (test precondition)");
        const auto delivered = transport.delivered();
        // At most the single write that was in progress got through after the hold.
        require(delivered.size() <= beforeHold + 1, "queued events reached the device after the disconnect");
        // Reconnect: nothing from the old queue or the old pattern is replayed.
        transport.hold(false);
        connect();
        const auto afterReconnect = transport.delivered().size();
        for (int ms = 3000; ms <= 6000; ms += 5) c.tick(t0 + std::chrono::milliseconds(ms));
        require(transport.flush(), "flush 2");
        const auto after = transport.delivered();
        std::vector<Bytes> fresh(after.begin() + static_cast<std::ptrdiff_t>(afterReconnect), after.end());
        require(std::none_of(fresh.begin(), fresh.end(), isNoteOn), "Note On replayed after reconnect");
        require(std::none_of(fresh.begin(), fresh.end(), [](const Bytes& b) { return b.size() == 3 && b[0] == 0xb1 && b[1] == 74; }),
                "editor CC replayed after reconnect");
        require(fresh.size() <= 1 && (fresh.empty() || isAllNotesOff(fresh[0])), "unexpected output after reconnect");
        // Everything the device got: no Note On is left without Note Off / All Notes Off.
        require(openNotes(after) == 0, "hanging note on the device");
        std::filesystem::remove_all(root);
    });
}

juce::var hashes(const std::filesystem::path& directory) {
    auto* result = new juce::DynamicObject();
    for (int slot = 1; slot <= 64; ++slot) {
        const auto file = juce::File(juce::String(tb3::pattern::prmPath(directory, slot).wstring().c_str()));
        juce::MemoryBlock bytes;
        require(file.loadFileAsData(bytes), "cannot hash " + file.getFullPathName().toStdString());
        result->setProperty(file.getFileName(), juce::String(tb3::library::sha256Hex(
            std::string_view(static_cast<const char*>(bytes.getData()), bytes.getSize()))));
    }
    return juce::var(result);
}

int evaluateRecordingCommand(const std::filesystem::path& before, const std::filesystem::path& recorded,
                             const std::filesystem::path& cold, const std::filesystem::path& operatorPath,
                             const std::filesystem::path& reportPath) {
    const auto reportFile = juce::File(juce::String(reportPath.wstring().c_str()));
    require(!reportFile.exists(), "report already exists: " + reportFile.getFullPathName().toStdString());
    auto evaluation = tb3::pattern::evaluateRecordingEvidence(before, recorded, cold);
    juce::var operatorConfirmation;
    tb3::pattern::RecordingEvidenceCheck operatorCheck {"operator", false, {}};
    try {
        const auto operatorFile = juce::File(juce::String(operatorPath.wstring().c_str()));
        operatorConfirmation = parse(operatorFile.loadFileAsString());
        const auto requiredTrue = {"blankBaselineBackupCaptured", "slotClearedBeforeRecording", "noLeadInUsed",
                                   "recordingRunCompleted", "realtimeRecordingExited", "coldStartWithoutUsbOrMidi",
                                   "slotReselectedAfterColdStart", "twoLoopsObserved"};
        bool valid = operatorConfirmation.isObject()
                     && operatorConfirmation.getProperty("schema", 0).equals(1)
                     && operatorConfirmation.getProperty("route", "").toString() == "external-midi-realtime-recording"
                     && operatorConfirmation.getProperty("slot", 0).equals(34)
                     && operatorConfirmation.getProperty("firmware", "").toString() == "1.10";
        for (const auto* field : requiredTrue) valid = valid && operatorConfirmation.getProperty(field, false).equals(true);
        operatorCheck.passed = valid;
        operatorCheck.detail = valid ? "Bediener bestätigt CLEAR-Baseline, Aufnahme ohne Vorzähler, regulären Kaltstart ohne USB/MIDI, Slotwechsel und zwei Umläufe"
                                     : "Pflichtbestätigungen für CLEAR-Baseline, Aufnahme ohne Vorzähler und Kaltstart fehlen oder sind false";
    } catch (const std::exception& error) {
        operatorCheck.detail = std::string("Bedienerbestätigung nicht lesbar: ") + error.what();
    }
    evaluation.checks.push_back(operatorCheck);
    evaluation.passed = evaluation.passed && operatorCheck.passed;
    juce::Array<juce::var> checks;
    for (const auto& check : evaluation.checks)
        checks.add(obj({{"id", juce::String(check.id)}, {"passed", check.passed}, {"detail", juce::String(check.detail)}}));
    auto* root = new juce::DynamicObject();
    root->setProperty("schema", 1);
    root->setProperty("route", "external-midi-realtime-recording");
    root->setProperty("slot", 34);
    root->setProperty("fieldModel", "F2=Slide/Tie; F3=Rest; F4=Accent (P1 hypothesis under test)");
    root->setProperty("status", evaluation.passed ? "PASS" : "FAIL");
    root->setProperty("passed", evaluation.passed);
    root->setProperty("before", juce::File(juce::String(before.wstring().c_str())).getFullPathName());
    root->setProperty("recorded", juce::File(juce::String(recorded.wstring().c_str())).getFullPathName());
    root->setProperty("cold", juce::File(juce::String(cold.wstring().c_str())).getFullPathName());
    root->setProperty("operator", operatorConfirmation);
    root->setProperty("checks", checks);
    auto* evidenceHashes = new juce::DynamicObject();
    evidenceHashes->setProperty("before", hashes(before));
    evidenceHashes->setProperty("recorded", hashes(recorded));
    evidenceHashes->setProperty("cold", hashes(cold));
    root->setProperty("sha256", evidenceHashes);
    reportFile.getParentDirectory().createDirectory();
    require(reportFile.replaceWithText(juce::JSON::toString(juce::var(root), true), false, false, "\n"),
            "cannot write report " + reportFile.getFullPathName().toStdString());
    std::cout << (evaluation.passed ? "PASS " : "FAIL ") << reportFile.getFullPathName() << '\n';
    for (const auto& check : evaluation.checks)
        std::cout << (check.passed ? "  PASS " : "  FAIL ") << check.id << ": " << check.detail << '\n';
    return evaluation.passed ? 0 : 2;
}

int countOccurrences(const juce::String& text, const juce::String& needle) {
    int count = 0;
    int from = 0;
    while ((from = text.indexOf(from, needle)) >= 0) {
        ++count;
        from += needle.length();
    }
    return count;
}

int evaluateSysexProbeCommand(const std::filesystem::path& logPath, const std::filesystem::path& before,
                              const std::filesystem::path& live, const std::filesystem::path& cold,
                              const std::filesystem::path& operatorPath, const std::filesystem::path& reportPath) {
    const auto reportFile = juce::File(juce::String(reportPath.wstring().c_str()));
    require(!reportFile.exists(), "report already exists: " + reportFile.getFullPathName().toStdString());
    const auto logFile = juce::File(juce::String(logPath.wstring().c_str()));
    const auto logText = logFile.loadFileAsString();
    require(logFile.existsAsFile(), "session log not found");
    const auto operatorFile = juce::File(juce::String(operatorPath.wstring().c_str()));
    const auto operatorConfirmation = parse(operatorFile.loadFileAsString());
    const int baselinePitch = operatorConfirmation.getProperty("baselinePitch", 0);
    const int targetPitch = operatorConfirmation.getProperty("targetPitch", 0);
    auto evaluation = tb3::pattern::evaluateSysexPitchProbeEvidence(before, live, cold, targetPitch);
    const auto checkPassed = [&](const char* id) {
        return std::any_of(evaluation.checks.begin(), evaluation.checks.end(), [&](const auto& check) {
            return check.id == id && check.passed;
        });
    };

    const auto expectedDt1 = tb3::protocol::hex(tb3::pattern::encodePatternStepDt1(tb3::pattern::PatternBlock::Pitch, 0, targetPitch));
    const auto expectedRq1 = tb3::protocol::hex(tb3::pattern::encodePatternRq1(tb3::pattern::PatternBlock::Pitch));
    const auto singleLine = "OUT Pattern single-step DT1 slot=34 step=1 value=" + juce::String(targetPitch)
        + " raw=[" + expectedDt1 + "]";
    const bool logValid = countOccurrences(logText, singleLine) == 1
        && countOccurrences(logText, "OUT Pattern single-step DT1") == 1
        && countOccurrences(logText, "OUT Pattern DT1 ") == 0
        && countOccurrences(logText, "raw=[" + expectedRq1 + "]") == 3
        && logText.contains(juce::String::fromUTF8("Live-R\xC3\xBC" "cklesung bytegleich"));
    evaluation.checks.push_back({"session_log", logValid,
        "Genau ein bestätigter Step-1-DT1, kein Vollblock-DT1, drei Pitch-RQ1 (Baseline/Live/Kaltstart) und Live-Verifikation erwartet"});

    const auto liveFields = {"slot34SelectedBeforeEveryReadOrWrite", "baselineMatchesBeforeBackup",
                             "singleDt1DialogConfirmed", "liveReadTargetObserved", "livePlaybackChecked"};
    const auto coldFields = {"coldStartWithoutUsbOrMidi", "slotReselectedAfterColdStart", "coldReadTargetObserved",
                             "coldPlaybackChecked", "noPrmRestoreOrManualStepEntry"};
    bool identity = operatorConfirmation.isObject() && operatorConfirmation.getProperty("schema", 0).equals(1)
        && operatorConfirmation.getProperty("route", "").toString() == "direct-sysex-pattern-pitch"
        && operatorConfirmation.getProperty("firmware", "").toString() == "1.10"
        && operatorConfirmation.getProperty("slot", 0).equals(34)
        && operatorConfirmation.getProperty("step", 0).equals(1)
        && baselinePitch != targetPitch;
    bool liveOperator = identity;
    for (const auto* field : liveFields) liveOperator = liveOperator && operatorConfirmation.getProperty(field, false).equals(true);
    bool coldOperator = identity;
    for (const auto* field : coldFields) coldOperator = coldOperator && operatorConfirmation.getProperty(field, false).equals(true);
    const auto beforeDocument = tb3::pattern::parsePrm(juce::File(juce::String(
        tb3::pattern::prmPath(before, 34).wstring().c_str())).loadFileAsString().toStdString());
    const bool pitchesValid = beforeDocument.steps[0].pitch == baselinePitch
        && (targetPitch == 37 || targetPitch == 38) && targetPitch != baselinePitch;
    liveOperator = liveOperator && pitchesValid;
    coldOperator = coldOperator && pitchesValid;
    evaluation.checks.push_back({"operator_live", liveOperator,
        "Bediener muss Slot, PRM-Baseline, separate DT1-Freigabe, Live-Read und Live-Wiedergabe bestätigen"});
    evaluation.checks.push_back({"operator_cold", coldOperator,
        "Bediener muss Kaltstart ohne USB/MIDI, Slotwechsel, Cold-Read, Wiedergabe und fehlenden Restore/manuelle Eingabe bestätigen"});
    const bool livePassed = checkPassed("baseline") && checkPassed("live_target_only") && checkPassed("live_neighbours")
        && logValid && liveOperator;
    const bool persistencePassed = livePassed && checkPassed("persistent_target") && checkPassed("cold_neighbours") && coldOperator;
    evaluation.passed = livePassed && persistencePassed;

    juce::Array<juce::var> checks;
    for (const auto& check : evaluation.checks)
        checks.add(obj({{"id", juce::String(check.id)}, {"passed", check.passed}, {"detail", juce::String(check.detail)}}));
    auto* root = new juce::DynamicObject();
    root->setProperty("schema", 1);
    root->setProperty("route", "direct-sysex-pattern-pitch");
    root->setProperty("slot", 34);
    root->setProperty("step", 1);
    root->setProperty("baselinePitch", baselinePitch);
    root->setProperty("targetPitch", targetPitch);
    root->setProperty("livePassed", livePassed);
    root->setProperty("persistencePassed", persistencePassed);
    root->setProperty("status", evaluation.passed ? "PASS" : "FAIL");
    root->setProperty("passed", evaluation.passed);
    root->setProperty("operator", operatorConfirmation);
    root->setProperty("checks", checks);
    auto* evidenceHashes = new juce::DynamicObject();
    evidenceHashes->setProperty("before", hashes(before));
    evidenceHashes->setProperty("live", hashes(live));
    evidenceHashes->setProperty("cold", hashes(cold));
    juce::MemoryBlock logBytes;
    require(logFile.loadFileAsData(logBytes), "cannot hash session log");
    evidenceHashes->setProperty("sessionLog", juce::String(tb3::library::sha256Hex(
        std::string_view(static_cast<const char*>(logBytes.getData()), logBytes.getSize()))));
    root->setProperty("sha256", evidenceHashes);
    reportFile.getParentDirectory().createDirectory();
    require(reportFile.replaceWithText(juce::JSON::toString(juce::var(root), true), false, false, "\n"),
            "cannot write report " + reportFile.getFullPathName().toStdString());
    std::cout << (evaluation.passed ? "PASS " : "FAIL ") << reportFile.getFullPathName()
              << " live=" << (livePassed ? "PASS" : "FAIL")
              << " persistence=" << (persistencePassed ? "PASS" : "FAIL") << '\n';
    for (const auto& check : evaluation.checks)
        std::cout << (check.passed ? "  PASS " : "  FAIL ") << check.id << ": " << check.detail << '\n';
    return evaluation.passed ? 0 : 2;
}

} // namespace


// UX-007: external MIDI Clock. The clock input is simulated through ExternalClock with injected
// timestamps; the Fake transport proves what reaches the TB-3 (never a clock of our own).
struct ExternalSim {
    Controller& c;
    Clock::time_point t;
    double bpm { 120.0 };
    void send(const Bytes& bytes) { c.externalClock().onMessage(bytes, t); }
    void clocks(int n) {
        for (int i = 0; i < n; ++i) {
            t += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(60.0 / (bpm * 24.0)));
            send({0xf8});
            c.tick(t);
        }
    }
};

std::vector<int> pitchesSince(EngineRig& rig, std::size_t from) {
    const auto all = rig.transport.sent();
    return noteOnPitches(std::vector<Bytes>(all.begin() + static_cast<std::ptrdiff_t>(from), all.end()));
}

void externalClockTests() {
    const auto armed = [](Controller& c, ScriptedView& view, EngineRig& rig, bool connect = true) {
        if (connect) rig.connect();
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", noteDto("ext", {40, 41, 42, 43})}}));
        c.setClockSource(Controller::ClockSource::External);
        c.setClockPortOpen(true);
    };

    run("UX-007/follow: Play arms silently, FA + F8 start step 1 on the first clock, one step per 6 clocks, never an own clock", [] {
        const auto root = freshDir("ux007-follow");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        rig.connect();
        view.send("hello", obj({{"side", "web"}, {"maxVersion", 1}}));
        view.send("savePattern", obj({{"pattern", noteDto("ext", {40, 41, 42, 43})}}));
        c.setClockSource(Controller::ClockSource::External);
        c.setClockPortOpen(true);
        const auto base = rig.transport.sent().size();
        ExternalSim sim {c, Clock::now()};
        sim.clocks(10); // clock before any Start: nothing may play
        c.play(sim.t);
        require(c.playing() && c.externalArmed() && !c.externalFollowing() && !c.player().playing(), "Play did not only arm");
        sim.clocks(10);
        require(rig.transport.sent().size() == base, "armed state sent bytes");
        sim.send({0xfa});
        c.tick(sim.t);
        require(pitchesSince(rig, base).empty(), "started before the first F8");
        sim.clocks(1);
        require(pitchesSince(rig, base) == std::vector<int> {40}, "step 1 not on the first clock after FA");
        sim.clocks(5);
        require(pitchesSince(rig, base).size() == 1, "second step too early");
        sim.clocks(1);
        require(pitchesSince(rig, base) == (std::vector<int> {40, 41}), "step 2 not exactly 6 clocks later");
        sim.bpm = 60.0; // tempo change: the grid stays the clock
        sim.clocks(6);
        sim.bpm = 180.0;
        sim.clocks(6);
        require(pitchesSince(rig, base) == (std::vector<int> {40, 41, 42, 43}), "tempo change moved the step grid");
        sim.clocks(6);
        require(pitchesSince(rig, base) == (std::vector<int> {40, 41, 42, 43, 40}), "loop did not wrap on the grid");
        sim.clocks(24); // one beat at the new tempo fills the tempo window
        const auto status = c.externalStatus(sim.t);
        require(status.signal && status.running && status.following && std::abs(status.bpm - 180.0) < 1.0, "status/tempo wrong");
        const auto all = rig.transport.sent();
        require(clockCount(all) == 0 && std::none_of(all.begin(), all.end(), [](const Bytes& b) { return b == Bytes {0xfa} || b == Bytes {0xfc}; }),
                "the editor sent a clock/transport byte of its own under external sync");
        std::filesystem::remove_all(root);
    });

    run("UX-007/stop: FC ends the notes, stays armed, F8 alone never restarts; FA starts again from step 1", [armed] {
        const auto root = freshDir("ux007-stop");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        ExternalSim sim {c, Clock::now()};
        c.play(sim.t);
        sim.send({0xfa});
        sim.clocks(8);
        require(c.externalFollowing(), "not following");
        sim.send({0xfc});
        c.tick(sim.t);
        require(!c.externalFollowing() && c.externalArmed() && !c.player().playing(), "FC did not stop and stay armed");
        require(openNotes(rig.transport.sent()) == 0, "hanging note after FC");
        const auto afterStop = rig.transport.sent().size();
        sim.clocks(40);
        require(rig.transport.sent().size() == afterStop, "F8 without Start produced output");
        sim.send({0xfa});
        sim.clocks(1);
        const auto pitches = pitchesSince(rig, afterStop);
        require(pitches == std::vector<int> {40}, "restart did not begin at step 1");
        c.stop();
        require(!c.playing() && !c.externalArmed() && openNotes(rig.transport.sent()) == 0 && !c.player().hardwarePlaybackReleased(),
                "user Stop did not disarm and revoke the release");
        std::filesystem::remove_all(root);
    });

    run("UX-007/signal loss: notes end, F8 returning without FA/FB does not resume; FB joins at the next loop boundary", [armed] {
        const auto root = freshDir("ux007-loss");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        ExternalSim sim {c, Clock::now()};
        c.play(sim.t);
        sim.send({0xfa});
        sim.clocks(10);
        sim.t += std::chrono::milliseconds(700);
        c.tick(sim.t);
        require(!c.externalFollowing() && c.externalArmed() && openNotes(rig.transport.sent()) == 0, "clock loss did not hold safely");
        const auto held = rig.transport.sent().size();
        sim.clocks(60);
        require(rig.transport.sent().size() == held, "clock return alone restarted playback");
        sim.send({0xfb}); // the position held at 9; one clock -> 10, loop = 24 clocks -> boundary at 24
        sim.clocks(1);
        require(pitchesSince(rig, held).empty(), "continue joined mid-pattern");
        sim.clocks(13);
        require(pitchesSince(rig, held).empty(), "continue joined before the boundary");
        sim.clocks(1);
        require(pitchesSince(rig, held) == std::vector<int> {40}, "continue did not join on the loop boundary");
        std::filesystem::remove_all(root);
    });

    run("UX-007/relay: the TB-3 sequencer gets exactly the external FA/F8/FC, nothing generated, nothing after Stop", [armed] {
        const auto root = freshDir("ux007-relay");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        c.setPlaybackSource("TB3");
        const auto base = rig.transport.sent().size();
        c.setClockPortOpen(true, true); // the TB-3's own clock must never be relayed back to it
        c.play();
        require(!c.playing() && c.lastStatus().error && rig.transport.sent().size() == base, "TB-3 own clock relayed");
        c.setClockPortOpen(true);
        auto t = Clock::now();
        const auto in = [&](std::uint8_t byte) {
            t += std::chrono::milliseconds(20);
            const Bytes message {byte};
            c.onClockInput(message, t);
            c.tick(t);
        };
        const auto since = [&](std::size_t from) {
            const auto all = rig.transport.sent();
            return std::vector<Bytes>(all.begin() + static_cast<std::ptrdiff_t>(from), all.end());
        };
        in(0xf8);
        require(rig.transport.sent().size() == base, "clock forwarded before Play");
        c.play(t);
        require(c.playing() && c.externalRelaying() && rig.transport.sent().size() == base, "Play did not only arm the relay");
        std::vector<Bytes> expected {{0xf8}, {0xfa}};
        in(0xf8);
        in(0xfa);
        for (int i = 0; i < 12; ++i) { in(0xf8); expected.push_back({0xf8}); }
        in(0xfc);
        expected.push_back({0xfc});
        require(since(base) == expected, "relay is not a 1:1 copy of the external clock");
        c.stop();
        const auto stopped = rig.transport.sent().size();
        in(0xfa);
        in(0xf8);
        require(!c.playing() && rig.transport.sent().size() == stopped, "forwarded after the user's Stop");

        c.play(t); // clock loss: one FC, relay stays armed
        in(0xf8);
        const auto beforeLoss = rig.transport.sent().size();
        c.tick(t + std::chrono::milliseconds(700));
        c.tick(t + std::chrono::milliseconds(720));
        require(since(beforeLoss) == std::vector<Bytes> {{0xfc}} && c.externalRelaying(), "clock loss did not send one FC");

        // F-01: the dead input is reopened (closed and opened before the next tick). The relay stays
        // armed: the returning F8 is passed on, but no FA is sent until the master starts again.
        const auto beforeReopen = rig.transport.sent().size();
        c.setClockPortOpen(false);
        c.externalClock().reset();
        c.setClockPortOpen(true);
        in(0xf8);
        in(0xf8);
        require(since(beforeReopen) == std::vector<Bytes> {{0xf8}, {0xf8}} && c.externalRelaying(),
                "relay dead or restarted after the clock input was reopened");
        in(0xfa);
        require(since(beforeReopen).back() == Bytes {0xfa}, "external start not relayed after reopening");

        rig.engine.disconnect();
        c.tick(t);
        require(!c.playing() && !c.externalRelaying(), "relay survived the disconnect");
        rig.connect();
        const auto reconnect = rig.transport.sent().size();
        in(0xfa);
        in(0xf8);
        require(rig.transport.sent().size() == reconnect, "relay resumed after reconnect");
        std::filesystem::remove_all(root);
    });

    run("UX-007/SPP: Continue from a song position joins on the matching loop boundary", [armed] {
        const auto root = freshDir("ux007-spp");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        ExternalSim sim {c, Clock::now()};
        c.play(sim.t);
        const auto base = rig.transport.sent().size();
        sim.send({0xf2, 3, 0}); // 3 sixteenths = clock 18 of a 24-clock loop
        sim.send({0xfb});
        sim.clocks(6); // positions 18..23
        require(pitchesSince(rig, base).empty(), "joined before the song's loop boundary");
        sim.clocks(1);
        require(pitchesSince(rig, base) == std::vector<int> {40}, "did not join at song position 24");
        std::filesystem::remove_all(root);
    });

    run("UX-007/safety: port closed refused, disconnect disarms, reconnect never restarts", [armed] {
        const auto root = freshDir("ux007-safety");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        const auto base = rig.transport.sent().size();
        c.setClockPortOpen(false);
        c.play();
        require(!c.playing() && rig.transport.sent().size() == base, "armed without a clock port");
        c.setClockPortOpen(true);
        ExternalSim sim {c, Clock::now()};
        c.play(sim.t);
        sim.send({0xfa});
        sim.clocks(8);
        require(c.externalFollowing(), "not following before the disconnect");
        rig.engine.disconnect();
        c.tick(sim.t);
        require(!c.externalArmed() && !c.playing(), "disconnect left the external state armed");
        rig.connect();
        const auto reconnect = rig.transport.sent().size();
        sim.clocks(60);
        sim.send({0xfa});
        sim.clocks(30);
        require(pitchesSince(rig, reconnect).empty(), "playback restarted after reconnect without a new Play");
        require(!c.player().hardwarePlaybackReleased(), "release left on");
        std::filesystem::remove_all(root);
    });

    run("UX-007/running transport: Play joins a running clock at the next loop boundary; A/B swap stays phase-locked", [armed] {
        const auto root = freshDir("ux007-join");
        EngineRig rig;
        Controller c(rig.engine, rig.transport, root, 2, false);
        ScriptedView view(c);
        armed(c, view, rig);
        view.send("savePattern", obj({{"pattern", noteDto("ext", {40, 41, 42, 43})}, {"candidatePattern", noteDto("cand", {50, 51, 52, 53})}, {"slot", "A"}}));
        ExternalSim sim {c, Clock::now()};
        sim.send({0xfa});
        sim.clocks(30); // running transport at position 29
        const auto base = rig.transport.sent().size();
        c.play(sim.t);
        sim.clocks(18); // position 47: still before the boundary at 48
        require(pitchesSince(rig, base).empty(), "joined before the loop boundary");
        sim.clocks(1);
        require(pitchesSince(rig, base) == std::vector<int> {40}, "did not join exactly on the boundary");
        c.setPlaybackSource("B");
        sim.clocks(24);
        const auto pitches = pitchesSince(rig, base);
        require(pitches.size() >= 5 && pitches[4] == 50, "B did not take over on the next loop boundary");
        c.stop();
        require(openNotes(rig.transport.sent()) == 0, "hanging note");
        std::filesystem::remove_all(root);
    });
}

int main(int argc, char** argv) {
    try {
        if (argc == 7 && std::string_view(argv[1]) == "--evaluate-recording")
            return evaluateRecordingCommand(argv[2], argv[3], argv[4], argv[5], argv[6]);
        if (argc == 8 && std::string_view(argv[1]) == "--evaluate-sysex-probe")
            return evaluateSysexProbeCommand(argv[2], argv[3], argv[4], argv[5], argv[6], argv[7]);
        if (argc != 1) {
            std::cerr << "usage: " << argv[0]
                      << " [--evaluate-recording <before-dir> <recorded-dir> <cold-dir> <operator.json> <new-report.json>]"
                      << " [--evaluate-sysex-probe <session-log.txt> <before-dir> <live-dir> <cold-dir> <operator.json> <new-report.json>]\n";
            return 2;
        }
        bridgeTests();
        storeTests();
        controllerTests();
        recordingFallbackTests();
        directSysexControllerTests();
        selfTestGuardTests();
        mixedQueueTests();
        externalClockTests();
        std::cout << "PASS pattern lab tests (" << passed << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
