#include "PatternLabController.h"

#include "tb3/pattern/PrmFile.h"

#include <array>
#include <cstring>
#include <fstream>
#include <sstream>

namespace tb3::patternlab {

namespace {
juce::String u8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }
juce::String u8(const char* text) { return juce::String::fromUTF8(text); }

juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject();
    for (const auto& [name, value] : properties) o->setProperty(name, value);
    return juce::var(o);
}

juce::String describe(const juce::var& error) {
    return error.getProperty("code", "?").toString() + ": " + error.getProperty("message", "").toString();
}

juce::var importedDto(const tb3::pattern::PatternData& pattern, const juce::String& target) {
    juce::Array<juce::var> steps;
    for (const auto& source : pattern.steps) {
        auto* step = new juce::DynamicObject();
        step->setProperty("e", juce::String::charToString(source.e));
        step->setProperty("p", source.p);
        step->setProperty("a", source.a);
        step->setProperty("s", source.s);
        steps.add(juce::var(step));
    }
    return object({{"format", "apl-pattern"}, {"version", 1}, {"id", "prm-import-" + target},
                   {"length", static_cast<int>(pattern.steps.size())}, {"stepsPerBeat", pattern.stepsPerBeat},
                   {"tempo", pattern.tempoBpm}, {"steps", steps}, {"meta", object({{"name", "PRM Import " + target}})}});
}
} // namespace

Controller::Controller(engine::Tb3Engine& engine, studio::midi::IMidiTransport& clockTransport,
                       std::filesystem::path storeDirectory, std::uint8_t channel, bool diagnosticsMode)
    : engine_(engine), store_(std::move(storeDirectory)), player_(engine, channel), hardwareClock_(clockTransport),
      bridge_([this](const juce::String& type, const juce::var& payload) { return handle(type, payload); }),
      diagnosticsMode_(diagnosticsMode), relayTransport_(clockTransport) {
    startupLoad_ = store_.load();
    dto_ = startupLoad_.dto;
    candidateDto_ = startupLoad_.candidateDto;
    playbackSlot_ = startupLoad_.playbackSlot;
    playbackSource_ = startupLoad_.playbackSource;
    playbackDto_ = playbackSlot_ == "B" && hasCandidate() ? candidateDto_ : dto_;
    if (hasPattern()) player_.updatePattern(playerPattern());
    switch (startupLoad_.status) {
        case LoadStatus::None:
        case LoadStatus::Loaded: break;
        case LoadStatus::RecoveredFromPrevious:
            lastStatus_ = {u8("Pattern Lab: aktueller Stand defekt, vorheriger g\xC3\xBCltiger Stand wiederhergestellt (")
                               + startupLoad_.problem + ")", true};
            break;
        case LoadStatus::Corrupt:
            lastStatus_ = {u8("Pattern Lab: Pattern-Datei defekt und beiseitegelegt, Start ohne Pattern (")
                               + startupLoad_.problem + ")", true};
            break;
    }
}

Controller::~Controller() {
    // Shutdown order: no status/post callback after this point, playback ends
    // with Note Offs while the engine still exists, then every open request of
    // the view is failed while all members are alive.
    status_ = {};
    post_ = {};
    *alive_ = false;
    stop(tb3::pattern::StopReason::Shutdown);
    bridge_.detachView(bridge_.currentView());
}

void Controller::report(const juce::String& text, bool error) {
    lastStatus_ = {text, error};
    if (status_) status_(lastStatus_);
}

std::uint64_t Controller::attachView(Bridge::Emitter emitter) {
    viewReady_ = false;
    stateDelivered_ = false;
    return bridge_.attachView(std::move(emitter));
}

void Controller::detachView(std::uint64_t viewId) {
    if (viewId != bridge_.currentView()) return;
    // View lifetime is independent of playback. MainComponent stops explicitly
    // during shutdown; a recreated view receives the current native state.
    bridge_.detachView(viewId);
    viewReady_ = false;
    stateDelivered_ = false;
}

void Controller::receiveFromView(std::uint64_t viewId, const juce::String& text, Bridge::Completion completion) {
    bridge_.receive(viewId, text, std::move(completion));
    if (post_) {
        std::weak_ptr<bool> alive = alive_;
        post_([this, alive] {
            if (const auto a = alive.lock(); a && *a) afterReceive();
        });
    } else {
        afterReceive();
    }
}

void Controller::afterReceive() {
    const bool helloBefore = viewReady_;
    bridge_.pump();
    // hello was answered: now hand the native state to the (new) view.
    if (!helloBefore && viewReady_) pushStateToView();
}

juce::var Controller::handle(const juce::String& type, const juce::var& payload) {
    if (type == "hello") {
        const auto maxVersion = payload.getProperty("maxVersion", {});
        if (!(maxVersion.isInt() || maxVersion.isInt64() || maxVersion.isDouble()) || static_cast<double>(maxVersion) < 1.0)
            throw BridgeError("VERSION_MISMATCH", u8("maxVersion fehlt oder < 1; native Seite spricht v1"));
        viewReady_ = true;
        stateDelivered_ = false;
        return object({{"side", "native"}, {"version", protocolVersion},
                       {"engine", object({{"version", "tb3-editor"}, {"weightsHash", "n/a"}})}});
    }
    if (type == "ready") return object({});
    if (type == "savePattern") {
        const auto pattern = payload.getProperty("pattern", {});
        if (const auto problem = validateDto(pattern)) throw BridgeError("BAD_SCHEMA", u8("Ung\xC3\xBCltiges Pattern-DTO: ") + *problem);
        const auto slot = payload.getProperty("slot", "A").toString();
        if (slot != "A" && slot != "B") throw BridgeError("BAD_SCHEMA", u8("slot muss A oder B sein"));
        const bool candidateSupplied = payload.isObject() && payload.getDynamicObject()->hasProperty("candidatePattern");
        auto playback = payload.getProperty("playbackPattern", pattern);
        if (playback.isVoid()) playback = pattern;
        // Older bundles supplied B only as playbackPattern while B was selected.
        auto candidate = candidateSupplied ? payload.getProperty("candidatePattern", {}) : slot == "B" ? playback : candidateDto_;
        if (slot == "B" && candidate.isVoid()) throw BridgeError("BAD_SCHEMA", u8("Kandidat B fehlt"));
        if (!candidate.isVoid()) {
            if (const auto problem = validateDto(candidate)) throw BridgeError("BAD_SCHEMA", u8("Ung\xC3\xBCltiges Kandidaten-DTO: ") + *problem);
        }
        if (const auto problem = validateDto(playback)) throw BridgeError("BAD_SCHEMA", u8("Ung\xC3\xBCltiges Wiedergabe-Pattern-DTO: ") + *problem);
        const auto nextPlayback = slot == "B" ? candidate : pattern;
        auto nextPlaybackSource = playbackSource_;
        if (nextPlaybackSource == "A" || nextPlaybackSource == "B") nextPlaybackSource = slot;
        const bool removedSelectedCandidate = playbackSource_ == "B" && nextPlaybackSource == "A" && candidate.isVoid();
        if (nextPlaybackSource == "B" && candidate.isVoid()) nextPlaybackSource = "A";
        try {
            store_.save(pattern, candidate, slot, nextPlaybackSource);
        } catch (const tb3::library::SaveError& error) {
            report(u8("Pattern nicht gespeichert: ") + u8(error.what()) + u8(" \xC2\xB7 letzter g\xC3\xBCltiger Stand bleibt"), true);
            throw BridgeError("HANDLER_ERROR", u8("Speichern fehlgeschlagen: ") + u8(error.what()));
        }
        dto_ = pattern;
        candidateDto_ = candidate;
        playbackDto_ = nextPlayback;
        playbackSlot_ = slot;
        playbackSource_ = nextPlaybackSource;
        stateDelivered_ = true;
        activeTempo_ = transportTempo();
        player_.updatePattern(playerPattern());
        if (hardwarePlaying_) hardwareClock_.setTempo(transportTempo());
        if (removedSelectedCandidate) report(u8("Kandidat B entfernt \xC2\xB7 Wiedergabequelle A"), false);
        emitPlaybackState();
        const auto id = pattern.getProperty("id", {});
        return object({{"stored", true}, {"id", id.isString() ? id : juce::var("current")}, {"slot", playbackSlot_}});
    }
    if (type == "setPlaybackSource") {
        setPlaybackSource(payload.getProperty("source", "").toString());
        return object({{"source", playbackSource_}, {"playing", playing()}});
    }
    if (type == "play") {
        play();
        if (!playing()) throw BridgeError("HANDLER_ERROR", lastStatus_.text);
        return object({{"playing", true}});
    }
    if (type == "stop") {
        stop(tb3::pattern::StopReason::User);
        return object({{"playing", false}});
    }
    if (type == "error") {
        report("Pattern Lab meldet: " + payload.getProperty("message", "").toString(), true);
        return object({});
    }
    if (type == "generate")
        throw BridgeError("NOT_IMPLEMENTED", u8("Generieren l\xC3\xA4uft im Pattern Lab selbst; nativ wird nur gespeichert"));
    throw BridgeError("NOT_IMPLEMENTED", "\"" + type + "\" geht nur nativ -> Pattern Lab");
}

