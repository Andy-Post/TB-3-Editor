#pragma once

// I1: Pattern Lab controller (no WebView, no UI): owns the native pattern
// instances (PatternStore), answers the bridge protocol, plays software patterns
// through PatternPlayer and TB-3 transport through the same Tb3Engine owner,
// coordinates confirmed direct-pattern SysEx reads/writes and the diagnostics-only
// recording pass, and runs SMF import/export through the generator logic in the view.
// The UI (PatternLabComponent) only
// attaches/detaches the browser, reports visibility and picks files.

#include "HardwareMidiClock.h"
#include "PatternLabBridge.h"
#include "PatternStore.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/pattern/ExternalClock.h"
#include "tb3/pattern/PatternPlayer.h"
#include "tb3/pattern/StepTransfer.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace tb3::patternlab {

// Largest SMF the import accepts (base64 + envelope must stay below 256 KiB).
inline constexpr std::int64_t maxImportSmfBytes = 128 * 1024;

class Controller {
public:
    using Clock = std::chrono::steady_clock;
    struct Status {
        juce::String text;
        bool error { false };
    };
    using StatusFunction = std::function<void(const Status&)>;
    // Schedules work on the owner (message) thread after the current call returns.
    using PostFunction = std::function<void(std::function<void()>)>;

    Controller(engine::Tb3Engine& engine, studio::midi::IMidiTransport& clockTransport,
               std::filesystem::path storeDirectory, std::uint8_t channel, bool diagnosticsMode = true);
    ~Controller();
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    void setStatusFunction(StatusFunction function) { status_ = std::move(function); }
    // Without a post function the bridge queue is pumped synchronously after each receive.
    void setPostFunction(PostFunction function) { post_ = std::move(function); }

    // View lifecycle (WebView created / destroyed / recreated).
    std::uint64_t attachView(Bridge::Emitter emitter);
    void detachView(std::uint64_t viewId);
    void receiveFromView(std::uint64_t viewId, const juce::String& text, Bridge::Completion completion);
    // E3 (Andy, 24.11.2026): visibility only controls event delivery. Playback
    // continues across editor tabs and the native state is pushed on return.
    void setViewVisible(bool visible);
    [[nodiscard]] bool viewVisible() const { return visible_; }
    [[nodiscard]] bool viewReady() const { return viewReady_; }

    // Native actions (toolbar and tests). In normal mode each conscious Play grants
    // only that playback session; Stop/Panic revoke it. Diagnostics keeps the explicit switch.
    void play(Clock::time_point now = Clock::now());
    void togglePlay(Clock::time_point now = Clock::now()) { if (playing()) stop(); else play(now); }
    void startRecordingTest(Clock::time_point now = Clock::now());
    void stop(tb3::pattern::StopReason reason = tb3::pattern::StopReason::User);
    void setPlaybackSource(const juce::String& source);

