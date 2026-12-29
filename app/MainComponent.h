#pragma once

#include "ConnectionPolicy.h"
#include "ClockInputPort.h"
#include "ClockInputRecovery.h"
#include "JuceMidiTransport.h"
#include "ExtendedLayerPanel.h"
#include "MidiMonitorFeed.h"
#include "MidiPortSelection.h"
#include "PatternLabComponent.h"
#include "PatternLabController.h"
#include "PresetWorkflow.h"
#include "ReceiveFlow.h"
#include "SaveFlow.h"
#include "studio/core/StateStore.h"
#include "studio/diagnostics/Diagnostics.h"
#include "tb3/automation/HostParameterApi.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"

#include <juce_gui_extra/juce_gui_extra.h>

// AC04: a device-wins replacement blinks amber for 600 ms, then the conflict
// colour stays. Times are millisecond-counter values (injectable for tests).
class TrustLine final : public juce::Component, private juce::Timer {
public:
    static constexpr double blinkDurationMs = 600.0;
    static constexpr double blinkPhaseMs = 100.0;
    void setState(studio::core::Confidence confidence, bool conflict);
    void startBlink(double nowMs);
    [[nodiscard]] bool blinking(double nowMs) const;
    [[nodiscard]] juce::Colour displayedColour(double nowMs) const;
    void paint(juce::Graphics& graphics) override;
private:
    void timerCallback() override;
    studio::core::Confidence confidence_ { studio::core::Confidence::Unknown };
    bool conflict_ { false };
    double blinkStartMs_ { -1.0 };
};

// Remembers which conflict a trust line already blinked for (one blink per replacement).
struct ConflictBlink {
    studio::core::TimePoint seen {};
    void update(TrustLine& line, const studio::core::ParameterState& state, double nowMs);
};

class ParameterControl final : public juce::Component, public juce::SettableTooltipClient {
public:
    using SelectionCallback = std::function<void(const std::string&)>;
    // A1-D1: true only while the user has switched Live-Edit on. Without it a control
    // only selects; nothing is changed and nothing is written to the device.
    using EditGate = std::function<bool()>;
    ParameterControl(const tb3::protocol::ParameterDefinition& definition,
                     tb3::engine::Tb3Engine& engine,
                     tb3::automation::HostParameterApi& hostParameters,
                     studio::core::StateStore& state,
                     SelectionCallback selection,
                     EditGate editGate,
                     tb3::protocol::ControlType controlType = tb3::protocol::ControlType::Knob,
                     const tb3::protocol::ParameterDefinition* pairedSwitch = nullptr);
    void refresh(double nowMs);
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    // A1-D1: the wheel never changes a value; it scrolls the view the control sits in.
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    [[nodiscard]] const std::string& parameterId() const;
    [[nodiscard]] const std::string& pairedParameterId() const;
    [[nodiscard]] const std::string& displayedValue() const { return displayedValue_; }
    [[nodiscard]] bool valueVisible() const { return valueVisible_; }
    // A knob only writes once the pointer has moved this far (no write from a shaky click).
    static constexpr int dragThreshold = 4;
    [[nodiscard]] tb3::protocol::ControlType controlType() const { return controlType_; }
    [[nodiscard]] const TrustLine& trustLine() const { return trustLine_; }
    [[nodiscard]] const TrustLine& pairedTrustLine() const { return pairedTrustLine_; }
    [[nodiscard]] const std::string& displayName() const { return displayName_; }
    // G2 6.2/6.6: the name is drawn above the control on up to two lines and never
    // squeezed below nameMinimumScale. nameFits is the rule paint and the tests share.
    static constexpr float nameFontHeight = 12.0f;
    static constexpr int nameInset = 6;
    static constexpr float nameMinimumScale = 0.85f;
    [[nodiscard]] static bool nameFits(const std::string& name, int controlWidth);

private:
    void sendValue(int value);
    void paintKnob(juce::Graphics& graphics);
    void paintToggle(juce::Graphics& graphics);
    void paintSegments(juce::Graphics& graphics);
    void paintPairedSwitch(juce::Graphics& graphics);
    [[nodiscard]] bool pairedSwitchContains(juce::Point<int> point) const;
    [[nodiscard]] juce::Rectangle<int> segmentStrip() const;
    const tb3::protocol::ParameterDefinition& definition_;
    const tb3::protocol::ParameterDefinition* pairedSwitch_ { nullptr };
    tb3::protocol::ControlType controlType_;
    tb3::engine::Tb3Engine& engine_;
    tb3::automation::HostParameterApi& hostParameters_;
    studio::core::StateStore& state_;
    SelectionCallback selection_;
    EditGate editGate_;
    bool dragArmed_ { false };
    bool dragPastThreshold_ { false };
    TrustLine trustLine_;
    TrustLine pairedTrustLine_;
    std::optional<int> value_;
    std::optional<int> pairedValue_;
    studio::core::Confidence confidence_ { studio::core::Confidence::Unknown };
    studio::core::Confidence pairedConfidence_ { studio::core::Confidence::Unknown };
    bool conflict_ { false };
    bool pairedConflict_ { false };
    bool automationActive_ { false };
    std::string displayName_;
    std::string displayedValue_ { "\xE2\x80\x93" };
    bool valueVisible_ { true };
    int currentMin_ {};
    int currentMax_ {};
    bool usable_ { true };
    std::string lastRejection_;
    bool outsideReference_ { false };
    ConflictBlink blink_;
    ConflictBlink pairedBlink_;
    int dragStartY_ {};
    int dragLastY_ {};
    int dragValue_ {};
    double dragStepRemainder_ {};
};