double Controller::transportTempo() const {
    constexpr double fieldMin = 40.0, fieldMax = 300.0;
    const auto tempo = static_cast<double>(playbackDto_.getProperty("tempo", 120.0));
    return playing() && (tempo < fieldMin || tempo > fieldMax) ? activeTempo_ : tempo;
}

juce::var Controller::selectedPattern() const {
    return playbackSource_ == "B" ? candidateDto_ : dto_;
}

void Controller::setPlaybackSource(const juce::String& source) {
    if (source != "TB3" && source != "A" && source != "B") {
        report(u8("Unbekannte Wiedergabequelle: ") + source, true);
        return;
    }
    if (source == "B" && !hasCandidate()) {
        report(u8("Kein Kandidat B vorhanden"), true);
        return;
    }
    if (source == playbackSource_) return;
    const bool crossHardwareBoundary = source == "TB3" || playbackSource_ == "TB3";
    if (armed_ && crossHardwareBoundary) stop(tb3::pattern::StopReason::User);
    if (playing() && crossHardwareBoundary) stop(tb3::pattern::StopReason::User);
    playbackSource_ = source;
    if (source != "TB3") {
        playbackSlot_ = source;
        playbackDto_ = selectedPattern();
        activeTempo_ = transportTempo();
        player_.updatePattern(playerPattern());
    }
    try {
        if (hasPattern()) store_.save(dto_, candidateDto_, playbackSlot_, playbackSource_);
    } catch (const std::exception& error) {
        report(u8("Quelle gewechselt, Projekt nicht gespeichert: ") + u8(error.what()), true);
        emitPlaybackState();
        return;
    }
    report(crossHardwareBoundary
               ? u8("Quelle sicher gewechselt; Wiedergabe gestoppt. Erneut Play dr\xC3\xBC" "cken.")
               : u8("Wiedergabequelle ") + source + u8(" \xC2\xB7 \xC3\x9C" "bernahme an der n\xC3\xA4" "chsten Loop-Grenze"), false);
    emitPlaybackState();
}