    // UX-007 external MIDI Clock. Internal (default): unchanged behaviour. External: the A/B
    // software pattern follows F8/FA/FB/FC from a separate input port; the editor then sends no
    // clock of its own (the TB-3 transport source is refused, no HardwareMidiClock thread runs).
    // Play only ARMS: the pattern starts on the next external Start (or joins at the next loop
    // boundary of a running transport) and Stop/clock loss/disconnect never restart by themselves.
    enum class ClockSource { Internal, External };
    struct ExternalStatus {
        juce::String text;
        bool signal { false };
        bool running { false };
        bool following { false };
        double bpm { 0.0 };
    };
    // The TB-3 transport source relays the external FA/FB/FC/F8 to the TB-3 unchanged, so its
    // internal sequencer and the A/B patterns share one master. Never both at once.
    void setClockSource(ClockSource source);
    // Entry point of the clock input (MIDI thread): updates the clock state and relays.
    void onClockInput(std::span<const std::uint8_t> message, Clock::time_point now);
    [[nodiscard]] bool externalRelaying() const { return relaying_; }
    [[nodiscard]] ClockSource clockSource() const { return clockSource_; }
    // The MainComponent reports whether the dedicated clock input port is open.
    // tb3OwnPort: the input carries the TB-3's own clock; A/B may follow it, the relay may not.
    void setClockPortOpen(bool open, bool tb3OwnPort = false);
    [[nodiscard]] tb3::pattern::ExternalClock& externalClock() { return externalClock_; }
    [[nodiscard]] bool externalArmed() const { return armed_; }
    [[nodiscard]] bool externalFollowing() const { return following_; }
    [[nodiscard]] ExternalStatus externalStatus(Clock::time_point now = Clock::now()) const;
    void panic();
    void setHardwarePlaybackReleased(bool released);
    // G1 finding B1: the native self-test (TB3EDITOR_PATTERNLAB_SELFTEST) is the only code
    // that sets the release switch without the confirmation dialog. It may do so only while
    // the engine has no MIDI session at all. With any session (connecting, identity pending
    // or confirmed) the case is refused: the switch stays untouched, play() is not called,
    // nothing is sent, and the refusal is reported as a failed self-test line.
    using SelfTestLog = std::function<void(const juce::String& line, bool ok)>;
    bool runSelfTestPlaybackCase(const SelfTestLog& log);
    void exportSmf(const juce::File& target, std::function<void(bool)> done = {});
    void importSmf(const juce::File& source, std::function<void(bool)> done = {});
    // UX-006: local single-pattern files only. The explicit slot is independent of
    // playback/KEEP; overwrite and confirmed guard file and working-state replacement.
    bool saveNamedPattern(const juce::String& slot, const std::filesystem::path& target, bool overwrite);
    bool loadNamedPattern(const std::filesystem::path& source, const juce::String& target, bool confirmed);
    [[nodiscard]] std::filesystem::path namedPatternPath(const juce::String& slot) const;
    std::string exportStepGuide(const juce::String& source, int slot,
                                const std::filesystem::path& outputFile);
    tb3::pattern::StepTransferPackage exportPrm(const juce::String& source, int slot,
                                                const std::filesystem::path& backupDirectory,
                                                const std::filesystem::path& outputDirectory);
    tb3::pattern::PatternData previewPrmImport(const std::filesystem::path& source);
    bool importPrm(const std::filesystem::path& source, const juce::String& target, bool confirmed);
    bool prepareDirectTransfer(const juce::String& source, int slot);
    bool confirmDirectTransfer(bool confirmed);
    bool requestPitchProbeRead();
    bool confirmPitchProbeWrite(bool confirmed);
    [[nodiscard]] bool directTransferConfirmationPending() const;
    [[nodiscard]] bool pitchProbeConfirmationPending() const;
    [[nodiscard]] int pitchProbeBaseline() const;
    [[nodiscard]] int pitchProbeTarget() const;
    [[nodiscard]] const engine::PatternTransferStatus& patternTransferStatus() const { return engine_.patternTransferStatus(); }
    void tick(Clock::time_point now = Clock::now());

