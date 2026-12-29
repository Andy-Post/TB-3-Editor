#include "PatternLabComponent.h"

#include <cstring>

namespace {
juce::String u8(const char* text) { return juce::String::fromUTF8(text); }
constexpr auto textColour = 0xffe5e8e7;
constexpr auto mutedColour = 0xff8f9896;
constexpr auto okColour = 0xff67d9e8;
constexpr auto errorColour = 0xffff6262;
constexpr auto lockColour = 0xffffb454;

const char* mimeFor(const juce::String& extension) {
    const auto e = extension.toLowerCase();
    if (e == "html" || e == "htm") return "text/html";
    if (e == "js" || e == "mjs") return "text/javascript";
    if (e == "css") return "text/css";
    if (e == "json") return "application/json";
    if (e == "svg") return "image/svg+xml";
    if (e == "png") return "image/png";
    if (e == "mid" || e == "midi") return "audio/midi";
    if (e == "ico") return "image/vnd.microsoft.icon";
    return "application/octet-stream";
}

// 16-step monophonic SMF for the native self-test (format 0, 96 ppq, 120 BPM).
juce::MemoryBlock selfTestSmf() {
    juce::MemoryOutputStream track;
    const auto delta = [&](int ticks) {
        std::uint8_t buffer[4];
        int count = 0;
        buffer[count++] = static_cast<std::uint8_t>(ticks & 0x7f);
        while ((ticks >>= 7) > 0) buffer[count++] = static_cast<std::uint8_t>(0x80 | (ticks & 0x7f));
        while (count > 0) track.writeByte(static_cast<char>(buffer[--count]));
    };
    const std::uint8_t tempo[] {0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20};
    track.write(tempo, sizeof(tempo));
    const int pitches[16] {36, 36, 48, 36, 39, 36, 43, 36, 36, 41, 36, 46, 36, 48, 39, 36};
    for (int i = 0; i < 16; ++i) {
        delta(i == 0 ? 0 : 12);
        const std::uint8_t on[] {0x90, static_cast<std::uint8_t>(pitches[i]), static_cast<std::uint8_t>(i % 4 == 0 ? 120 : 64)};
        track.write(on, 3);
        delta(12);
        const std::uint8_t off[] {0x80, static_cast<std::uint8_t>(pitches[i]), 0};
        track.write(off, 3);
    }
    const std::uint8_t end[] {0x00, 0xff, 0x2f, 0x00};
    track.write(end, sizeof(end));
    juce::MemoryOutputStream file;
    file.write("MThd", 4);
    const std::uint8_t header[] {0, 0, 0, 6, 0, 0, 0, 1, 0, 96};
    file.write(header, sizeof(header));
    file.write("MTrk", 4);
    const auto size = static_cast<std::uint32_t>(track.getDataSize());
    const std::uint8_t length[] {static_cast<std::uint8_t>(size >> 24), static_cast<std::uint8_t>(size >> 16),
                                 static_cast<std::uint8_t>(size >> 8), static_cast<std::uint8_t>(size)};
    file.write(length, 4);
    file.write(track.getData(), track.getDataSize());
    return file.getMemoryBlock();
}
} // namespace

struct PatternLabComponent::ViewToken {
    std::uint64_t viewId {};
    juce::Component* browser {};
    int blockedNavigations {};
    juce::String lastBlocked;
};

#if TB3_PATTERN_LAB_WEBVIEW
namespace {
class LabBrowser final : public juce::WebBrowserComponent {
public:
    LabBrowser(const Options& options, std::shared_ptr<void> token, std::function<void(const juce::String&)> blocked)
        : WebBrowserComponent(options), token_(std::move(token)), blocked_(std::move(blocked)) {}
    // Content boundary (contract §1/§10): only the locally bundled origin loads.
    bool pageAboutToLoad(const juce::String& url) override {
        if (url.startsWith(getResourceProviderRoot())) return true;
        if (blocked_) blocked_(url);
        return false;
    }
    void newWindowAttemptingToLoad(const juce::String& url) override {
        if (blocked_) blocked_(url);
    }
private:
    std::shared_ptr<void> token_;
    std::function<void(const juce::String&)> blocked_;
};
} // namespace
#endif

bool PatternLabComponent::webViewCompiledIn() { return TB3_PATTERN_LAB_WEBVIEW != 0; }

juce::File PatternLabComponent::bundleDirectory() {
    return juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("PatternLab");
}