void Controller::play(Clock::time_point now) {
    if (playbackSource_ != "TB3" && !hasPattern()) {
        report(u8("Kein Pattern zum Abspielen"), true);
        return;
    }
    if (playbackSource_ == "B" && !hasCandidate()) {
        report(u8("Kein Kandidat B zum Abspielen"), true);
        return;
    }
    if (diagnosticsMode_ && !player_.hardwarePlaybackReleased()) {
        report(u8("Wiedergabe nicht m\xC3\xB6glich: Hardware-Playback ist gesperrt"), true);
        emitPlaybackState();
        return;
    }
    if (!engine_.writesAllowed()) {
        report(u8("Wiedergabe nicht m\xC3\xB6glich: TB-3 nicht verbunden oder Identity noch nicht best\xC3\xA4tigt"), true);
        emitPlaybackState();
        return;
    }
    if (clockSource_ == ClockSource::External) {
        playExternal(now);
        return;
    }
    if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(true);
    if (playbackSource_ != "TB3") playbackDto_ = selectedPattern();
    activeTempo_ = transportTempo();
    if (playbackSource_ == "TB3") {
        if (const auto refusal = engine_.beginPatternPlayback()) {
            if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
            report(u8("TB-3-Transport abgelehnt, nichts gesendet: ") + u8(*refusal), true);
            emitPlaybackState();
            return;
        }
        const std::array<std::uint8_t, 1> start {0xfa};
        if (!engine_.sendPatternMessage(start)) {
            engine_.endPatternPlayback();
            if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
            report(u8("TB-3-Start fehlgeschlagen"), true);
            emitPlaybackState();
            return;
        }
        if (!hardwareClock_.start(transportTempo())) {
            const std::array<std::uint8_t, 1> stopMessage {0xfc};
            engine_.sendPatternMessage(stopMessage);
            engine_.endPatternPlayback();
            if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
            report(u8("TB-3-Start abgebrochen: MIDI Clock konnte nicht gestartet werden; FC gesendet"), true);
            emitPlaybackState();
            return;
        }
        hardwareGeneration_ = engine_.connectionGeneration();
        hardwarePlaying_ = true;
        report(u8("TB-3 Start FA gesendet \xC2\xB7 MIDI Clock 24 PPQN mit ") + juce::String(transportTempo(), 3)
                   + u8(" BPM \xC2\xB7 TB-3 auf AUTO stellen \xC2\xB7 Hardware-Wiedergabezustand nicht r\xC3\xBC" "ckbest\xC3\xA4tigt"), false);
        emitPlaybackState();
        return;
    }
    const auto outcome = player_.play(playerPattern(), now);
    if (!diagnosticsMode_ && !outcome.started && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
    if (outcome.started)
        report(diagnosticsMode_
                   ? u8("Pattern l\xC3\xA4uft auf Kanal ") + juce::String(player_.channel())
                         + u8(" \xC2\xB7 Tabwechsel und Live-Edit m\xC3\xB6glich \xC2\xB7 Receive/Read all gesperrt")
                   : u8("Pattern Lab ") + playbackSource_ + u8(" l\xC3\xA4uft"), false);
    else
        report(u8("Playback abgelehnt, nichts gesendet: ") + u8(outcome.message), true);
    emitPlaybackState();
}

void Controller::startRecordingTest(Clock::time_point now) {
    if (!diagnosticsMode_) {
        report(u8("MIDI-Aufnahmetest ist nur im Diagnosemodus verfügbar"), true);
        return;
    }
    if (clockSource_ == ClockSource::External) {
        report(u8("MIDI-Aufnahmetest abgelehnt: Clock-Quelle ist Extern, der Editor sendet dann keine eigene Clock"), true);
        return;
    }
    if (playing() || recordingTestActive_) {
        report(u8("MIDI-Aufnahmetest abgelehnt: zuerst laufende Wiedergabe stoppen"), true);
        return;
    }
    if (!player_.hardwarePlaybackReleased()) {
        report(u8("MIDI-Aufnahmetest abgelehnt: Hardware-Playback ist gesperrt"), true);
        return;
    }
    if (!engine_.writesAllowed()) {
        report(u8("MIDI-Aufnahmetest abgelehnt: TB-3 nicht verbunden oder Identity nicht bestätigt"), true);
        return;
    }
    const auto probe = tb3::pattern::recordingProbePattern();
    recordingSkippedLateAtStart_ = player_.skippedLate();
    const auto outcome = player_.playRecordingPass(probe, 0, now);
    if (!outcome.started) {
        report(u8("MIDI-Aufnahmetest abgelehnt, nichts gesendet: ") + u8(outcome.message), true);
        return;
    }
    recordingTestActive_ = true;
    hardwareGeneration_ = engine_.connectionGeneration();
    if (!hardwareClock_.start(probe.tempoBpm)) {
        finishRecordingTest(tb3::pattern::StopReason::Disconnected, true);
        return;
    }
    constexpr std::array<std::uint8_t, 1> start {0xfa};
    if (!engine_.sendPatternMessage(start)) {
        finishRecordingTest(tb3::pattern::StopReason::Disconnected, true);
        return;
    }
    player_.tick(now);
    if (!recordingTestActive_) return;
    if (!player_.playing()) {
        finishRecordingTest(tb3::pattern::StopReason::Disconnected, true);
        return;
    }
    report(u8("MIDI-Aufnahmetest läuft ohne Vorzähler: genau 8 Steps auf Slot 34; kein zweiter Durchlauf"), false);
    emitPlaybackState();
}

void Controller::finishRecordingTest(tb3::pattern::StopReason reason, bool failed) {
    if (!recordingTestActive_) return;
    recordingTestActive_ = false;
    const bool connected = engine_.connectionGeneration() == hardwareGeneration_ && engine_.writesAllowed();
    const bool playerActive = player_.playing();
    hardwareClock_.stop();
    if (connected) {
        if (playerActive) {
            const auto ch = static_cast<std::uint8_t>(player_.channel() - 1);
            engine_.sendPatternMessage(std::array<std::uint8_t, 3> {static_cast<std::uint8_t>(0xb0 | ch), 102, 0});
            engine_.sendPatternMessage(std::array<std::uint8_t, 3> {static_cast<std::uint8_t>(0xb0 | ch), 103, 0});
        }
        constexpr std::array<std::uint8_t, 1> stopMessage {0xfc};
        engine_.sendPatternMessage(stopMessage);
    }
    if (player_.playing()) player_.stop(reason);
    failed = failed || player_.skippedLate() > recordingSkippedLateAtStart_;
    report(failed
               ? u8("MIDI-Aufnahmetest abgebrochen oder unvollständig (") + u8(tb3::pattern::toString(reason))
                     + u8("); Aufnahme am Gerät beenden und Beleg nicht als PASS verwenden")
               : u8("MIDI-Aufnahmetest: genau ein Durchlauf beendet, FC und Note Offs gesendet; jetzt Aufnahme am Gerät beenden und Backup erstellen"),
           failed);
    emitPlaybackState();
}

void Controller::stopHardware(tb3::pattern::StopReason reason, bool allSoundOff) {
    stopRelay(); // first: no relayed F8/FA can follow the FC below
    hardwareClock_.stop();
    if (!hardwarePlaying_) return;
    if (engine_.connectionGeneration() == hardwareGeneration_ && engine_.writesAllowed()) {
        const std::array<std::uint8_t, 1> stopMessage {0xfc};
        engine_.sendPatternMessage(stopMessage);
        const auto ch = static_cast<std::uint8_t>(player_.channel() - 1);
        const std::array<std::uint8_t, 3> notesOff {static_cast<std::uint8_t>(0xb0 | ch), 123, 0};
        engine_.sendPatternMessage(notesOff);
        if (allSoundOff) {
            const std::array<std::uint8_t, 3> soundOff {static_cast<std::uint8_t>(0xb0 | ch), 120, 0};
            engine_.sendPatternMessage(soundOff);
        }
    }
    hardwarePlaying_ = false;
    engine_.endPatternPlayback();
    if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
    report(reason == tb3::pattern::StopReason::Panic ? u8("Panic: TB-3 gestoppt, alle Noten aus") : u8("TB-3 interner Sequencer gestoppt"), false);
}

void Controller::stop(tb3::pattern::StopReason reason) {
    if (recordingTestActive_) {
        finishRecordingTest(reason, true);
        return;
    }
    if (armed_) {
        disarmExternal();
        if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
        report(u8("Externe Synchronisation beendet \xC2\xB7 Pattern gestoppt, kein automatischer Neustart"), false);
        emitPlaybackState();
        return;
    }
    const bool was = playing();
    if (hardwarePlaying_ || hardwareClock_.running()) stopHardware(reason);
    else player_.stop(reason);
    if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
    if (was && playbackSource_ != "TB3")
        report(diagnosticsMode_
                   ? u8("Pattern gestoppt (") + u8(tb3::pattern::toString(reason)) + u8(") \xC2\xB7 Note Off + All Notes Off gesendet")
                   : u8("Pattern gestoppt"), false);
    emitPlaybackState();
}

void Controller::panic() {
    if (recordingTestActive_) {
        finishRecordingTest(tb3::pattern::StopReason::Panic, true);
        return;
    }
    armed_ = false;
    following_ = false;
    joinPending_ = false;
    pendingStartAtZero_ = false;
    if (!diagnosticsMode_ && engine_.writesAllowed()) player_.setHardwarePlaybackReleased(true);
    if (hardwarePlaying_ || hardwareClock_.running()) {
        stopHardware(tb3::pattern::StopReason::Panic, true);
    } else {
        player_.panic();
        const bool sent = player_.hardwarePlaybackReleased() && engine_.writesAllowed();
        if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
        report(sent ? (diagnosticsMode_ ? u8("Panic: Note Off, All Notes Off, All Sound Off gesendet")
                                        : u8("Panic: alle Noten gestoppt"))
                    : (diagnosticsMode_ ? u8("Panic: nichts gesendet (Playback gesperrt oder TB-3 nicht best\xC3\xA4tigt)")
                                        : u8("Panic: keine best\xC3\xA4tigte TB-3-Verbindung")),
               false);
    }
    emitPlaybackState();
}

bool Controller::runSelfTestPlaybackCase(const SelfTestLog& log) {
    if (engine_.connectionState() != studio::core::ConnectionState::Disconnected) {
        log("playback/refused (B1): a MIDI connection is open; the self-test does not touch the release switch "
            "and does not call play. Disconnect and start the self-test without a device.", false);
        return false;
    }
    play();
    log("playback/locked: play refused without release/identity, nothing sent: " + lastStatus().text,
        !player_.playing() && lastStatus().error);
    setHardwarePlaybackReleased(true);
    play();
    log("playback/no-device: released but no connection/identity -> refused: " + lastStatus().text, !player_.playing());
    setHardwarePlaybackReleased(false);
    return true;
}

void Controller::setHardwarePlaybackReleased(bool released) {
    const bool abortedRecording = !released && recordingTestActive_;
    if (abortedRecording) finishRecordingTest(tb3::pattern::StopReason::Locked, true);
    if (!released && (hardwarePlaying_ || hardwareClock_.running())) stopHardware(tb3::pattern::StopReason::Locked);
    player_.setHardwarePlaybackReleased(released);
    if (!abortedRecording)
        report(released ? u8("Hardware-Playback f\xC3\xBCr diese Sitzung freigegeben (nur mit best\xC3\xA4tigter TB-3)")
                        : u8("Hardware-Playback gesperrt"), false);
    emitPlaybackState();
}

void Controller::setViewVisible(bool visible) {
    visible_ = visible;
    if (visible && viewReady_) {
        if (!stateDelivered_) pushStateToView();
        else emitPlaybackState(); // events only reach a visible view
    }
}

void Controller::pushStateToView() {
    if (!viewReady_) return;
    emitPlaybackState();
    if (!hasPattern()) return;
    std::weak_ptr<bool> alive = alive_;
    bridge_.request("loadPattern", object({{"pattern", dto_}, {"playbackPattern", playbackDto_}, {"candidatePattern", candidateDto_},
                                           {"slot", playbackSlot_}, {"source", playbackSource_}}),
                    [this, alive](bool ok, const juce::var& result) {
        if (const auto a = alive.lock(); !a || !*a) return;
        if (ok) stateDelivered_ = true;
        else report(u8("Pattern konnte nicht an das Pattern Lab \xC3\xBC" "bergeben werden: ") + describe(result), true);
    });
}

void Controller::emitPlaybackState() {
    lastPlaying_ = playing();
    lastIdentityConfirmed_ = engine_.writesAllowed();
    bridge_.emitEvent("playbackState",
                      object({{"playing", playing()},
                              {"reason", juce::String(tb3::pattern::toString(player_.lastStopReason()))},
                              {"released", player_.hardwarePlaybackReleased()},
                              {"identityConfirmed", lastIdentityConfirmed_},
                              {"hardwarePlaybackConfirmed", playbackSource_ == "TB3" ? false : playing()},
                              {"slot", playbackSlot_},
                              {"source", playbackSource_}}));
}

const juce::var& Controller::checkedPatternDto(const juce::String& slot) const {
    if (bridge_.queuedRequests() > 0) throw std::invalid_argument("Ausstehende Pattern-Lab-Änderung zuerst synchronisieren");
    if (slot != "A" && slot != "B") throw std::invalid_argument("Patternquelle muss A oder B sein");
    const auto& selected = slot == "B" ? candidateDto_ : dto_;
    if (selected.isVoid()) throw std::invalid_argument(slot == "B" ? "Kandidat B fehlt" : "Pattern A fehlt");
    return selected;
}

tb3::pattern::PatternData Controller::checkedExportPattern(const juce::String& source) const {
    return tb3::patternlab::toPatternData(checkedPatternDto(source));
}

std::filesystem::path Controller::namedPatternPath(const juce::String& slot) const {
    if (slot == "A") return namedPatternPaths_[0];
    if (slot == "B") return namedPatternPaths_[1];
    return {};
}

bool Controller::saveNamedPattern(const juce::String& slot, const std::filesystem::path& target, bool overwrite) {
    try {
        const auto& pattern = checkedPatternDto(slot);
        store_.saveNamed(target, pattern, slot, overwrite);
        namedPatternPaths_[slot == "B" ? 1 : 0] = target;
        report(u8("Pattern ") + slot + u8(" gespeichert: ")
                   + juce::String(target.filename().wstring().c_str())
                   + u8(" · nur lokale Pattern-Datei · keine MIDI-/SysEx-Ausgabe"), false);
        return true;
    } catch (const std::exception& error) {
        report(u8("Pattern ") + slot + u8(" nicht gespeichert: ") + u8(error.what()), true);
        return false;
    }
}

bool Controller::loadNamedPattern(const std::filesystem::path& source, const juce::String& target, bool confirmed) {
    if (!confirmed) return false;
    try {
        if (target != "A" && target != "B") throw std::invalid_argument("Patternziel muss A oder B sein");
        if (bridge_.queuedRequests() > 0) throw std::invalid_argument("Ausstehende Pattern-Lab-Änderung zuerst synchronisieren");
        const auto loaded = store_.loadNamed(source);
        const auto nextA = target == "A" ? loaded.dto : dto_;
        const auto nextB = target == "B" ? loaded.dto : candidateDto_;
        store_.save(nextA, nextB, playbackSlot_, playbackSource_);
        dto_ = nextA;
        candidateDto_ = nextB;
        namedPatternPaths_[target == "B" ? 1 : 0] = source;
        if (playbackSource_ == target) {
            playbackDto_ = loaded.dto;
            player_.updatePattern(playerPattern());
        }
        stateDelivered_ = false;
        pushStateToView();
        report(u8("Pattern-Datei nach ") + target + u8(" geladen: ")
                   + juce::String(source.filename().wstring().c_str())
                   + u8(" · Gegenpattern, Wiedergabequelle und KEEP-Kontext unverändert · keine MIDI-/SysEx-Ausgabe"), false);
        return true;
    } catch (const std::exception& error) {
        report(u8("Pattern-Datei nicht nach ") + target + u8(" geladen: ") + u8(error.what()), true);
        return false;
    }
}

std::string Controller::exportStepGuide(const juce::String& source, int slot,
                                        const std::filesystem::path& outputFile) {
    try {
        auto result = tb3::pattern::exportStepGuide(checkedExportPattern(source), slot, source.toStdString(), outputFile);
        report(u8("Step-Anleitung direkt aus Quelle ") + source + u8(" erzeugt · kein Backup, kein PRM-Export, keine MIDI-Nachrichten"), false);
        return result;
    } catch (const std::exception& error) {
        report(u8("Step-Anleitung nicht erzeugt: ") + u8(error.what()), true);
        throw;
    }
}

tb3::pattern::StepTransferPackage Controller::exportPrm(const juce::String& source, int slot,
                                                        const std::filesystem::path& backupDirectory,
                                                        const std::filesystem::path& outputDirectory) {
    try {
        auto result = tb3::pattern::exportStepTransfer(checkedExportPattern(source), slot, source.toStdString(),
                                                       backupDirectory, outputDirectory);
        report(u8("PRM-Export lokal vorbereitet: Quelle ") + source + u8(", Slot ") + juce::String(slot)
                   + u8(" · vollständiges Backup geprüft · keine MIDI-Nachrichten, kein Restore"), false);
        return result;
    } catch (const std::exception& error) {
        report(u8("PRM-Export nicht erzeugt: ") + u8(error.what()), true);
        throw;
    }
}

tb3::pattern::PatternData Controller::previewPrmImport(const std::filesystem::path& source) {
    try {
        std::ifstream input(source, std::ios::binary);
        if (!input) throw std::runtime_error("PRM-Datei nicht lesbar");
        std::ostringstream text;
        text << input.rdbuf();
        return tb3::pattern::patternFromPrm(tb3::pattern::parsePrm(text.str()));
    } catch (const std::exception& error) {
        report(u8("PRM-Import abgelehnt: ") + u8(error.what()), true);
        throw;
    }
}

bool Controller::importPrm(const std::filesystem::path& source, const juce::String& target, bool confirmed) {
    if (!confirmed) return false;
    if (target != "A" && target != "B") throw std::invalid_argument("Importziel muss A oder B sein");
    try {
        const auto imported = importedDto(previewPrmImport(source), target);
        const auto nextA = target == "A" ? imported : dto_;
        const auto nextB = target == "B" ? imported : candidateDto_;
        store_.save(nextA, nextB, target, playbackSource_);
        dto_ = nextA;
        candidateDto_ = nextB;
        playbackSlot_ = target;
        if (playbackSource_ == target) playbackDto_ = imported;
        if (playbackSource_ == target) player_.updatePattern(playerPattern());
        stateDelivered_ = false;
        pushStateToView();
        report(u8("PRM nach ") + target + u8(" importiert · Gegenpattern und Wiedergabequelle erhalten · keine MIDI-Nachrichten"), false);
        emitPlaybackState();
        return true;
    } catch (const std::exception& error) {
        report(u8("PRM-Import fehlgeschlagen: ") + u8(error.what()), true);
        return false;
    }
}

bool Controller::prepareDirectTransfer(const juce::String& source, int slot) {
    try {
        if (bridge_.queuedRequests() > 0) throw std::invalid_argument("Ausstehende Pattern-Lab-Änderung zuerst synchronisieren");
        if (source != "A" && source != "B") throw std::invalid_argument("Patternquelle muss A oder B sein");
        if (source == "B" && !hasCandidate()) throw std::invalid_argument("Kandidat B fehlt");
        if (playing()) throw std::invalid_argument("Wiedergabe zuerst stoppen");
        if (!engine_.requestPatternRead(slot)) throw std::runtime_error("Pattern-Read abgelehnt: Identity, Verbindung und laufende Transfers prüfen");
        pendingPatternAction_ = PendingPatternAction::DirectTransfer;
        pendingTransferSource_ = source;
        pendingPatternSlot_ = slot;
        report(u8("Lese aktuell gewählten TB-3-Slot vor dem SysEx-Transfer; noch kein Schreibzugriff"), false);
        return true;
    } catch (const std::exception& error) {
        pendingPatternAction_ = PendingPatternAction::None;
        report(u8("Direkter SysEx-Transfer nicht vorbereitet: ") + u8(error.what()), true);
        return false;
    }
}

bool Controller::confirmDirectTransfer(bool confirmed) {
    if (!directTransferConfirmationPending()) return false;
    if (!confirmed) {
        pendingPatternAction_ = PendingPatternAction::None;
        report(u8("SysEx-Transfer abgebrochen; nur gelesen, kein DT1 gesendet"), false);
        return false;
    }
    try {
        const auto& selected = pendingTransferSource_ == "B" ? candidateDto_ : dto_;
        const auto target = tb3::pattern::prepareStepTransfer(tb3::patternlab::toPatternData(selected), *engine_.observedPattern(),
                                                              pendingPatternSlot_, pendingTransferSource_.toStdString()).document;
        if (!engine_.sendPatternDump(target, pendingPatternSlot_, true))
            throw std::runtime_error("Schreibfreigabe ist nicht mehr gültig; kein automatischer Retry");
        return true;
    } catch (const std::exception& error) {
        pendingPatternAction_ = PendingPatternAction::None;
        report(u8("Direkter SysEx-Transfer abgelehnt: ") + u8(error.what()), true);
        return false;
    }
}

bool Controller::requestPitchProbeRead() {
    if (!diagnosticsMode_ || playing() || !engine_.requestPatternRead(34)) {
        report(u8("Pitch-RQ1-Test abgelehnt: Diagnosemodus, bestätigte TB-3, Slot 34 und freie Übertragung erforderlich"), true);
        return false;
    }
    pendingPatternAction_ = PendingPatternAction::PitchProbe;
    pendingPatternSlot_ = 34;
    report(u8("Slot-34-Baseline wird gelesen; kein DT1 wird dabei gesendet"), false);
    return true;
}

int Controller::pitchProbeBaseline() const {
    return engine_.observedPattern() ? engine_.observedPattern()->steps[0].pitch : 0;
}

int Controller::pitchProbeTarget() const {
    const auto baseline = pitchProbeBaseline();
    return baseline == 0 ? 0 : baseline == 37 ? 38 : 37;
}

bool Controller::confirmPitchProbeWrite(bool confirmed) {
    if (!pitchProbeConfirmationPending()) return false;
    if (!confirmed) {
        pendingPatternAction_ = PendingPatternAction::None;
        report(u8("Pitch-Einzeltest abgebrochen; nur RQ1, kein DT1 gesendet"), false);
        return false;
    }
    const auto target = pitchProbeTarget();
    if (!engine_.writePatternStep(tb3::pattern::PatternBlock::Pitch, 0, target, 34, true)) {
        pendingPatternAction_ = PendingPatternAction::None;
        report(u8("Pitch-DT1 wurde nicht gesendet; Freigabe oder Verbindung nicht mehr gültig"), true);
        return false;
    }
    return true;
}

bool Controller::directTransferConfirmationPending() const {
    return pendingPatternAction_ == PendingPatternAction::DirectTransfer
        && engine_.patternTransferStatus().state == engine::PatternTransferState::ReadReady;
}

bool Controller::pitchProbeConfirmationPending() const {
    return pendingPatternAction_ == PendingPatternAction::PitchProbe
        && engine_.patternTransferStatus().state == engine::PatternTransferState::ReadReady;
}

void Controller::exportSmf(const juce::File& target, std::function<void(bool)> done) {
    const auto finish = [done](bool ok) { if (done) done(ok); };
    if (!viewReady_ || !hasPattern()) {
        report(u8("SMF-Export nicht m\xC3\xB6glich: Pattern Lab nicht geladen oder kein Pattern"), true);
        finish(false);
        return;
    }
    std::weak_ptr<bool> alive = alive_;
    bridge_.request("exportSMF", object({{"profile", "tb03"}, {"loops", 1}}),
                    [this, alive, target, finish](bool ok, const juce::var& result) {
        if (const auto a = alive.lock(); !a || !*a) return;
        if (!ok) {
            report(u8("SMF-Export fehlgeschlagen: ") + describe(result), true);
            finish(false);
            return;
        }
        juce::MemoryOutputStream bytes;
        const auto text = result.getProperty("smfBase64", "").toString();
        if (!juce::Base64::convertFromBase64(bytes, text) || bytes.getDataSize() < 14
            || std::memcmp(bytes.getData(), "MThd", 4) != 0) {
            report(u8("SMF-Export fehlgeschlagen: Antwort ist keine Standard-MIDI-Datei"), true);
            finish(false);
            return;
        }
        try {
            tb3::library::writeFileAtomically(std::filesystem::path(target.getFullPathName().toWideCharPointer()),
                                              std::string(static_cast<const char*>(bytes.getData()), bytes.getDataSize()));
        } catch (const std::exception& error) {
            report(u8("SMF-Export fehlgeschlagen, Datei nicht geschrieben: ") + u8(error.what()), true);
            finish(false);
            return;
        }
        report(u8("SMF exportiert: ") + target.getFileName() + " (" + juce::String(static_cast<int>(bytes.getDataSize()))
                   + u8(" Bytes, Profil TB-03/TB-3)"), false);
        finish(true);
    });
}

void Controller::importSmf(const juce::File& source, std::function<void(bool)> done) {
    const auto finish = [done](bool ok) { if (done) done(ok); };
    const auto fail = [&](const juce::String& text) {
        report(u8("SMF-Import fehlgeschlagen: ") + text, true);
        finish(false);
    };
    if (!viewReady_) return fail(u8("Pattern Lab nicht geladen"));
    if (!source.existsAsFile()) return fail(u8("Datei nicht gefunden"));
    if (source.getSize() > maxImportSmfBytes)
        return fail(u8("Datei gr\xC3\xB6\xC3\x9F" "er als 128 KiB"));
    juce::MemoryBlock data;
    if (!source.loadFileAsData(data)) return fail(u8("Datei nicht lesbar"));
    if (data.getSize() < 14 || std::memcmp(data.getData(), "MThd", 4) != 0)
        return fail(u8("keine Standard-MIDI-Datei (MThd fehlt)"));
    const auto base64 = juce::Base64::toBase64(data.getData(), data.getSize());
    std::weak_ptr<bool> alive = alive_;
    const auto name = source.getFileNameWithoutExtension();
    bridge_.request("importSMF", object({{"smfBase64", base64}, {"name", name}}),
                    [this, alive, name, finish](bool ok, const juce::var& result) {
        if (const auto a = alive.lock(); !a || !*a) return;
        const auto failed = [&](const juce::String& text) {
            report(u8("SMF-Import fehlgeschlagen: ") + text, true);
            finish(false);
        };
        if (!ok) return failed(describe(result));
        const auto pattern = result.getProperty("pattern", {});
        if (const auto problem = validateDto(pattern)) return failed(u8("Ergebnis ist kein g\xC3\xBCltiges Pattern: ") + *problem);
        try {
            store_.save(pattern);
        } catch (const std::exception& error) {
            return failed(u8("Pattern nicht gespeichert: ") + u8(error.what()));
        }
        dto_ = pattern;
        candidateDto_ = juce::var();
        playbackDto_ = pattern;
        playbackSlot_ = "A";
        playbackSource_ = "A";
        player_.updatePattern(playerPattern());
        const auto losses = result.getProperty("losses", juce::var(juce::Array<juce::var>()));
        stateDelivered_ = false;
        std::weak_ptr<bool> again = alive_;
        bridge_.request("loadPattern", object({{"pattern", dto_}, {"candidatePattern", candidateDto_}, {"slot", "A"}, {"source", "A"}, {"assumptions", losses}}),
                        [this, again](bool delivered, const juce::var& reply) {
            if (const auto a = again.lock(); !a || !*a) return;
            if (delivered) stateDelivered_ = true;
            else report(u8("Importiertes Pattern nicht angezeigt: ") + describe(reply), true);
        });
        report(u8("SMF importiert: ") + name + " (" + juce::String(pattern.getProperty("steps", {}).size()) + " Steps, "
                   + juce::String(losses.isArray() ? losses.size() : 0) + u8(" Verlust-/Annahmehinweise)"), false);
        finish(true);
    });
}

// ---------------------------------------------------------------- UX-007 external clock

tb3::pattern::PatternData Controller::playerPattern() const {
    auto pattern = toPatternData(playbackDto_);
    // Under external sync the grid is the clock tick, not milliseconds: the player runs on a
    // virtual time of one fixed reference tempo, so A and B (and a loop-boundary swap) stay
    // phase-locked whatever their stored tempo is. The external tempo only moves the ticks.
    if (clockSource_ == ClockSource::External) pattern.tempoBpm = 120.0;
    else if (playbackDto_.hasProperty("tempo")) pattern.tempoBpm = transportTempo();
    return pattern;
}

Controller::Clock::time_point Controller::virtualTime(std::int64_t ticks) const {
    constexpr double msPerTick = 60000.0 / (24.0 * 120.0);
    return epoch_ + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double, std::milli>(
                        static_cast<double>(ticks) * msPerTick));
}