class XYPad final : public juce::Component, public juce::SettableTooltipClient {
public:
    XYPad(tb3::engine::Tb3Engine& engine, studio::core::StateStore& state,
          ParameterControl::SelectionCallback selection, ParameterControl::EditGate editGate);
    void refresh(double nowMs);
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
private:
    void updateFromPoint(juce::Point<int> point);
    tb3::engine::Tb3Engine& engine_;
    studio::core::StateStore& state_;
    ParameterControl::SelectionCallback selection_;
    ParameterControl::EditGate editGate_;
    TrustLine xTrust_;
    TrustLine yTrust_;
    ConflictBlink xBlink_;
    ConflictBlink yBlink_;
    std::optional<int> x_;
    std::optional<int> y_;
};

class ParameterGrid final : public juce::Component {
public:
    ParameterGrid(tb3::protocol::PresentationSection section,
                  tb3::engine::Tb3Engine& engine,
                  tb3::automation::HostParameterApi& hostParameters,
                  studio::core::StateStore& state,
                  ParameterControl::SelectionCallback selection,
                  ParameterControl::EditGate editGate);
    void refresh(double nowMs);
    int layoutForWidth(int width);
    void resized() override;
    // Narrowest control the grid lays out (cell width minus the gap between controls).
    static constexpr int cellWidth = 116;
    static constexpr int cellGap = 8;
    static constexpr int minimumControlWidth = cellWidth - cellGap;
private:
    struct EffectGroup {
        std::string name;
        std::unique_ptr<juce::Label> heading;
    };
    [[nodiscard]] int layoutEffects(int width, bool applyBounds);
    void refreshEffectAssignment();
    tb3::engine::Tb3Engine& engine_;
    ParameterControl::EditGate editGate_;
    std::vector<std::unique_ptr<ParameterControl>> controls_;
    std::vector<std::string> controlGroups_;
    std::vector<EffectGroup> effectGroups_;
    std::unique_ptr<XYPad> xyPad_;
    juce::Label effectAssignmentLabel_;
    juce::Label effectAssignmentHint_;
    juce::TextButton effectAssignmentRead_ {"EFFECT-Ziel lesen"};
    juce::ComboBox effectAssignmentTargets_;
    juce::TextButton effectAssignmentApply_ {"Ziel zuweisen"};
    tb3::engine::EffectAssignment displayedEffectAssignment_;
    int columns_ { 1 };
    bool groupedEffects_ { false };
};