PatternLabComponent::PatternLabComponent(tb3::patternlab::Controller& controller) : controller_(controller) {
    exportButton_.setButtonText(u8("SMF exportieren\xE2\x80\xA6"));
    importButton_.setButtonText(u8("SMF importieren\xE2\x80\xA6"));
    recordingButton_.setButtonText(u8("MIDI-Aufnahmetest\xE2\x80\xA6"));
    stepGuideButton_.setButtonText(u8("Step-Anleitung\xE2\x80\xA6"));
    exportPrmButton_.setButtonText(u8("PRM exportieren\xE2\x80\xA6"));
    importPrmButton_.setButtonText(u8("PRM importieren\xE2\x80\xA6"));
    directTransferButton_.setButtonText(u8("Aktuellen Slot lesen\xE2\x80\xA6"));
    probeReadButton_.setButtonText(u8("Slot-34-RQ1"));
    probeWriteButton_.setButtonText(u8("Pitch-DT1\xE2\x80\xA6"));
    patternSlot_.addItem("A", 1);
    patternSlot_.addItem("B", 2);
    patternSlot_.setSelectedId(1, juce::dontSendNotification);
    transferSource_.addItem("A", 1);
    transferSource_.addItem("B", 2);
    transferSource_.setSelectedId(1, juce::dontSendNotification);
    for (int slot = 1; slot <= 64; ++slot)
        transferTarget_.addItem("Bank " + juce::String((slot - 1) / 8 + 1) + " / Platz " + juce::String((slot - 1) % 8 + 1)
                                    + " (" + juce::String(slot) + ")", slot);
    transferTarget_.setSelectedId(34, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> {&playButton_, &stopButton_, &releaseToggle_,
                                                            &patternSlot_, &savePatternButton_, &savePatternAsButton_, &loadPatternButton_,
                                                            &exportButton_, &importButton_, &reloadButton_, &recordingButton_,
                                                            &transferSource_, &transferTarget_, &stepGuideButton_, &exportPrmButton_, &importPrmButton_,
                                                            &directTransferButton_, &probeReadButton_, &probeWriteButton_, &status_, &unavailable_})
        addAndMakeVisible(c);
    releaseToggle_.setVisible(controller_.diagnosticsMode());
    reloadButton_.setVisible(controller_.diagnosticsMode());
    recordingButton_.setVisible(false);
    directTransferButton_.setVisible(true);
    probeReadButton_.setVisible(controller_.diagnosticsMode());
    probeWriteButton_.setVisible(controller_.diagnosticsMode());
    releaseToggle_.setToggleState(false, juce::dontSendNotification); // locked by default, never persisted
    releaseToggle_.setTooltip(u8("Standardm\xC3\xA4\xC3\x9Fig gesperrt. Die Freigabe gilt nur f\xC3\xBCr diese Sitzung; "
                                 "zus\xC3\xA4tzlich ist eine best\xC3\xA4tigte TB-3-Identity n\xC3\xB6tig."));
    releaseToggle_.onClick = [this] {
        if (releaseToggle_.getToggleState()) {
            releaseToggle_.setToggleState(false, juce::dontSendNotification);
            askToReleasePlayback();
        } else {
            controller_.setHardwarePlaybackReleased(false);
        }
        refreshControls();
    };
    playButton_.onClick = [this] { controller_.play(); refreshControls(); };
    stopButton_.onClick = [this] { controller_.stop(); refreshControls(); };
    savePatternButton_.onClick = [this] { savePattern(); };
    savePatternAsButton_.onClick = [this] { choosePatternSaveAs(); };
    loadPatternButton_.onClick = [this] { choosePatternLoad(); };
    patternSlot_.onChange = [this] { refreshControls(); };
    exportButton_.onClick = [this] { chooseExport(); };
    importButton_.onClick = [this] { chooseImport(); };
    reloadButton_.onClick = [this] { recreateView(); };
    recordingButton_.onClick = [this] { askToStartRecordingTest(); };
    stepGuideButton_.onClick = [this] { chooseStepGuide(); };
    exportPrmButton_.onClick = [this] { choosePrmExport(); };
    importPrmButton_.onClick = [this] { choosePrmImport(); };
    directTransferButton_.onClick = [this] {
        if (controller_.directTransferConfirmationPending()) askToConfirmDirectTransfer();
        else controller_.prepareDirectTransfer(transferSource_.getSelectedId() == 2 ? "B" : "A", transferTarget_.getSelectedId());
        refreshControls();
    };
    probeReadButton_.onClick = [this] { controller_.requestPitchProbeRead(); refreshControls(); };
    probeWriteButton_.onClick = [this] { askToConfirmPitchProbe(); };
    patternSlot_.setTooltip(u8("Ziel für Pattern Save/Save As/Load; unabhängig von Wiedergabequelle, KEEP und Hardware-Transfer"));
    savePatternAsButton_.setTooltip(u8("Speichert nur das gewählte Pattern A/B vollständig als neue .tb3pattern-Datei; kein Sound-Preset und kein MIDI-Zugriff"));
    loadPatternButton_.setTooltip(u8("Lädt eine benannte .tb3pattern-Datei nach A/B; ersetzt einen belegten Arbeitsbereich erst nach Bestätigung"));
    transferSource_.setTooltip(u8("Quelle für Anleitung, PRM-Export und SysEx bzw. Ziel für PRM-Import; unabhängig von der Wiedergabequelle"));
    transferTarget_.setTooltip(u8("Zielslot für Anleitung, PRM-Export und SysEx; für SysEx muss er auch aktuell an der TB-3 ausgewählt sein"));
    stepGuideButton_.setTooltip(u8("Speichert nur STEP-GUIDE.md direkt aus A/B; kein Backup, kein PRM-Export und kein MIDI-Zugriff"));
    exportPrmButton_.setTooltip(u8("PRM und Manifest aus A/B; erfordert ein vollständiges, geprüftes 64-Pattern-Backup"));
    directTransferButton_.setTooltip(u8("Erst fünf RQ1-Reads, dann nach separater Bestätigung fünf DT1 mit 196 Bytes und Live-Rücklesung"));
    probeReadButton_.setTooltip(u8("Nur lesen: fünf RQ1 auf dem aktuell gewählten Slot 34, kein DT1"));
    probeWriteButton_.setTooltip(u8("Nach gelesener Baseline: separat bestätigter einzelner Pitch-DT1 auf Step 1 und Live-Rücklesung"));
    recordingButton_.setTooltip(u8("Gezielter Hardwaretest nur für Slot 34 (Bank 5, Platz 2) nach manueller Aufnahmebereitschaft"));
    reloadButton_.setTooltip(u8("Zerst\xC3\xB6rt die Ansicht und baut sie neu auf; das Pattern liegt im Editor und bleibt erhalten"));
    status_.setColour(juce::Label::textColourId, juce::Colour(mutedColour));
    status_.setMinimumHorizontalScale(0.8f);
    unavailable_.setJustificationType(juce::Justification::centred);
    unavailable_.setColour(juce::Label::textColourId, juce::Colour(textColour));

    controller_.setStatusFunction([this](const tb3::patternlab::Controller::Status& s) {
        status_.setColour(juce::Label::textColourId, juce::Colour(s.error ? errorColour : okColour));
        setStatusText(s.text);
        status_.setTooltip(s.text);
    });
    controller_.setPostFunction([](std::function<void()> f) { juce::MessageManager::callAsync(std::move(f)); });
    if (const auto& s = controller_.lastStatus(); s.text.isNotEmpty()) {
        status_.setColour(juce::Label::textColourId, juce::Colour(s.error ? errorColour : okColour));
        status_.setText(s.text, juce::dontSendNotification);
    } else {
        status_.setText(controller_.diagnosticsMode()
                            ? u8("Software-Pattern-Editor \xC2\xB7 SysEx nur nach Read und separater Bestätigung \xC2\xB7 Hardware-Playback gesperrt")
                            : u8("Pattern Lab bereit"),
                        juce::dontSendNotification);
    }

    if (!webViewCompiledIn())
        unavailableReason_ = u8("Pattern Lab ohne WebView2 nicht verfügbar; übriger Editor bleibt nutzbar.");
    else if (!bundleDirectory().getChildFile("index.html").existsAsFile())
        unavailableReason_ = u8("Pattern-Lab-Bundle fehlt neben der .exe (PatternLab/index.html). Der Editor bleibt voll benutzbar.");
    unavailable_.setText(unavailableReason_, juce::dontSendNotification);
    refreshControls();
    startTimer(20);
}