void Controller::setClockSource(ClockSource source) {
    if (source == clockSource_) return;
    if (playing()) stop(tb3::pattern::StopReason::User);
    clockSource_ = source;
    if (hasPattern()) player_.updatePattern(playerPattern());
    report(source == ClockSource::External
               ? u8("Clock-Quelle Extern \xC2\xB7 der Editor erzeugt keine eigene Clock; A/B folgt dem Clock-Eingang, TB-3-Sequencer erh\xC3\xA4lt ihn weitergeleitet")
               : u8("Clock-Quelle Intern \xC2\xB7 Pattern Lab nutzt die eigene Zeitbasis"), false);
    emitPlaybackState();
}

void Controller::setClockPortOpen(bool open, bool tb3OwnPort) {
    clockPortOpen_ = open;
    clockPortIsTb3_ = tb3OwnPort;
    // Closed: forward nothing from now on; the next tick stops the TB-3 once. An input that is
    // reopened before that tick keeps an armed relay working, but never relays the TB-3 to itself.
    std::lock_guard lock(relayMutex_);
    relayEnabled_ = open && relaying_ && !tb3OwnPort;
}

void Controller::playExternal(Clock::time_point now) {
    if (!clockPortOpen_) {
        if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
        report(u8("Externe Clock: kein Clock-Eingang ge\xC3\xB6" "ffnet (Device \xE2\x86\x92 Clock-Eingang w\xC3\xA4hlen)"), true);
        emitPlaybackState();
        return;
    }
    if (playbackSource_ == "TB3") {
        if (clockPortIsTb3_) {
            if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
            report(u8("Keine Weiterleitung der TB-3-eigenen Clock an die TB-3 (Schleife) \xC2\xB7 externen Taktgeber als Clock-Eingang w\xC3\xA4hlen"), true);
            emitPlaybackState();
            return;
        }
        startRelay();
        return;
    }
    const auto snap = externalClock_.snapshot(now);
    armed_ = true;
    armedGeneration_ = engine_.connectionGeneration();
    pendingStartAtZero_ = false;
    seenStarts_ = snap.startCount;
    seenContinues_ = snap.continueCount;
    seenStops_ = snap.stopCount;
    heldAfterLoss_ = false;
    // A transport that already runs is joined at the next loop boundary, never mid-pattern.
    joinPending_ = snap.signal && snap.running && snap.position >= 0;
    report(joinPending_ ? u8("Pattern Lab ") + playbackSource_ + u8(" wartet auf die n\xC3\xA4" "chste Loop-Grenze der laufenden externen Clock")
                        : u8("Pattern Lab ") + playbackSource_ + u8(" bereit \xC2\xB7 wartet auf externen Start (FA/FB)"), false);
    emitPlaybackState();
}