    [[nodiscard]] bool hasPattern() const { return !dto_.isVoid(); }
    [[nodiscard]] bool hasCandidate() const { return !candidateDto_.isVoid(); }
    [[nodiscard]] bool playing() const { return hardwarePlaying_ || player_.playing() || armed_; }
    [[nodiscard]] const juce::String& playbackSource() const { return playbackSource_; }
    [[nodiscard]] const juce::var& candidatePatternDto() const { return candidateDto_; }
    [[nodiscard]] bool diagnosticsMode() const { return diagnosticsMode_; }
    [[nodiscard]] bool identityConfirmed() const { return engine_.writesAllowed(); }
    [[nodiscard]] bool hardwareClockRunning() const { return hardwareClock_.running(); }
    [[nodiscard]] bool recordingTestActive() const { return recordingTestActive_; }
    [[nodiscard]] const juce::var& patternDto() const { return dto_; }
    [[nodiscard]] const juce::var& playbackPatternDto() const { return playbackDto_; }
    [[nodiscard]] const juce::String& playbackSlot() const { return playbackSlot_; }
    [[nodiscard]] const LoadResult& startupLoad() const { return startupLoad_; }
    [[nodiscard]] Bridge& bridge() { return bridge_; }
    [[nodiscard]] tb3::pattern::PatternPlayer& player() { return player_; }
    [[nodiscard]] PatternStore& store() { return store_; }
    [[nodiscard]] const Status& lastStatus() const { return lastStatus_; }

private:
    juce::var handle(const juce::String& type, const juce::var& payload);
    void report(const juce::String& text, bool error);
    void pushStateToView();
    void emitPlaybackState();
    void afterReceive();
    void stopHardware(tb3::pattern::StopReason reason, bool allSoundOff = false);
    void finishRecordingTest(tb3::pattern::StopReason reason, bool failed);
    // The tempo in use. While playing, a stored tempo outside the BPM field's range is a partly typed
    // value ("1", "13" on the way to "139") and the active tempo is kept (F-02).
    [[nodiscard]] double transportTempo() const;
    [[nodiscard]] tb3::pattern::PatternData playerPattern() const;
    [[nodiscard]] Clock::time_point virtualTime(std::int64_t ticks) const;
    void playExternal(Clock::time_point now);
    void tickExternal(Clock::time_point now);
    void startFollowing(std::int64_t originTicks, std::int64_t position);
    void stopFollowing(const juce::String& message);
    void disarmExternal();
    void startRelay();
    void stopRelay();
    [[nodiscard]] juce::var selectedPattern() const;
    [[nodiscard]] const juce::var& checkedPatternDto(const juce::String& slot) const;
    [[nodiscard]] tb3::pattern::PatternData checkedExportPattern(const juce::String& source) const;
    enum class PendingPatternAction { None, DirectTransfer, PitchProbe };

    engine::Tb3Engine& engine_;
    PatternStore store_;
    tb3::pattern::PatternPlayer player_;
    HardwareMidiClock hardwareClock_;
    Bridge bridge_;
    juce::var dto_;
    juce::var candidateDto_;
    juce::var playbackDto_;
    juce::String playbackSlot_ { "A" };
    juce::String playbackSource_ { "A" };
    std::filesystem::path namedPatternPaths_[2];
    double activeTempo_ { 120.0 };
    bool hardwarePlaying_ { false };
    bool recordingTestActive_ { false };
    std::uint64_t recordingSkippedLateAtStart_ { 0 };
    std::uint64_t hardwareGeneration_ { 0 };
    LoadResult startupLoad_;
    StatusFunction status_;
    PostFunction post_;
    Status lastStatus_;
    bool visible_ { false };
    bool viewReady_ { false };
    bool stateDelivered_ { false };
    bool lastPlaying_ { false };
    bool lastIdentityConfirmed_ { false };
    PendingPatternAction pendingPatternAction_ { PendingPatternAction::None };
    juce::String pendingTransferSource_ { "A" };
    int pendingPatternSlot_ { 34 };
    std::uint64_t lastPatternRevision_ { 0 };
    const bool diagnosticsMode_;
    ClockSource clockSource_ { ClockSource::Internal };
    tb3::pattern::ExternalClock externalClock_;
    bool clockPortOpen_ { false };
    bool clockPortIsTb3_ { false };
    studio::midi::IMidiTransport& relayTransport_;
    std::mutex relayMutex_;
    bool relayEnabled_ { false };          // guarded by relayMutex_
    std::atomic<bool> relayFailed_ { false };
    bool relaying_ { false };
    bool relaySawSignal_ { false };
    bool armed_ { false };
    bool following_ { false };
    bool joinPending_ { false };
    bool pendingStartAtZero_ { false };
    bool heldAfterLoss_ { false };
    std::uint64_t armedGeneration_ { 0 };
    std::uint64_t seenStarts_ { 0 }, seenContinues_ { 0 }, seenStops_ { 0 };
    const Clock::time_point epoch_ { Clock::now() };
    // Guards posted callbacks against running after destruction.
    std::shared_ptr<bool> alive_ { std::make_shared<bool>(true) };
};

} // namespace tb3::patternlab