PatternLabComponent::~PatternLabComponent() { shutdown(); }

void PatternLabComponent::shutdown() {
    if (shutDown_) return;
    shutDown_ = true;
    stopTimer();
    chooser_.reset();
    destroyView();
    controller_.setStatusFunction({});
    controller_.setPostFunction({});
}

bool PatternLabComponent::browserActive() const { return browser_ != nullptr; }

void PatternLabComponent::createView() {
#if TB3_PATTERN_LAB_WEBVIEW
    if (browser_ || shutDown_ || unavailableReason_.isNotEmpty()) return;
    if (juce::SystemStats::getEnvironmentVariable("TB3EDITOR_PATTERNLAB_FORCE_NO_WEBVIEW", {}) == "1") {
        // Test path for "runtime missing" on a machine that has the runtime.
        unavailableReason_ = u8("WebView2-Runtime nicht verf\xC3\xBCgbar (erzwungen). Pattern Lab braucht die Microsoft Edge WebView2 Runtime; der Editor bleibt voll benutzbar.");
        unavailable_.setText(unavailableReason_, juce::dontSendNotification);
        refreshControls();
        return;
    }
    auto token = std::make_shared<ViewToken>();
    const auto dataFolder = juce::File(juce::String(controller_.store().directory().wstring().c_str())).getChildFile("WebView2");
    auto options = juce::WebBrowserComponent::Options {}
        .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2 {}
                                    .withUserDataFolder(dataFolder)
                                    .withStatusBarDisabled()
                                    .withBackgroundColour(juce::Colour(0xff111313)))
        .withNativeIntegrationEnabled()
        .withNativeFunction("aplBridge", [this, token](const juce::Array<juce::var>& args,
                                                      juce::WebBrowserComponent::NativeFunctionCompletion completion) {
            const auto text = args.isEmpty() ? juce::String() : args[0].toString();
            controller_.receiveFromView(token->viewId, text, [completion](const juce::String& response) { completion(response); });
        })
        .withResourceProvider([](const juce::String& url) -> std::optional<juce::WebBrowserComponent::Resource> {
            auto relative = url == "/" ? juce::String("index.html") : url.fromFirstOccurrenceOf("/", false, false);
            relative = relative.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
            relative = juce::URL::removeEscapeChars(relative);
            if (relative.isEmpty()) relative = "index.html";
            if (relative.contains("..") || relative.containsChar(':') || relative.startsWithChar('\\')) return std::nullopt;
            const auto root = bundleDirectory();
            const auto file = root.getChildFile(relative);
            if (!file.isAChildOf(root) || !file.existsAsFile()) return std::nullopt;
            juce::MemoryBlock block;
            if (!file.loadFileAsData(block)) return std::nullopt;
            std::vector<std::byte> data(block.getSize());
            if (block.getSize() > 0) std::memcpy(data.data(), block.getData(), block.getSize());
            return juce::WebBrowserComponent::Resource {std::move(data), mimeFor(file.getFileExtension().trimCharactersAtStart("."))};
        });
    if (selfTestLog_ != juce::File())
        options = options.withUserScript(
            "(function(){window.__tb3MidiCalls=0;if(navigator.requestMIDIAccess){var o=navigator.requestMIDIAccess.bind(navigator);"
            "navigator.requestMIDIAccess=function(){window.__tb3MidiCalls++;return o.apply(null,arguments);};}})();");
    if (!juce::WebBrowserComponent::areOptionsSupported(options)) {
        unavailableReason_ = u8("WebView2-Runtime nicht verf\xC3\xBCgbar. Pattern Lab braucht die Microsoft Edge WebView2 Runtime; der Editor bleibt voll benutzbar.");
        unavailable_.setText(unavailableReason_, juce::dontSendNotification);
        refreshControls();
        return;
    }
    token->viewId = controller_.attachView([this, weak = std::weak_ptr<ViewToken>(token)](const juce::String& message) {
        const auto t = weak.lock();
        if (!t || !t->browser || !isShowing()) return false;
        static_cast<juce::WebBrowserComponent*>(t->browser)->emitEventIfBrowserIsVisible("aplBridge", message);
        return true;
    });
    auto browser = std::make_unique<LabBrowser>(options, token, [weak = std::weak_ptr<ViewToken>(token)](const juce::String& url) {
        if (const auto t = weak.lock()) {
            ++t->blockedNavigations;
            t->lastBlocked = url;
        }
    });
    token->browser = browser.get();
    token_ = token;
    addAndMakeVisible(*browser);
    browser->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    browser_ = std::move(browser);
    resized();
#endif
}

void PatternLabComponent::destroyView() {
    if (token_) {
        controller_.detachView(token_->viewId); // drops the old view's completions uncalled
        token_->browser = nullptr;
    }
    if (browser_) {
        removeChildComponent(browser_.get());
        browser_.reset();
    }
    token_.reset();
}

void PatternLabComponent::recreateView() {
    if (!webViewCompiledIn() || shutDown_) return;
    destroyView();
    createView();
    controller_.setViewVisible(isShowing());
}

void PatternLabComponent::visibilityChanged() { updateShowing(); }

void PatternLabComponent::updateShowing() {
    // Also polled from the timer: a parent becoming visible or minimised does not call visibilityChanged.
    const bool showing = isShowing();
    if (showing == lastShowing_) return;
    lastShowing_ = showing;
    if (showing && !everShown_) {
        everShown_ = true;
        createView(); // lazily: no WebView process until the tab is opened
    }
    controller_.setViewVisible(showing); // E3: playback continues while hidden
    refreshControls();
}