void Controller::onClockInput(std::span<const std::uint8_t> message, Clock::time_point now) {
    externalClock_.onMessage(message, now);
    if (message.size() != 1 || (message[0] != 0xf8 && message[0] != 0xfa && message[0] != 0xfb && message[0] != 0xfc)) return;
    std::lock_guard lock(relayMutex_);
    if (relayEnabled_ && !relayTransport_.send(message)) relayFailed_ = true;
}

void Controller::startRelay() {
    if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(true);
    if (const auto refusal = engine_.beginPatternPlayback()) {
        if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(false);
        report(u8("TB-3-Transport abgelehnt, nichts gesendet: ") + u8(*refusal), true);
        emitPlaybackState();
        return;
    }
    hardwareGeneration_ = engine_.connectionGeneration();
    hardwarePlaying_ = true;
    relaying_ = true;
    relaySawSignal_ = false;
    relayFailed_ = false;
    {
        std::lock_guard lock(relayMutex_);
        relayEnabled_ = true;
    }
    report(u8("Externe Clock wird an die TB-3 weitergeleitet \xC2\xB7 TB-3 auf AUTO stellen \xC2\xB7 "
              "sie startet mit dem n\xC3\xA4" "chsten externen Start (FA)"), false);
    emitPlaybackState();
}