class MainComponent final : public juce::Component, private juce::Timer {
    friend struct MainComponentProbe; // tests/main_component_tests.cpp
    friend struct R1MainComponentProbe;
public:
    explicit MainComponent(bool diagnosticsMode = false);
    ~MainComponent() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    enum class View { Performance, Sound, Effects, Library, Device, PatternLab };
    enum class Layout { Full, Compact, Mini };

    static std::filesystem::path dataRoot();
    static std::filesystem::path libraryPath();
    static std::filesystem::path patternLabPath();
    void timerCallback() override;
    // One UI tick at the given clocks (timerCallback passes the real ones; tests inject them).
    void tickAt(std::chrono::steady_clock::time_point now, double nowMs);
    void showView(View view);
    void selectParameter(const std::string& id);
    // A1-D1: View (default at every start) or Live-Edit. Only Live-Edit changes values.
    void setLiveEdit(bool on);
    void refreshPorts();
    void connectOrDisconnect();
    [[nodiscard]] bool selectionMatchesSession() const;
    void mouseUp(const juce::MouseEvent& event) override;
    void refreshLibrary();
    void refreshLibraryComparison();
    void refreshTrash();
    void savePatch();
    void savePatchAs();
    void loadPatch();
    void duplicatePatch();
    void trashPatch();
    void restorePatch();
    void renamePatch();
    void saveMetadata();
    void clearPatchReference();
    void adoptPatchReference(const tb3::library::LibraryEntry& entry);
    // Unsaved = a dirty value or a received sound not yet stored (same rule as the dirty dot).
    [[nodiscard]] bool workingStateUnsaved() const;
    // Receive keeps everything the TB-3 itself changed; only local edits and an unsaved received sound are lost.
    [[nodiscard]] bool localChangesUnsaved() const;
    void logWorkflow(const std::string& text);
    [[nodiscard]] tb3::library::PatchMetadata metadataFromEditors() const;
    void showLibraryStatus(const juce::String& message, const juce::String& detail = {}, bool error = false);
    void restoreRecoveryAtStartup();
    void autosave();
    void sendPatch();
    // Starts the verified whole-patch transfer of `patch` (Send and the transfer step of Load).
    void transferPatch(const tb3::library::Patch& patch, const juce::String& label);
    void refreshSendFeedback();
    [[nodiscard]] static juce::String sendLockedTooltip();
    void receivePatch();
    void refreshReceiveStatus(bool connected);
    void startReadAll();
    void refreshReadAllStatus(bool connected);
    void exportDiagnostics();
    void showExportDialog(bool ok, const juce::File& folder, const juce::String& message);
    static void exportDialogAction(int choice, const juce::File& folder);
    bool writeSessionLogAutomatically();
    void refreshInspector();
    void refreshStatus();
    void refreshTransportControls();
    void applyClockSource();
    void openClockPort();
    // F-01: restores reception when the clock input's handle died (device re-enumerated by the OS).
    void superviseClockInput(const std::vector<studio::midi::MidiPort>& ports,
                             std::chrono::steady_clock::time_point now, double nowMs);
    // Clock source and port survive a restart; restoring never arms or starts anything.
    void saveClockSettings() const;
    void restoreClockSettings();
    void refreshClockStatus();
    void updateViewport();

    JuceMidiTransport transport_;
    studio::core::StateStore state_;
    studio::diagnostics::SessionLog log_;
    studio::diagnostics::CapabilityReport capabilities_;
    tb3::engine::Tb3Engine engine_;
    tb3::automation::HostParameterApi hostParameters_;
    tb3::library::PatchLibrary library_;
    // I1: native Pattern Lab instance (own folder, separate from the Library).
    tb3::patternlab::Controller patternLab_;
    // UX-007: input-only clock port, independent of the TB-3 connection.
    ClockInputPort clockPort_ {
        [this](std::span<const std::uint8_t> message, std::chrono::steady_clock::time_point at) { patternLab_.onClockInput(message, at); },
        [this] { patternLab_.externalClock().reset(); }};