void PatternLabComponent::askToReleasePlayback() {
    auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("Hardware-Playback freigeben?"),
        u8("Die Wiedergabe sendet MIDI an die TB-3, nur wenn die TB-3-Identity best\xC3\xA4tigt ist. "
           "Beim internen TB-3-Sequencer werden Start und MIDI Clock gesendet; daf\xC3\xBCr muss die TB-3 auf AUTO stehen.\n\n"
           "Die Freigabe gilt nur f\xC3\xBCr diese Sitzung."),
        u8("Freigeben"), u8("Abbrechen"), this);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<PatternLabComponent>(this)](int result) {
        if (safe == nullptr || result != 1) return;
        safe->controller_.setHardwarePlaybackReleased(true);
        safe->refreshControls();
    });
}

void PatternLabComponent::askToStartRecordingTest() {
    auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("MIDI-Aufnahme auf Slot 34 starten?"),
        u8("Nur für TB-3 Firmware 1.10 und den freigegebenen Testslot 34 (Bank 5, Platz 2).\n\n"
           "Vorher am Gerät: Slot 34 wählen, Pattern Lock OFF, Sequencer stoppen und [REALTIME REC] "
           "drücken, sodass die Aufnahmebereitschaft blinkt. Der aktuelle Inhalt von Slot 34 wird überschrieben. "
           "Kein Backup-/Restore-Modus.\n\n"
           "Der Editor sendet nach Bestätigung FA, MIDI Clock, CC102/103 und genau einen 8-Step-Durchlauf "
           "ohne Vorzähler. Das Pattern muss vorher vollständig geleert sein. Anschließend [REALTIME REC] am Gerät beenden."),
        u8("Slot 34 ist bereit – Test starten"), u8("Abbrechen"), this);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<PatternLabComponent>(this)](int result) {
        if (safe == nullptr || result != 1) return;
        safe->controller_.startRecordingTest();
        safe->refreshControls();
    });
}

void PatternLabComponent::askToConfirmDirectTransfer() {
    const auto source = transferSource_.getSelectedId() == 2 ? juce::String("B") : juce::String("A");
    const int slot = transferTarget_.getSelectedId();
    const auto text = u8("Quelle ") + source + u8(" auf Slot ") + juce::String(slot)
        + u8(" (Bank ") + juce::String((slot - 1) / 8 + 1) + u8(", Platz ") + juce::String((slot - 1) % 8 + 1)
        + u8(") schreiben?\n\nDieser Slot muss aktuell an der TB-3 ausgewählt sein und darf bis zum Ende nicht gewechselt werden. "
             "Der aktuelle Puffer wurde bereits gelesen. Jetzt werden fünf DT1-Blöcke mit insgesamt 196 Bytes gesendet und "
             "anschließend live zurückgelesen. Pattern Lock OFF und Sequencer STOP sind erforderlich.\n\n"
             "Eine erfolgreiche Rücklesung ist noch kein Persistenznachweis.\n\n"
             "Danach an der TB-3 bei STOP [REALTIME REC] genau einmal drücken: ON, PLAY/STOP blinkt, Display rEC. "
             "Keine Noten, kein START/STOP und kein zweiter Druck. Direkt aus rEC regulär kaltstarten, danach anderen Slot "
             "und erneut den Zielslot wählen. Kein PRM-Restore und keine automatische Wiederholung.");
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("Direkten SysEx-Pattern-Transfer freigeben?"), text,
        u8("Fünf DT1 auf diesen Slot schreiben"), u8("Abbrechen"), this);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<PatternLabComponent>(this)](int result) {
        if (safe == nullptr) return;
        safe->controller_.confirmDirectTransfer(result == 1);
        safe->refreshControls();
    });
}

void PatternLabComponent::askToConfirmPitchProbe() {
    if (!controller_.pitchProbeConfirmationPending()) return;
    const int baseline = controller_.pitchProbeBaseline();
    const int target = controller_.pitchProbeTarget();
    const auto text = u8("Nur Slot 34 (Bank 5, Platz 2), Step 1, Pitch.\n\nGelesene Baseline: ")
        + juce::String(baseline) + u8("\nGenau ein DT1 mit Zielwert: ") + juce::String(target)
        + u8("\n\nDer Slot muss aktuell an der TB-3 ausgewählt sein; Pattern Lock OFF, Sequencer STOP. "
             "Nach dem DT1 folgen fünf RQ1 zur Live-Rücklesung. Kein weiterer Write, kein PRM-Restore, keine automatische Wiederholung.\n\n"
             "Persistenz wird erst nach regulärem Kaltstart und erneutem RQ1/Backup geprüft.");
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("Genau einen Pitch-DT1 auf Slot 34 freigeben?"), text,
        u8("Einen DT1 senden"), u8("Abbrechen"), this);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<PatternLabComponent>(this)](int result) {
        if (safe == nullptr) return;
        safe->controller_.confirmPitchProbeWrite(result == 1);
        safe->refreshControls();
    });
}

juce::String PatternLabComponent::selectedPatternSlot() const {
    return patternSlot_.getSelectedId() == 2 ? "B" : "A";
}

void PatternLabComponent::savePattern() {
    const auto slot = selectedPatternSlot();
    const auto path = controller_.namedPatternPath(slot);
    if (path.empty()) {
        choosePatternSaveAs();
        return;
    }
    const auto target = juce::File(juce::String(path.wstring().c_str()));
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("Pattern Save: Datei ersetzen?"),
        u8("Save ersetzt die bestehende Pattern-Datei mit dem aktuellen Inhalt von ") + slot + ":\n"
            + target.getFullPathName()
            + u8("\n\nSave As erstellt stattdessen eine andere Datei. Kein Sound-Preset, keine Recovery-Datei und kein MIDI-/SysEx-Zugriff."),
        u8("Ersetzen"), u8("Abbrechen"), this);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<PatternLabComponent>(this), slot, path](int result) {
        if (safe == nullptr || result != 1) return;
        safe->controller_.saveNamedPattern(slot, path, true);
        safe->refreshControls();
    });
}

void PatternLabComponent::choosePatternSaveAs() {
    const auto slot = selectedPatternSlot();
    const auto associated = controller_.namedPatternPath(slot);
    const auto initial = associated.empty()
        ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Pattern-" + slot + ".tb3pattern")
        : juce::File(juce::String(associated.wstring().c_str()));
    chooser_ = std::make_unique<juce::FileChooser>(u8("Pattern ") + slot + u8(" unter neuem Namen speichern"), initial, "*.tb3pattern");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this), slot](const juce::FileChooser& chooser) {
        if (safe == nullptr || chooser.getResult() == juce::File()) return;
        safe->completePatternSaveAs(slot, chooser.getResult());
    });
}