void Controller::stopRelay() {
    std::lock_guard lock(relayMutex_);
    relayEnabled_ = false;
    relaying_ = false;
}

void Controller::startFollowing(std::int64_t originTicks, std::int64_t position) {
    if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(true);
    playbackDto_ = selectedPattern();
    const auto outcome = player_.play(playerPattern(), virtualTime(originTicks));
    if (!outcome.started) {
        armed_ = false;
        joinPending_ = false;
        if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
        report(u8("Externer Start abgelehnt, nichts gesendet: ") + u8(outcome.message), true);
        emitPlaybackState();
        return;
    }
    following_ = true;
    joinPending_ = false;
    player_.tick(virtualTime(position));
    report(u8("Pattern Lab ") + playbackSource_ + u8(" folgt der externen Clock"), false);
    emitPlaybackState();
}

void Controller::stopFollowing(const juce::String& message) {
    following_ = false;
    joinPending_ = false;
    if (player_.playing()) player_.stop(tb3::pattern::StopReason::User);
    if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
    report(message, false);
    emitPlaybackState();
}

void Controller::disarmExternal() {
    armed_ = false;
    pendingStartAtZero_ = false;
    joinPending_ = false;
    heldAfterLoss_ = false;
    following_ = false;
    if (player_.playing()) player_.stop(tb3::pattern::StopReason::User);
}