    juce::Label logo_;
    juce::Label deviceChip_;
    juce::Label syncPill_;
    juce::TextEditor patchName_;
    juce::Label dirtyIndicator_;
    juce::TextButton saveButton_ {"Save"};
    juce::TextButton saveAsButton_ {"Save As"};
    juce::TextButton sendButton_ {"Send"};
    juce::TextButton receiveButton_ {"Receive"};
    juce::TextButton settingsButton_ {"Settings"};
    juce::TextButton liveEditButton_ {"Live-Edit"};

    juce::TextButton performanceButton_ {"Performance"};
    juce::TextButton soundButton_ {"Sound"};
    juce::TextButton effectsButton_ {"Effects"};
    juce::TextButton libraryButton_ {"Library"};
    juce::TextButton deviceButton_ {"Device"};
    juce::TextButton patternLabButton_ {"Pattern Lab"};
    juce::ComboBox playbackSource_;
    juce::TextButton stopButton_ {"Start"};
    juce::Label playbackStatus_;
    juce::TextButton panicButton_ {"Panic"};

    ParameterGrid performanceGrid_;
    ParameterGrid soundGrid_;
    ParameterGrid effectsGrid_;
    ParameterGrid extendedGrid_;
    // Sound owns the Extended safety panel and, while enabled, the Extended parameters.
    juce::Component soundPanel_;
    juce::Label extendedHeading_;
    juce::Viewport viewport_;

    juce::Component libraryPanel_;
    juce::Viewport libraryViewport_;
    juce::Component libraryContent_;
    juce::Label libraryTitle_;
    juce::TextEditor search_;
    juce::ComboBox patchList_;
    juce::Label completeness_;
    juce::Label libraryProblems_; // E1b/S3: unreadable patch files are named, not hidden
    juce::TextEditor selectedName_;
    juce::TextEditor tags_;
    juce::TextEditor category_;
    juce::TextEditor notes_;
    juce::ToggleButton favorite_ {"Favorite"};
    juce::ToggleButton favoritesOnly_ {"Favorites only"};
    juce::TextButton loadButton_ {"Load"};
    juce::TextButton renameButton_ {"Rename"};
    juce::TextButton duplicateButton_ {"Duplicate"};
    juce::TextButton trashButton_ {"Trash"};
    juce::TextButton restoreButton_ {"Restore"};
    juce::TextButton metadataButton_ {"Metadata"};
    juce::ComboBox trashList_;
    juce::TextEditor compareText_;

    juce::Component devicePanel_;
    juce::Viewport deviceViewport_; // AC13: the Device view scrolls instead of clipping at 720x480
    juce::Label connectionTitle_;
    juce::ComboBox inputPorts_;
    juce::ComboBox outputPorts_;
    juce::Label clockTitle_;
    juce::ComboBox clockSourceBox_;
    juce::ComboBox clockPorts_;
    juce::Label clockStatus_;
    juce::String clockNote_;
    bool clockPortChosenByUser_ { false };
    tb3::ui::ClockInputRecovery clockRecovery_;
    double clockSupervisedAtMs_ { -1.0e12 };
    juce::TextButton refreshPortsButton_ {"Refresh ports"};
    juce::TextButton connectButton_ {"Connect"};
    juce::ToggleButton autoReconnect_ {"Auto reconnect"};
    juce::ToggleButton expertMode_ {"Raw expert mode"};
    juce::Label timeoutLabel_;
    juce::Slider timeoutSlider_;
    juce::TextButton readButton_ {"Read all readable"};
    juce::TextButton exportButton_ {"Export diagnostics"};
    juce::Label readStatus_;
    juce::Label exportStatus_;
    juce::TextEditor capabilityText_;
    ExtendedLayerPanel extendedLayerPanel_;

    PatternLabComponent patternLabView_;

    juce::Component inspector_;
    juce::Label inspectorTitle_;
    juce::TextEditor inspectorText_;
    juce::TextButton resendButton_ {"Send my value again"};