void PatternLabComponent::completePatternSaveAs(const juce::String& slot, juce::File file) {
    if (!file.hasFileExtension(".tb3pattern")) file = file.withFileExtension(".tb3pattern");
    const auto path = std::filesystem::path(file.getFullPathName().toWideCharPointer());
    if (!file.existsAsFile()) {
        controller_.saveNamedPattern(slot, path, false);
        refreshControls();
        return;
    }
    const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
        juce::MessageBoxIconType::WarningIcon, u8("Pattern Save As: Datei ersetzen?"),
        u8("Save As ersetzt nach Bestätigung genau diese endgültige Datei mit dem aktuellen Inhalt von ") + slot + ":\n"
            + file.getFullPathName() + u8("\n\nAbbrechen verändert keine Datei."),
        u8("Ersetzen"), u8("Abbrechen"), this);
    auto callback = [safe = juce::Component::SafePointer<PatternLabComponent>(this), slot, path](int result) {
        if (safe == nullptr || result != 1) return;
        safe->controller_.saveNamedPattern(slot, path, true);
        safe->refreshControls();
    };
    if (showAlert_) showAlert_(options, std::move(callback));
    else juce::AlertWindow::showAsync(options, std::move(callback));
}

void PatternLabComponent::choosePatternLoad() {
    const auto slot = selectedPatternSlot();
    chooser_ = std::make_unique<juce::FileChooser>(u8("Benanntes Pattern nach ") + slot + " laden",
                                                   juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.tb3pattern");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this), slot](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        const auto file = chooser.getResult();
        if (file == juce::File()) return;
        const auto path = std::filesystem::path(file.getFullPathName().toWideCharPointer());
        const bool occupied = slot == "A" ? safe->controller_.hasPattern() : safe->controller_.hasCandidate();
        if (!occupied) {
            safe->controller_.loadNamedPattern(path, slot, true);
            safe->refreshControls();
            return;
        }
        const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
            juce::MessageBoxIconType::WarningIcon, u8("Pattern Load: Arbeitsbereich ersetzen?"),
            u8("Load ersetzt den aktuellen Arbeitsbereich ") + slot + u8(" durch \"") + file.getFileName()
                + u8("\".\n\nDas jeweils andere Pattern, die Wiedergabequelle und der KEEP-Kontext bleiben unverändert. "
                     "Die geladene Datei selbst und Sound-Presets werden nicht verändert; es wird kein MIDI/SysEx gesendet."),
            u8("Nach ") + slot + u8(" laden"), u8("Abbrechen"), safe);
        juce::AlertWindow::showAsync(options, [safe, path, slot](int result) {
            if (safe == nullptr) return;
            safe->controller_.loadNamedPattern(path, slot, result == 1);
            safe->refreshControls();
        });
    });
}

void PatternLabComponent::chooseStepGuide() {
    const auto source = transferSource_.getSelectedId() == 2 ? juce::String("B") : juce::String("A");
    const int slot = transferTarget_.getSelectedId();
    chooser_ = std::make_unique<juce::FileChooser>(u8("Step-Anleitung direkt aus Quelle ") + source + u8(" speichern"),
                                                   juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("STEP-GUIDE.md"),
                                                   "*.md");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this), source, slot](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        auto output = chooser.getResult();
        if (output == juce::File()) return;
        if (!output.hasFileExtension(".md")) output = output.withFileExtension(".md");
        try {
            safe->controller_.exportStepGuide(source, slot,
                std::filesystem::path(output.getFullPathName().toWideCharPointer()));
        } catch (...) {
        }
    });
}

void PatternLabComponent::choosePrmExport() {
    const auto source = transferSource_.getSelectedId() == 2 ? juce::String("B") : juce::String("A");
    const int slot = transferTarget_.getSelectedId();
    chooser_ = std::make_unique<juce::FileChooser>(u8("Vollständiges 64-Datei-Backup für PRM-Export wählen"),
                                                   juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this), source, slot](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        const auto backup = chooser.getResult();
        if (backup == juce::File()) return;
        safe->chooser_ = std::make_unique<juce::FileChooser>(u8("Neuen, leeren Ordner für PRM-Export wählen"), backup);
        safe->chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                    [safe, source, slot, backup](const juce::FileChooser& outputChooser) {
            if (safe == nullptr) return;
            const auto output = outputChooser.getResult();
            if (output == juce::File()) return;
            try {
                safe->controller_.exportPrm(source, slot,
                    std::filesystem::path(backup.getFullPathName().toWideCharPointer()),
                    std::filesystem::path(output.getFullPathName().toWideCharPointer()));
            } catch (...) {
            }
        });
    });
}

void PatternLabComponent::choosePrmImport() {
    chooser_ = std::make_unique<juce::FileChooser>(u8("PRM-Datei zum Einlesen wählen"),
                                                   juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.PRM");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this)](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        const auto file = chooser.getResult();
        if (file == juce::File()) return;
        tb3::pattern::PatternData preview;
        try {
            preview = safe->controller_.previewPrmImport(std::filesystem::path(file.getFullPathName().toWideCharPointer()));
        } catch (...) {
            return;
        }
        const auto target = safe->transferSource_.getSelectedId() == 2 ? juce::String("B") : juce::String("A");
        const auto table = juce::String(tb3::pattern::stepTable(preview));
        const auto options = juce::MessageBoxOptions::makeOptionsOkCancel(
            juce::MessageBoxIconType::QuestionIcon, u8("PRM-Vorschau"),
            u8("Diese Schrittfolge nach ") + target + u8(" importieren?\nGegenpattern und Wiedergabequelle bleiben erhalten.\n\n") + table,
            u8("Nach ") + target + u8(" importieren"), u8("Abbrechen"), safe);
        juce::AlertWindow::showAsync(options, [safe, file, target](int result) {
            if (safe != nullptr) safe->controller_.importPrm(std::filesystem::path(file.getFullPathName().toWideCharPointer()), target, result == 1);
        });
    });
}