void Controller::tickExternal(Clock::time_point now) {
    if (!armed_) return;
    if (engine_.connectionGeneration() != armedGeneration_ || !engine_.writesAllowed()) {
        disarmExternal();
        if (!diagnosticsMode_ && !player_.cleanupPending()) player_.setHardwarePlaybackReleased(false);
        report(u8("Externe Synchronisation beendet \xC2\xB7 TB-3-Verbindung verloren, kein automatischer Neustart"), true);
        emitPlaybackState();
        return;
    }
    if (!clockPortOpen_) {
        if (following_) stopFollowing(u8("Clock-Eingang geschlossen \xC2\xB7 Pattern gestoppt, wartet auf externen Start"));
        joinPending_ = false;
        return;
    }
    const auto snap = externalClock_.snapshot(now);
    const bool newStart = snap.startCount != seenStarts_;
    const bool newContinue = snap.continueCount != seenContinues_;
    const bool newStop = snap.stopCount != seenStops_;
    seenStarts_ = snap.startCount;
    seenContinues_ = snap.continueCount;
    seenStops_ = snap.stopCount;
    if (newStart || newContinue) heldAfterLoss_ = false;
    if (following_ && !player_.playing()) { // the player ended itself (e.g. lost TB-3 session)
        following_ = false;
        joinPending_ = false;
        return;
    }
    if (newStop && !snap.running) pendingStartAtZero_ = false;
    if (following_) {
        if (!snap.signal) {
            externalClock_.holdTransport();
            heldAfterLoss_ = true;
            stopFollowing(u8("Externe Clock verloren \xC2\xB7 Pattern gestoppt, wartet auf neuen Start (FA/FB)"));
            return;
        }
        if (newStart) {
            player_.stop(tb3::pattern::StopReason::User); // restart from step 1 on the new Start
            following_ = false;
        } else if (newStop && !snap.running) {
            stopFollowing(u8("Externer Stop (FC) \xC2\xB7 Pattern gestoppt, wartet auf n\xC3\xA4" "chsten Start"));
            return;
        } else {
            if (snap.position >= 0) player_.tick(virtualTime(snap.position));
            return;
        }
    }
    if (heldAfterLoss_ || !snap.signal || !snap.running) return;
    if (newStart) {
        joinPending_ = false;
        if (snap.position >= 0) startFollowing(0, snap.position);
        else pendingStartAtZero_ = true; // the first F8 after FA is the step-1 downbeat
        return;
    }
    if (newContinue) joinPending_ = true;
    if (pendingStartAtZero_ && snap.position >= 0) {
        pendingStartAtZero_ = false;
        startFollowing(0, snap.position);
        return;
    }
    if (joinPending_ && snap.position >= 0) {
        const auto data = playerPattern();
        const std::int64_t loopTicks = static_cast<std::int64_t>(data.steps.size()) * (24 / data.stepsPerBeat);
        if (loopTicks > 0 && snap.position % loopTicks == 0) startFollowing(snap.position, snap.position);
    }
}