    juce::TextEditor monitor_;
    juce::TextButton monitorToggle_ {"MIDI Monitor"};
    juce::ToggleButton testHost_ {"Test Host: Cutoff"};
    juce::Label reconnectSheet_;
    juce::Label transferStatus_;

    tb3::ui::MidiPortSelection inputSelection_ {true, "Input: "};
    tb3::ui::MidiPortSelection outputSelection_ {false, "Output: "};
    tb3::ui::MidiPortSelection clockSelection_ {true, "Clock-Eingang: "};
    std::vector<tb3::library::Patch> searchResults_;
    std::vector<tb3::library::LibraryEntry> searchEntries_;
    std::vector<tb3::library::TrashEntry> trashEntries_;
    std::optional<tb3::library::Patch> currentPatch_;
    std::optional<tb3::library::LibraryEntry> selectedEntry_;
    std::string selectedParameter_ {"cutoff"};
    const bool diagnosticsMode_;
    bool liveEdit_ {false};
    View view_ {View::Performance};
    Layout layout_ {Layout::Full};
    int navWidth_ {150};
    static constexpr int statusStripHeight = 26;
    bool monitorVisible_ {false};
    tb3::ui::MidiMonitorFeed monitorFeed_;
    bool inspectorVisible_ {true};
    bool everConnected_ {false};
    bool readAllActive_ {false};
    // G2 5.3: "read aborted" is shown until a later connection has read blocks again.
    bool readAbortShown_ {false};
    studio::core::TimePoint readAbortedAt_ {};
    tb3::ui::ReceiveFlow receiveFlow_;
    bool receiveFeedbackShown_ {false};
    std::vector<studio::core::ParameterId> lastSendUnreadable_;
    bool sendFeedbackLogged_ {false};
    bool sendVerifyAborted_ {false}; // H4: connection lost while sent blocks waited for read-back
    // UX-001: what the running transfer is ("Send" or "Load '<name>'") and, for Load, the preset
    // whose EFFECT target is reported with the result.
    juce::String transferLabel_;
    std::optional<tb3::library::Patch> loadTransferPatch_;
    studio::core::TimePoint readAllStartedAt_ {};
    int autosaveTicks_ {0};
    bool autosaveFailing_ {false};
    int diagnosticLogTicks_ {0};
    std::optional<std::uint64_t> lastAutomaticallyWrittenLogRevision_;
    // Library patch the current reference values came from (load or committed save).
    std::string referencePatchId_;
    std::string referencePatchName_;
    std::filesystem::path referencePatchPath_;
    std::string referencePatchDigest_;
    tb3::library::PatchMetadata workingMetadata_;
    // UX-001: a received device sound lives only in the editor until Save / Save As stores it.
    bool receivedUnsaved_ {false};
    std::function<bool(const juce::String&)> confirmReplace_;
    std::function<bool(const juce::String&)> confirmTrash_;
    std::function<bool(const juce::String&)> confirmRestoreKeepBoth_;
    std::function<bool(const juce::String&)> confirmDuplicateName_;     // UX-002
    std::function<bool(const juce::String&)> confirmReceiveReplaces_;   // UX-001
    std::function<bool(const juce::String&)> confirmLoadTransfer_;      // UX-001
    std::function<bool(const juce::String&)> confirmLoadReplaces_;      // UX-001: Load over unsaved changes
    std::function<void(bool, const juce::String&)> showReceiveResult_; // completion dialog (tests replace it)
    // Diagnostics export result: full folder path, copyable, with "open folder" (tests replace it).
    std::function<void(bool, const juce::File&, const juce::String&)> showExportResult_;
    tb3::ui::AutoReconnectPolicy reconnectPolicy_;
    bool sheetVisible_ {false};
    double testHostPhase_ {0.0};
    // R2 F12/AC13: without a TooltipWindow no tooltip (rejections, Mini sync dot) is ever shown.
    juce::TooltipWindow tooltipWindow_ {this, 600};
};

namespace tb3::app {
bool configureOfflineDataDirectory(const juce::StringArray& commandLineParameters, juce::String& error);
}