void PatternLabComponent::chooseExport() {
    chooser_ = std::make_unique<juce::FileChooser>(u8("SMF exportieren"), juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mid");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this)](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        auto file = chooser.getResult();
        if (file == juce::File()) return;
        if (!file.hasFileExtension(".mid;.midi")) file = file.withFileExtension(".mid");
        safe->controller_.exportSmf(file);
    });
}

void PatternLabComponent::chooseImport() {
    chooser_ = std::make_unique<juce::FileChooser>(u8("SMF importieren"), juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mid;*.midi");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<PatternLabComponent>(this)](const juce::FileChooser& chooser) {
        if (safe == nullptr) return;
        const auto file = chooser.getResult();
        if (file != juce::File()) safe->controller_.importSmf(file);
    });
}

void PatternLabComponent::refreshControls() {
    const bool playing = controller_.playing();
    const bool released = controller_.player().hardwarePlaybackReleased();
    const bool ready = controller_.viewReady();
    const bool connected = controller_.identityConfirmed();
    const auto transferState = controller_.patternTransferStatus().state;
    const bool transferActive = transferState == tb3::engine::PatternTransferState::Reading
        || transferState == tb3::engine::PatternTransferState::Writing
        || transferState == tb3::engine::PatternTransferState::Verifying;
    const bool directConfirmation = controller_.directTransferConfirmationPending();
    const bool probeConfirmation = controller_.pitchProbeConfirmationPending();
    const bool releasedForMode = released || !controller_.diagnosticsMode();
    releaseToggle_.setToggleState(released, juce::dontSendNotification);
    releaseToggle_.setColour(juce::ToggleButton::textColourId, juce::Colour(released ? lockColour : textColour));
    const bool available = controller_.playbackSource() == "TB3" || (controller_.playbackSource() == "A" ? controller_.hasPattern() : controller_.hasCandidate());
    playButton_.setEnabled(releasedForMode && connected && available && !playing && !transferActive);
    playButton_.setTooltip(!available ? u8("Gew\xC3\xA4hlte Quelle hat kein Pattern")
                           : !connected ? u8("Keine best\xC3\xA4tigte TB-3-Verbindung")
                           : !releasedForMode ? u8("Gesperrt: erst Hardware-Playback freigeben")
                           : u8("Pattern wiedergeben"));
    stopButton_.setEnabled(playing);
    const auto fileSlot = selectedPatternSlot();
    const bool filePatternAvailable = fileSlot == "A" ? controller_.hasPattern() : controller_.hasCandidate();
    savePatternButton_.setEnabled(filePatternAvailable);
    savePatternAsButton_.setEnabled(filePatternAvailable);
    loadPatternButton_.setEnabled(true);
    const auto namedPath = controller_.namedPatternPath(fileSlot);
    savePatternButton_.setTooltip(namedPath.empty()
        ? u8("Noch keine Datei zugeordnet: öffnet Pattern Save As; unabhängig von Wiedergabe und KEEP")
        : u8("Ersetzt nach Bestätigung nur ") + juce::String(namedPath.wstring().c_str()) + u8(" aus Pattern ") + fileSlot);
    exportButton_.setEnabled(ready && controller_.hasPattern());
    importButton_.setEnabled(ready);
    reloadButton_.setEnabled(controller_.diagnosticsMode() && webViewCompiledIn() && unavailableReason_.isEmpty());
    recordingButton_.setEnabled(controller_.diagnosticsMode() && connected && released && !playing && !transferActive);
    const bool transferAvailable = transferSource_.getSelectedId() == 1 ? controller_.hasPattern() : controller_.hasCandidate();
    stepGuideButton_.setEnabled(transferAvailable);
    exportPrmButton_.setEnabled(transferAvailable);
    importPrmButton_.setEnabled(true);
    directTransferButton_.setEnabled(connected && transferAvailable && !playing
                                     && ((!transferActive && !probeConfirmation) || directConfirmation));
    directTransferButton_.setButtonText(directConfirmation ? u8("DT1-Schreiben bestätigen\xE2\x80\xA6")
                                                           : u8("Aktuellen Slot lesen\xE2\x80\xA6"));
    probeReadButton_.setEnabled(controller_.diagnosticsMode() && connected && !playing && !transferActive && !directConfirmation);
    probeWriteButton_.setEnabled(probeConfirmation);
    transferSource_.setEnabled(!transferActive && !directConfirmation && !probeConfirmation);
    transferTarget_.setEnabled(!transferActive && !directConfirmation && !probeConfirmation);
    unavailable_.setVisible(unavailableReason_.isNotEmpty());
}

void PatternLabComponent::timerCallback() {
    // Owner thread: bridge timeouts and software-pattern playback; hardware clock has its own thread.
    controller_.tick();
    const bool playing = controller_.playing();
    const int wanted = playing ? 2 : 20;
    if (getTimerInterval() != wanted) startTimer(wanted);
    updateShowing();
    if (++refreshCounter_ >= (playing ? 50 : 5)) {
        refreshCounter_ = 0;
        refreshControls();
    }
    if (selfTestStep_ >= 0) selfTestStep();
}

void PatternLabComponent::paint(juce::Graphics& graphics) {
    graphics.fillAll(juce::Colour(0xff111313));
    graphics.setColour(juce::Colour(0xff2a2f2e));
    graphics.drawHorizontalLine(39, 0.0f, static_cast<float>(getWidth()));
}

