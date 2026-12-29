#pragma once

// I1: the "Pattern Lab" tab of the real MainComponent. Native toolbar (play,
// stop, named A/B pattern files, SMF export/import and, in diagnostics mode, the explicit hardware
// playback switch and reload view) above the generator page in a WebView2 (offline bundle staged
// next to the .exe as PatternLab/, served by the resource provider only,
// external navigation blocked). Without WebView2 (runtime missing, or a build
// without TB3_PATTERN_LAB_WEBVIEW) the tab shows a clear message and the
// editor stays fully usable.

#include "PatternLabController.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>

#ifndef TB3_PATTERN_LAB_WEBVIEW
#define TB3_PATTERN_LAB_WEBVIEW 0
#endif

class PatternLabComponent final : public juce::Component, private juce::Timer {
    friend struct PatternLabProbe; // tests
public:
    explicit PatternLabComponent(tb3::patternlab::Controller& controller);
    ~PatternLabComponent() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;

    // Destroys and rebuilds the browser (G3 "WebView-Recreate"); no-op without WebView.
    void recreateView();
    // Regular shutdown: detach the view before the controller goes away.
    void shutdown();

    [[nodiscard]] static bool webViewCompiledIn();
    [[nodiscard]] bool browserActive() const;
    [[nodiscard]] const juce::String& unavailableReason() const { return unavailableReason_; }
    [[nodiscard]] static juce::File bundleDirectory();

    // Native evidence mode (TB3EDITOR_PATTERNLAB_SELFTEST=<log file>): runs the
    // embedded checks in the real WebView and quits the app (see I1 evidence).
    void startSelfTest(const juce::File& log);

private:
    struct ViewToken;
    void timerCallback() override;
    void createView();
    void destroyView();
    void refreshControls();
    void askToReleasePlayback();
    void askToStartRecordingTest();
    [[nodiscard]] juce::String selectedPatternSlot() const;
    void savePattern();
    void choosePatternSaveAs();
    void completePatternSaveAs(const juce::String& slot, juce::File file);
    void choosePatternLoad();
    void chooseExport();
    void chooseImport();
    void chooseStepGuide();
    void choosePrmExport();
    void choosePrmImport();
    void askToConfirmDirectTransfer();
    void askToConfirmPitchProbe();
    void selfTestStep();
    void selfTestLog(const juce::String& line, bool ok);
    void updateShowing();

    using AlertFunction = std::function<void(const juce::MessageBoxOptions&, std::function<void(int)>)>;
    tb3::patternlab::Controller& controller_;
    AlertFunction showAlert_;
    juce::TextButton playButton_ {"Play"};
    juce::TextButton stopButton_ {"Stop"};
    juce::ToggleButton releaseToggle_ {"Hardware-Playback freigeben"};
    juce::ComboBox patternSlot_;
    juce::TextButton savePatternButton_ {"Pattern Save"};
    juce::TextButton savePatternAsButton_ {juce::String::fromUTF8("Pattern Save As\xE2\x80\xA6")};
    juce::TextButton loadPatternButton_ {juce::String::fromUTF8("Pattern Load\xE2\x80\xA6")};
    juce::TextButton exportButton_;
    juce::TextButton importButton_;
    juce::TextButton reloadButton_ {"Ansicht neu laden"};
    juce::TextButton recordingButton_;
    juce::ComboBox transferSource_;
    juce::ComboBox transferTarget_;
    juce::TextButton stepGuideButton_;
    juce::TextButton exportPrmButton_;
    juce::TextButton importPrmButton_;
    juce::TextButton directTransferButton_;
    juce::TextButton probeReadButton_;
    juce::TextButton probeWriteButton_;
    juce::Label status_;
    int statusLines_ {1};
    void setStatusText(const juce::String& text);
    juce::Label unavailable_;
    juce::String unavailableReason_;
    std::unique_ptr<juce::Component> browser_;
    std::shared_ptr<ViewToken> token_;
    std::unique_ptr<juce::FileChooser> chooser_;
    bool everShown_ { false };
    bool shutDown_ { false };
    bool lastShowing_ { false };
    int refreshCounter_ { 0 };
    bool selfTestPending_ { false };

    // self-test state
    juce::File selfTestLog_;
    int selfTestStep_ { -1 };
    int selfTestWait_ { 0 };
    int selfTestFailures_ { 0 };
    int selfTestHellos_ { 0 };
    juce::File selfTestDir_;
};