Controller::ExternalStatus Controller::externalStatus(Clock::time_point now) const {
    ExternalStatus status;
    if (clockSource_ == ClockSource::Internal) {
        status.text = u8("Clock: intern");
        return status;
    }
    const auto snap = externalClock_.snapshot(now);
    status.signal = snap.signal;
    status.running = snap.running;
    status.bpm = snap.bpm;
    status.following = following_;
    if (!clockPortOpen_) {
        status.text = u8("Clock: extern \xC2\xB7 kein Eingang ge\xC3\xB6" "ffnet");
        return status;
    }
    if (!snap.signal) {
        status.text = u8("Clock: extern \xC2\xB7 kein Signal") + (heldAfterLoss_ ? u8(" (Pattern gehalten)") : juce::String());
        return status;
    }
    status.text = u8("Clock: extern \xC2\xB7 ") + (snap.bpm > 0.0 ? juce::String(snap.bpm, 1) + u8(" BPM") : u8("Tempo wird ermittelt"))
                + u8(" \xC2\xB7 Transport ") + (snap.running ? u8("l\xC3\xA4uft") : u8("steht"))
                + (relaying_ ? u8(" \xC2\xB7 an TB-3 weitergeleitet")
                             : following_ ? u8(" \xC2\xB7 Pattern folgt") : armed_ ? u8(" \xC2\xB7 wartet auf Start") : juce::String());
    return status;
}

void Controller::tick(Clock::time_point now) {
    bridge_.tick(now);
    const auto& patternTransfer = engine_.patternTransferStatus();
    if (patternTransfer.revision != lastPatternRevision_) {
        lastPatternRevision_ = patternTransfer.revision;
        switch (patternTransfer.state) {
            case engine::PatternTransferState::ReadReady:
                if (pendingPatternAction_ == PendingPatternAction::PitchProbe)
                    report(u8("Slot 34 gelesen: Step-1-Pitch ") + juce::String(engine_.observedPattern()->steps[0].pitch)
                               + u8(" · separater DT1 würde ") + juce::String(pitchProbeTarget())
                               + u8(" schreiben und anschließend nur live verifizieren"), false);
                else if (pendingPatternAction_ == PendingPatternAction::DirectTransfer)
                    report(u8("Aktueller TB-3-Puffer gelesen · Ziel Slot ") + juce::String(pendingPatternSlot_)
                               + u8(" muss jetzt ausdrücklich bestätigt werden"), false);
                else
                    report(u8(patternTransfer.message), false);
                break;
            case engine::PatternTransferState::Verified: {
                const bool directTransfer = pendingPatternAction_ == PendingPatternAction::DirectTransfer;
                pendingPatternAction_ = PendingPatternAction::None;
                if (directTransfer)
                    report(u8("Live-Rücklesung bytegleich · Zum dauerhaften Speichern an der TB-3 bei STOP [REALTIME REC] genau einmal drücken "
                              "(ON, PLAY/STOP blinkt, rEC) · keine Noten, kein START/STOP, kein zweiter Druck · direkt aus rEC regulär kaltstarten; "
                              "danach anderen Slot und erneut Zielslot wählen"), false);
                else
                    report(u8(patternTransfer.message), false);
                break;
            }
            case engine::PatternTransferState::Failed:
                pendingPatternAction_ = PendingPatternAction::None;
                report(u8(patternTransfer.message), true);
                break;
            case engine::PatternTransferState::Idle: break;
            case engine::PatternTransferState::Reading:
            case engine::PatternTransferState::Writing:
            case engine::PatternTransferState::Verifying:
                report(u8(patternTransfer.message), false);
                break;
        }
    }
    if (relaying_ && !clockPortOpen_) {
        stopHardware(tb3::pattern::StopReason::Disconnected);
        report(u8("Clock-Eingang geschlossen \xC2\xB7 TB-3 gestoppt, kein automatischer Neustart"), true);
    } else if (relaying_) {
        const bool signal = externalClock_.snapshot(now).signal;
        if (relaySawSignal_ && !signal) { // halt the instrument once; the relay stays armed
            const std::array<std::uint8_t, 1> stopMessage {0xfc};
            engine_.sendPatternMessage(stopMessage);
            report(u8("Externe Clock verloren \xC2\xB7 FC an die TB-3, wartet auf neuen Start"), false);
        }
        relaySawSignal_ = signal;
    }
    if (hardwarePlaying_ && (engine_.connectionGeneration() != hardwareGeneration_ || !engine_.writesAllowed()
                             || !engine_.patternPlaybackActive() || relayFailed_.load()
                             || (!relaying_ && !hardwareClock_.running()))) {
        stopHardware(tb3::pattern::StopReason::Disconnected);
        report(u8("TB-3-Transport beendet \xC2\xB7 Verbindung oder Clock-Ausgabe verloren, kein automatischer Neustart"), true);
    }
    tickExternal(now);
    if (!following_) player_.tick(now);
    if (recordingTestActive_) {
        const bool lostConnection = engine_.connectionGeneration() != hardwareGeneration_ || !engine_.writesAllowed();
        const bool clockFailed = !hardwareClock_.running();
        if (!player_.playing() || lostConnection || clockFailed) {
            const auto reason = lostConnection || clockFailed ? tb3::pattern::StopReason::Disconnected
                                                              : player_.lastStopReason();
            const bool incomplete = lostConnection || clockFailed || player_.skippedLate() > recordingSkippedLateAtStart_
                                    || reason != tb3::pattern::StopReason::User;
            finishRecordingTest(reason, incomplete);
        }
    }
    if (!diagnosticsMode_ && !playing() && player_.hardwarePlaybackReleased() && !player_.cleanupPending())
        player_.setHardwarePlaybackReleased(false);
    if (lastPlaying_ && !playing()) {
        if (!hardwarePlaying_ && playbackSource_ != "TB3")
            report(diagnosticsMode_
                       ? u8("Pattern beendet (") + u8(tb3::pattern::toString(player_.lastStopReason()))
                             + u8(") \xC2\xB7 wartende Events verworfen, kein Replay")
                       : u8("Wiedergabe beendet \xC2\xB7 kein automatischer Neustart"), true);
        emitPlaybackState();
    } else if (engine_.writesAllowed() != lastIdentityConfirmed_) {
        emitPlaybackState();
    }
}

} // namespace tb3::patternlab