void PatternLabComponent::resized() {
    // G2 6.2: the bar wraps onto further rows instead of cutting labels or dropping
    // buttons (the narrow bar hid SMF export/import and reload), and the status text
    // has its own row(s) below it instead of whatever was left of the bar.
    struct Item { juce::Component* component; int width; };
    const std::array<Item, 19> items {{{&playButton_, 60}, {&stopButton_, 60}, {&releaseToggle_, 216},
                                       {&patternSlot_, 52}, {&savePatternButton_, 116}, {&savePatternAsButton_, 142}, {&loadPatternButton_, 122},
                                       {&exportButton_, 150}, {&importButton_, 150}, {&reloadButton_, 160},
                                       {&recordingButton_, 190}, {&transferSource_, 52}, {&transferTarget_, 170},
                                       {&stepGuideButton_, 160}, {&exportPrmButton_, 160}, {&importPrmButton_, 160}, {&directTransferButton_, 190},
                                       {&probeReadButton_, 120}, {&probeWriteButton_, 120}}};
    constexpr int margin = 4;
    constexpr int rowHeight = 32;
    int x = margin, y = margin;
    for (const auto& item : items) {
        if (!item.component->isVisible()) {
            item.component->setBounds({});
            continue;
        }
        if (x > margin && x + item.width > getWidth() - margin) { x = margin; y += rowHeight; }
        item.component->setBounds(juce::Rectangle<int>(x, y, item.width, rowHeight).reduced(2, 2));
        x += item.width;
    }
    y += rowHeight;
    const auto font = status_.getFont();
    const int statusWidth = std::max(60, getWidth() - 2 * margin);
    const float room = 0.8f * static_cast<float>(statusWidth - 10); // label border 5 + 5
    const int lines = juce::jlimit(1, 6, static_cast<int>(std::ceil(
        juce::GlyphArrangement::getStringWidth(font, status_.getText()) / room)));
    const int statusHeight = lines * static_cast<int>(std::ceil(font.getHeight())) + 8;
    statusLines_ = lines;
    status_.setBounds(margin, y, statusWidth, statusHeight);
    auto area = getLocalBounds().withTrimmedTop(y + statusHeight + 2);
    if (browser_) browser_->setBounds(area);
    unavailable_.setBounds(area.reduced(20));
}

// The status row grows with its text; lay out again only when the line count changes.
void PatternLabComponent::setStatusText(const juce::String& text) {
    status_.setText(text, juce::dontSendNotification);
    const float room = 0.8f * static_cast<float>(std::max(60, getWidth() - 8) - 10);
    const int lines = juce::jlimit(1, 6, static_cast<int>(std::ceil(
        juce::GlyphArrangement::getStringWidth(status_.getFont(), text) / room)));
    if (lines != statusLines_ && getWidth() > 0) resized();
}

// ------------------------------------------------------------------ native self-test

void PatternLabComponent::startSelfTest(const juce::File& log) {
    selfTestLog_ = log;
    selfTestLog_.replaceWithText({});
    selfTestDir_ = log.getParentDirectory().getChildFile("selftest-files");
    selfTestDir_.createDirectory();
    selfTestStep_ = 0;
    selfTestWait_ = 0;
    selfTestLog("selftest/start build=" + juce::String(webViewCompiledIn() ? "webview" : "no-webview")
                    + " bundle=" + bundleDirectory().getFullPathName(), true);
}

void PatternLabComponent::selfTestLog(const juce::String& line, bool ok) {
    if (!ok) ++selfTestFailures_;
    const auto stamped = juce::Time::getCurrentTime().toISO8601(true) + " " + (ok ? "PASS " : "FAIL ") + line;
    selfTestLog_.appendText(stamped + "\n", false, false, "\n");
}

