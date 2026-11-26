#include "PatternLabController.h"

#include <array>
#include <cstring>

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
} // namespace

Controller::Controller(engine::Tb3Engine& engine, studio::midi::IMidiTransport& clockTransport,
                       std::filesystem::path storeDirectory, std::uint8_t channel, bool diagnosticsMode)
    : engine_(engine), store_(std::move(storeDirectory)), player_(engine, channel), hardwareClock_(clockTransport),
      bridge_([this](const juce::String& type, const juce::var& payload) { return handle(type, payload); }),
      diagnosticsMode_(diagnosticsMode) {
    startupLoad_ = store_.load();
    dto_ = startupLoad_.dto;
    candidateDto_ = startupLoad_.candidateDto;
    playbackSlot_ = startupLoad_.playbackSlot;
    playbackSource_ = startupLoad_.playbackSource;
    playbackDto_ = playbackSlot_ == "B" && hasCandidate() ? candidateDto_ : dto_;
    if (hasPattern()) player_.updatePattern(toPatternData(playbackDto_));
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
        player_.updatePattern(toPatternData(playbackDto_));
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
    return static_cast<double>(playbackDto_.getProperty("tempo", 120.0));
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
    if (playing() && crossHardwareBoundary) stop(tb3::pattern::StopReason::User);
    playbackSource_ = source;
    if (source != "TB3") {
        playbackSlot_ = source;
        playbackDto_ = selectedPattern();
        player_.updatePattern(toPatternData(playbackDto_));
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
    if (!diagnosticsMode_) player_.setHardwarePlaybackReleased(true);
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
    playbackDto_ = selectedPattern();
    const auto outcome = player_.play(toPatternData(playbackDto_), now);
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

void Controller::stopHardware(tb3::pattern::StopReason reason, bool allSoundOff) {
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
    if (!released && (hardwarePlaying_ || hardwareClock_.running())) stopHardware(tb3::pattern::StopReason::Locked);
    player_.setHardwarePlaybackReleased(released);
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
        player_.updatePattern(toPatternData(playbackDto_));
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

void Controller::tick(Clock::time_point now) {
    bridge_.tick(now);
    if (hardwarePlaying_ && (engine_.connectionGeneration() != hardwareGeneration_ || !engine_.writesAllowed()
                             || !engine_.patternPlaybackActive() || !hardwareClock_.running())) {
        stopHardware(tb3::pattern::StopReason::Disconnected);
        report(u8("TB-3-Transport beendet \xC2\xB7 Verbindung oder Clock-Ausgabe verloren, kein automatischer Neustart"), true);
    }
    player_.tick(now);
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