void PatternLabComponent::selfTestStep() {
#if TB3_PATTERN_LAB_WEBVIEW
    auto* browser = static_cast<juce::WebBrowserComponent*>(browser_.get());
    const auto finish = [this] {
        selfTestLog("selftest/end failures=" + juce::String(selfTestFailures_), selfTestFailures_ == 0);
        selfTestStep_ = -1;
        if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit();
    };
    const auto waitFor = [this, &finish](bool condition, int limitTicks, const juce::String& what) {
        if (condition) {
            selfTestWait_ = 0;
            return true;
        }
        if (++selfTestWait_ > limitTicks) {
            selfTestLog(what + " (timeout)", false);
            finish();
        }
        return false;
    };
    const auto evaluate = [this, browser](const juce::String& script, std::function<void(const juce::var&)> done) {
        if (browser == nullptr) return done({});
        browser->evaluateJavascript(script, [safe = juce::Component::SafePointer<PatternLabComponent>(this), done](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr) return;
            juce::var parsed;
            if (const auto* value = r.getResult()) juce::JSON::parse(value->toString(), parsed);
            done(parsed);
        });
    };
    bool& pending = selfTestPending_;
    if (pending) return;
    const auto checkPage = juce::String(
        "JSON.stringify({juce: typeof window.__JUCE__ !== 'undefined', app: !!document.querySelector('.app'),"
        " module: !!document.querySelector('script[type=module]'), css: getComputedStyle(document.body).backgroundColor,"
        " stylesheets: document.styleSheets.length, embeddedNote: !!document.querySelector('[data-embedded]'),"
        " portPicker: !!document.querySelector('select[title*=\"MIDI-Ausgang\"]'),"
        " transportButtons: document.querySelectorAll('.topbar button.big').length,"
        " midiButton: Array.from(document.querySelectorAll('button')).some(function(b){return b.textContent.indexOf('MIDI suchen')>=0;}),"
        " internSynth: Array.from(document.querySelectorAll('label')).some(function(l){return l.textContent.trim()==='intern';}),"
        " editors: document.querySelectorAll('[data-editor]').length,"
        " editableGates: document.querySelectorAll('[data-edit=gate]').length,"
        " reinterpretNowrap: !!document.querySelector('.zone-neuinterpretation') && getComputedStyle(document.querySelector('.zone-neuinterpretation')).whiteSpace === 'nowrap',"
        " horizontalOverflow: document.documentElement.scrollWidth > document.documentElement.clientWidth,"
        " midiCalls: window.__tb3MidiCalls, href: location.href, text: document.body.innerText.slice(0, 20000)})");
    switch (selfTestStep_) {
        case 0:
            if (unavailableReason_.isNotEmpty()) {
                selfTestLog("case2/fallback: " + unavailableReason_, true);
                finish();
                return;
            }
            if (!waitFor(controller_.viewReady(), 300, "case1/hello: page did not send hello")) return;
            selfTestLog("case1/hello: generator page started in WebView2 and completed hello (bridge v1)", true);
            ++selfTestHellos_;
            selfTestStep_ = 1;
            return;
        case 1:
            pending = true;
            evaluate(checkPage, [this](const juce::var& page) {
                selfTestPending_ = false;
                selfTestLog("case1/page: " + juce::JSON::toString(page, true).substring(0, 400), page.isObject());
                selfTestLog("case1/embedded: window.__JUCE__ present", static_cast<bool>(page["juce"]));
                selfTestLog("case1/app: Preact app rendered (.app), module script present", static_cast<bool>(page["app"]) && static_cast<bool>(page["module"]));
                selfTestLog("case1/css: stylesheet applied (body background " + page["css"].toString() + ")",
                            static_cast<int>(page["stylesheets"]) > 0 && page["css"].toString().isNotEmpty()
                                && page["css"].toString() != "rgba(0, 0, 0, 0)");
                selfTestLog("case1/notice: embedded notice visible", static_cast<bool>(page["embeddedNote"]));
                selfTestLog("case7/no-port-picker: no Web MIDI port picker, no 'MIDI suchen', no internal synth",
                            !static_cast<bool>(page["portPicker"]) && !static_cast<bool>(page["midiButton"]) && !static_cast<bool>(page["internSynth"]));
                selfTestLog("s2/native-transport-only: no duplicate Play/Stop button inside the WebView",
                            static_cast<int>(page["transportButtons"]) == 0);
                selfTestLog("case7/no-web-midi: requestMIDIAccess calls = " + page["midiCalls"].toString(), static_cast<int>(page["midiCalls"]) == 0);
                selfTestLog("case1/origin: " + page["href"].toString(), page["href"].toString().startsWith(juce::WebBrowserComponent::getResourceProviderRoot()));
                selfTestStep_ = 2;
            });
            return;
        case 2: {
            const auto smf = selfTestDir_.getChildFile("selftest-in.mid");
            const auto data = selfTestSmf();
            smf.replaceWithData(data.getData(), data.getSize());
            pending = true;
            controller_.importSmf(smf, [this](bool ok) {
                selfTestPending_ = false;
                selfTestLog("smf/import: native file -> page (importSMF) -> native store: " + controller_.lastStatus().text, ok && controller_.hasPattern());
                selfTestStep_ = 3;
            });
            return;
        }
        case 3:
            if (!waitFor(++selfTestWait_ > 10, 30, "wait")) return;
            pending = true;
            evaluate(checkPage, [this](const juce::var& page) {
                selfTestPending_ = false;
                const auto text = page["text"].toString();
                // The loss notes sit in a collapsed <details>; innerText shows its summary "Importannahmen (n)".
                selfTestLog("smf/import-shown: page shows the imported pattern and the loss-note panel",
                            text.contains("Geladen: selftest-in") && text.contains("Importannahmen ("));
                selfTestLog("u2/direct-editor: source A has directly editable gate cells and editor controls",
                            static_cast<int>(page["editors"]) == 1 && static_cast<int>(page["editableGates"]) > 0);
                selfTestLog("u2/layout: Neuinterpretation stays on one line; no horizontal page overflow",
                            static_cast<bool>(page["reinterpretNowrap"]) && !static_cast<bool>(page["horizontalOverflow"]));
                selfTestStep_ = 4;
            });
            return;
        case 4: {
            const auto out = selfTestDir_.getChildFile("selftest-out.mid");
            out.deleteFile();
            pending = true;
            controller_.exportSmf(out, [this, out](bool ok) {
                selfTestPending_ = false;
                juce::MemoryBlock written;
                out.loadFileAsData(written);
                selfTestLog("smf/export: page generator logic (exportSMF) -> native file " + juce::String(static_cast<int>(written.getSize())) + " bytes",
                            ok && written.getSize() > 14 && std::memcmp(written.getData(), "MThd", 4) == 0);
                selfTestStep_ = 5;
            });
            return;
        }
        case 5: {
            // B1: refused as a whole while any MIDI session exists (see Controller).
            (void)controller_.runSelfTestPlaybackCase([this](const juce::String& line, bool ok) { selfTestLog(line, ok); });
            setVisible(false);
            selfTestLog("e3/hide: tab hidden, controller sees it hidden", !controller_.viewVisible());
            setVisible(true);
            selfTestLog("e3/show: tab shown again", controller_.viewVisible());
            const auto before = controller_.bridge().droppedFromOldViews();
            recreateView();
            selfTestLog("lifecycle/recreate: WebView destroyed and rebuilt, listeners = " + juce::String(static_cast<int>(controller_.bridge().listenerCount())),
                        controller_.bridge().listenerCount() == 1 && controller_.bridge().droppedFromOldViews() >= before);
            selfTestStep_ = 6;
            return;
        }
        case 6:
            if (!waitFor(controller_.viewReady(), 300, "lifecycle/recreate: no hello from the new view")) return;
            ++selfTestHellos_;
            selfTestLog("lifecycle/recreate: new view completed hello (#" + juce::String(selfTestHellos_) + ")", true);
            selfTestStep_ = 7;
            return;
        case 7:
            if (!waitFor(++selfTestWait_ > 10, 30, "wait")) return;
            pending = true;
            evaluate(checkPage, [this](const juce::var& page) {
                selfTestPending_ = false;
                selfTestLog("lifecycle/state: new view pulled the native pattern (loadPattern)", page["text"].toString().contains("Geladen"));
                selfTestLog("lifecycle/listeners: one bridge listener after recreate", controller_.bridge().listenerCount() == 1);
                selfTestStep_ = 8;
            });
            return;
        case 8:
            if (browser) browser->goToURL("https://example.com/");
            selfTestStep_ = 9;
            return;
        case 9:
            if (!waitFor(token_ && token_->blockedNavigations > 0, 50, "case1/block: external navigation not blocked")) return;
            selfTestLog("case1/block: external navigation blocked -> " + token_->lastBlocked, true);
            selfTestStep_ = 10;
            return;
        case 10:
            if (!waitFor(++selfTestWait_ > 5, 10, "wait")) return;
            pending = true;
            evaluate("JSON.stringify({href: location.href})", [this](const juce::var& page) {
                selfTestPending_ = false;
                selfTestLog("case1/still-local: page stayed on the bundle (" + page["href"].toString() + ")",
                            page["href"].toString().startsWith(juce::WebBrowserComponent::getResourceProviderRoot()));
                selfTestStep_ = 11;
            });
            return;
        case 11:
            finish();
            return;
        default:
            return;
    }
#else
    selfTestLog("case2/fallback: " + unavailableReason_, unavailableReason_.isNotEmpty());
    selfTestLog("selftest/end failures=" + juce::String(selfTestFailures_), selfTestFailures_ == 0);
    selfTestStep_ = -1;
    if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit();
#endif
}
