#pragma once

#include "studio/core/StateStore.h"
#include "studio/diagnostics/Diagnostics.h"
#include "studio/midi/IMidiTransport.h"
#include "tb3/pattern/StepTransfer.h"
#include "tb3/protocol/ProtocolMap.h"
#include "tb3/protocol/RolandCodec.h"

#include <atomic>
#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <vector>

namespace tb3::library { struct Patch; struct RecoverySnapshot; }

namespace tb3::engine {

namespace core = ::studio::core;
namespace midi = ::studio::midi;
namespace diagnostics = ::studio::diagnostics;

struct TimingPolicy {
    std::chrono::milliseconds requestTimeout { 750 };
    std::chrono::milliseconds requestSpacing { 50 };
    std::chrono::milliseconds verifyQuietWindow { 250 };
    std::chrono::milliseconds reconnectInterval { 2000 };
    int readRetries { 2 };
};

enum class RequestKind {
    Identity, ReadBlock, VerifyBlock, GateProbe, PatternRead, PatternVerify, ReadTremoloLevel,
    ReadEffectAssignment, CheckEffectAssignment, VerifyEffectAssignment, ReadReceiveControllers
};

// Receive: Cutoff, Resonance, Env Mod X and Accent read from the active sound buffer.
enum class ReceiveControllerStatus { Idle, Reading, Read, Failed };

enum class EffectAssignmentStatus { NotRead, Reading, Checking, Verifying, Observed, Mismatch, Failed, TimedOut };

struct EffectAssignment {
    EffectAssignmentStatus status { EffectAssignmentStatus::NotRead };
    std::uint8_t parameterId {};
    bool operator==(const EffectAssignment&) const = default;
};

enum class PatternTransferState { Idle, Reading, ReadReady, Writing, Verifying, Verified, Failed };

struct PatternTransferStatus {
    PatternTransferState state { PatternTransferState::Idle };
    int slot {};
    std::uint64_t generation {};
    std::size_t readBlocks {};
    std::size_t sentMessages {};
    std::size_t totalMessages {};
    std::uint64_t revision {};
    std::string message;
};

// R2 F11: open ports are not a confirmed device. Writes require a Universal
// Identity Reply that decodes as Roland TB-3 in the current connection.
enum class IdentityStatus { Unconfirmed, ConfirmedTb3, Rejected };
[[nodiscard]] std::string toString(IdentityStatus status);

struct PendingRequest {
    std::uint64_t id {};
    RequestKind kind { RequestKind::ReadBlock };
    std::optional<protocol::BlockId> block;
    protocol::Address address;
    std::uint32_t size {};
    std::chrono::steady_clock::time_point sentAt;
    std::chrono::steady_clock::time_point deadline;
    int attempt {};
    std::optional<pattern::PatternBlock> patternBlock;
    bool supersededByWrite { false };
};

struct SendProgress {
    std::size_t totalMessages {};
    std::size_t sentMessages {};
    std::set<protocol::BlockId> sentBlocks;
    std::set<protocol::BlockId> verifiedBlocks;
    // Blocks whose verify read ended without a valid answer (timeout/invalid
    // after retries). They stay UNCONFIRMED; never counted as verified.
    std::set<protocol::BlockId> verifyFailedBlocks;
    // Content verification (S1, Andy 17 Nov 2026): the exact bytes sent per block. A block
    // counts as verified only if its read-back equals these bytes. A read-back that differs
    // is listed here and in verifyFailedBlocks, never in verifiedBlocks. Values without a
    // read-back (controllers) are not part of any block and are never compared.
    std::map<protocol::BlockId, std::vector<std::uint8_t>> sentBlockData;
    std::set<protocol::BlockId> verifyMismatchBlocks;
    bool incomplete { false };
    // complete = every message was handed to the transport (dispatch), not "verified".
    bool complete { false };
};

// R2 F10/R16: read-only comparison between the interrupted working state and
// what the device reports in the first read cycle of a new session. It is
// information only: nothing in it is ever sent; resending stays a user action.
struct ReconnectDiffEntry {
    core::ParameterId id;
    std::optional<int> before;       // working value when the new session started
    std::optional<int> beforeDevice; // last device observation of the earlier session
    int after {};                    // value read from the device in the new session
    std::optional<int> keptIntent;   // local intent kept as a conflict, not resent
};

struct ReconnectDiff {
    std::uint64_t generation {};     // connection generation that produced the comparison
    bool active { false };           // an earlier working state existed at connect
    bool collecting { false };       // first read cycle of that session still running
    std::vector<ReconnectDiffEntry> entries;
};

void initializeTb3Capabilities(diagnostics::CapabilityReport& report);
void applyRecordedTb3HardwareFindings(diagnostics::CapabilityReport& report);

class Tb3Engine {
public:
    Tb3Engine(midi::IMidiTransport& transport,
              core::StateStore& state,
              diagnostics::SessionLog& log,
              diagnostics::CapabilityReport& capabilities,
              TimingPolicy policy = {});

    bool connect(const std::string& inputId, const std::string& outputId);
    bool reconnect();
    void disconnect();
    [[nodiscard]] core::ConnectionState connectionState() const;
    // Ports of the current/last session; auto-reconnect only targets these.
    [[nodiscard]] const std::string& sessionInputId() const;
    [[nodiscard]] const std::string& sessionOutputId() const;
    [[nodiscard]] const ReconnectDiff& reconnectDiff() const;
    void dismissReconnectDiff();
    [[nodiscard]] const TimingPolicy& timingPolicy() const;
    void setTimingPolicy(TimingPolicy policy);

    void startInitialRead();
    void readBlock(protocol::BlockId block, RequestKind kind = RequestKind::ReadBlock);
    [[nodiscard]] bool canReadEffectAssignment() const;
    bool requestEffectAssignment();
    [[nodiscard]] bool canWriteEffectAssignment() const;
    bool requestEffectAssignmentWrite(std::uint8_t target);
    void cancelUnsentEffectAssignmentWrite();
    // Preset: the target the working state intends for the EFFECT knob (nullopt = none).
    [[nodiscard]] std::optional<std::uint8_t> workingEffectAssignment() const { return workingEffectAssignment_; }
    // Receive: the working state takes the EFFECT target just read from the device (none if unread),
    // so a later Save stores the received target and not the one of a preset loaded before.
    void adoptObservedEffectAssignment();
    // UX-001: the TB-3 sends no controller CC when another sound is selected, so a controller value
    // held by the editor may belong to an earlier sound of the same connection or to the recovery
    // file. Receive reads Cutoff, Resonance and Env depth from the VCF view (10 00 0A 00) and
    // Accent from the assign view (10 00 14 00) of the active buffer (RQ1 only; raw = 2 x CC,
    // measured 12.12.2026) and observes them. Every other controller value is no part of the
    // received sound: Save and receiveAsPatch leave it out until it changes again or a preset loads.
    bool requestReceiveControllers();
    [[nodiscard]] ReceiveControllerStatus receiveControllerStatus() const { return receiveControllerStatus_; }
    void adoptReceivedControllers();
    [[nodiscard]] EffectAssignment effectAssignment() const { return effectAssignment_; }
    // True while a complete Send still has to check/restore the preset's EFFECT target.
    [[nodiscard]] bool effectAssignmentRestorePending() const { return restoreEffectAssignment_.has_value(); }
    bool userSet(const core::ParameterId& id, int value,
                 core::ValueSource source = core::ValueSource::Application);
    [[nodiscard]] bool canUserSet(const core::ParameterId& id) const;
    bool resendIntended(const core::ParameterId& id);
    // Atomic: validates the whole patch first; on any problem throws and changes nothing.
    void loadPreset(const library::Patch& patch);
    // Side-effect-free validation shared by load and send (R2 F04/F09).
    [[nodiscard]] std::optional<std::string> preflightPatch(const library::Patch& patch) const;
    // R2 F08: atomic, local-only restore of a recovery snapshot. Validates every
    // value first (throws, nothing changed); then restores ASSUMED values with
    // their pending intent and reference. Never sends MIDI, never replays.
    // Returns the number of restored values.
    std::size_t restoreRecovery(const library::RecoverySnapshot& snapshot);
    // R2 F09: call only after the save of `patch` committed. Values contained in
    // the patch become the new comparison basis (dirty recomputed).
    void adoptSavedReference(const library::Patch& patch);
    [[nodiscard]] library::Patch captureCurrentPatch(std::string id, std::string name) const;
    SendProgress sendToDevice(const library::Patch& patch);
    // The whole-patch send stays locked unless a separate acceptance build explicitly
    // releases it. The application never unlocks it; only tests of the send logic do.
    // Single-value writes (userSet) are not affected.
    void setPatchSendReleased(bool released) { patchSendReleased_ = released; }
    [[nodiscard]] bool patchSendReleased() const { return patchSendReleased_; }
    [[nodiscard]] library::Patch receiveAsPatch(std::string name) const;
    void tick(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

    [[nodiscard]] std::optional<PendingRequest> pendingRequest() const;
    [[nodiscard]] SendProgress sendProgress() const;
    [[nodiscard]] std::string syncSummary() const;
    [[nodiscard]] const protocol::ParameterRegistry& registry() const;
    [[nodiscard]] const protocol::PresentationSchema& presentation() const;
    [[nodiscard]] std::uint64_t connectionGeneration() const;
    void setExtendedLayerEnabled(bool enabled);
    [[nodiscard]] bool extendedLayerEnabled() const;
    [[nodiscard]] core::CapabilityPresentation parameterPresentation(const core::ParameterId& id) const;

    // Threading contract (R2 F01): the engine is single-owner. Every mutation of
    // engine and session state happens on the thread that constructed the engine.
    // Transport callbacks arriving on any other thread (e.g. the JUCE MIDI input
    // thread) are copied into a bounded inbox stamped with the connection
    // generation and applied only on the owner thread, at the next tick() or
    // mutating call. Inbox entries from an older generation are discarded.
    // Read cycle started by startInitialRead (connect, reconnect, "Read all", Receive):
    // blocks answered validly in this cycle, and blocks that failed terminally.
    [[nodiscard]] const std::set<protocol::BlockId>& readCycleValidBlocks() const;
    [[nodiscard]] const std::set<protocol::BlockId>& readCycleFailedBlocks() const;
    [[nodiscard]] IdentityStatus identityStatus() const;
    // True only while ports are open and the current session confirmed a TB-3.
    [[nodiscard]] bool writesAllowed() const;

    // I1: software pattern playback through the shared MIDI owner (this engine).
    // beginPatternPlayback() is refused (reason returned) without open ports and
    // a confirmed TB-3 identity, and while a large transfer (read cycle, Send
    // with pending verify) runs. While playback is active, Send (sendToDevice)
    // and general reads (Receive, "Read all", manual block reads) are blocked.
    // VerifyBlock reads belonging to deliberate single-value writes remain allowed.
    // connect() and every disconnect end it; it is never resumed automatically.
    [[nodiscard]] std::optional<std::string> beginPatternPlayback();
    void endPatternPlayback();
    [[nodiscard]] bool patternPlaybackActive() const;
    [[nodiscard]] bool largeTransferActive() const;

    bool requestPatternRead(int slot);
    bool sendPatternDump(const pattern::PrmDocument& document, int slot, bool confirmed);
    bool writePatternStep(pattern::PatternBlock block, int stepIndex, int value, int slot, bool confirmed);
    [[nodiscard]] const std::optional<pattern::PrmDocument>& observedPattern() const { return observedPattern_; }
    [[nodiscard]] const PatternTransferStatus& patternTransferStatus() const { return patternTransferStatus_; }

    // Sends one pattern message. Accepted are only Note Off (0x8n), Note On
    // (0x9n), All Sound Off (CC 120), All Notes Off (CC 123) with value 0 and
    // documented Pattern Slide/Accent (CC 102/103), all 3 bytes long, plus
    // single-byte Start (FA) and Stop (FC). Clock and other realtime messages
    // are rejected. SysEx (and thus DT1/RQ1 to pattern memory) is rejected.
    // Requires writesAllowed(); Note On, articulation CC and FA also need an
    // active playback. Note Off / CC 120 / CC 123 / FC may follow playback.
    bool sendPatternMessage(std::span<const std::uint8_t> message);
    [[nodiscard]] std::uint64_t patternMessagesRejected() const;

    static constexpr std::size_t maxPendingInbound = 4096;
    [[nodiscard]] std::size_t pendingInboundCount() const;
    [[nodiscard]] std::uint64_t droppedInboundCount() const;
    // MIDI Clock (F8) ticks received in the current connection. Only the first tick of a
    // connection is written to the session log; the rest are counted here so a running
    // clock cannot evict other diagnostics from the bounded log.
    [[nodiscard]] std::uint64_t midiClockCount() const;

private:
    struct InboundEvent {
        std::uint64_t generation {};
        bool disconnect { false };
        std::vector<std::uint8_t> bytes;
    };

    void receiveFromTransport(std::span<const std::uint8_t> bytes);
    void receiveDisconnectFromTransport();
    [[nodiscard]] bool onOwnerThread() const;
    void processInbound();
    void advanceRequests(std::chrono::steady_clock::time_point now);
    void advanceGeneration();
    void onMessage(std::span<const std::uint8_t> bytes);
    void onDisconnect();
    void logClockSummary();
    bool sendRead(protocol::BlockId block, RequestKind kind, int attempt = 0);
    bool sendTremoloLevelRead(int attempt = 0);
    void expireTremoloLevelRead(const PendingRequest& request);
    [[nodiscard]] bool deviceTremoloActive() const;
    bool sendEffectAssignmentRead(RequestKind kind);
    void invalidateEffectAssignment();
    void applyEffectAssignment(std::span<const std::uint8_t> bytes, const protocol::Dt1Message& message);
    bool sendPatternRead(pattern::PatternBlock block, RequestKind kind, int attempt = 0);
    bool beginPatternVerification(const pattern::PrmDocument& expected, int slot);
    void applyPatternDt1(const protocol::Dt1Message& message, const PendingRequest& request);
    void failPatternTransfer(const std::string& reason);
    void clearPatternSession();
    bool sendParameter(const protocol::ParameterDefinition& parameter, int value,
                       core::ValueSource source);
    void applyDt1(const protocol::Dt1Message& message, const PendingRequest* request);
    void observeStored(const core::ParameterId& id, int value, std::optional<std::uint64_t> requestId,
                       bool comparing);
    void scheduleVerify(protocol::BlockId block);
    bool failRequest(const PendingRequest& failed, const std::string& reason);
    void checkEffectSlot(const protocol::ParameterDefinition& parameter, int value, std::optional<int> type) const;
    [[nodiscard]] bool unusedEffectSlot(const protocol::ParameterDefinition& parameter, int type) const;
    void noteOutput(std::span<const std::uint8_t> bytes, std::string decoded,
                    std::optional<std::uint64_t> requestId = std::nullopt);
    void noteInput(std::span<const std::uint8_t> bytes, std::string decoded,
                   std::optional<std::uint64_t> requestId = std::nullopt);
    [[nodiscard]] bool blockEnabled(const protocol::BlockDefinition& block) const;

    midi::IMidiTransport& transport_;
    core::StateStore& state_;
    diagnostics::SessionLog& log_;
    diagnostics::CapabilityReport& capabilities_;
    protocol::ParameterRegistry registry_;
    protocol::PresentationSchema presentation_;
    TimingPolicy policy_;
    core::ConnectionState connectionState_ { core::ConnectionState::Disconnected };
    std::string inputId_;
    std::string outputId_;
    std::optional<PendingRequest> pending_;
    std::deque<std::pair<protocol::BlockId, RequestKind>> readQueue_;
    std::map<protocol::BlockId, std::chrono::steady_clock::time_point> verifyDue_;
    std::optional<std::chrono::steady_clock::time_point> tremoloReadDue_;
    bool tremoloReadConfirmed_ { false };
    bool tremoloReadForBlock_ { false };
    bool tremoloReadTimedOut_ { false };
    EffectAssignment effectAssignment_;
    std::optional<std::uint8_t> effectAssignmentTarget_;
    std::set<core::ParameterId> receivedWithout_;
    core::TimePoint receivedAt_ {};
    ReceiveControllerStatus receiveControllerStatus_ { ReceiveControllerStatus::Idle };
    std::map<core::ParameterId, int> receiveControllerValues_;
    bool sendReceiveControllerRead(const protocol::Address& address, std::uint32_t size);
    void applyReceiveControllers(const protocol::Address& address, const std::vector<std::uint8_t>& data,
                                 std::uint64_t requestId);
    void dropUnreceivedControllers(library::Patch& patch) const;
    std::optional<std::uint8_t> workingEffectAssignment_;
    std::optional<std::uint8_t> restoreEffectAssignment_;
    void advanceEffectAssignmentRestore();
    std::map<protocol::BlockId, std::vector<std::uint8_t>> observedBlocks_;
    std::deque<pattern::PatternBlock> patternReadQueue_;
    std::array<std::optional<std::vector<std::uint8_t>>, pattern::patternBlockCount> patternReadPayloads_;
    pattern::PatternFrames patternVerifyFrames_;
    std::optional<pattern::PrmDocument> observedPattern_;
    PatternTransferStatus patternTransferStatus_;
    RequestKind patternReadKind_ { RequestKind::PatternRead };
    std::map<core::ParameterId, int> recentDt1Writes_;
    SendProgress sendProgress_;
    std::uint64_t nextRequestId_ { 1 };
    std::uint64_t connectionGeneration_ { 0 };
    bool reconnecting_ { false };
    bool extendedLayerEnabled_ { false };
    bool patternPlaybackActive_ { false };
    bool patchSendReleased_ { false };
    std::uint64_t patternMessagesRejected_ { 0 };
    std::uint64_t midiClockCount_ { 0 };
    IdentityStatus identityStatus_ { IdentityStatus::Unconfirmed };
    std::set<protocol::BlockId> readCycleValidBlocks_;
    std::set<protocol::BlockId> readCycleFailedBlocks_;
    std::map<core::ParameterId, core::ParameterState> reconnectBaseline_;
    ReconnectDiff reconnectDiff_;

    const std::thread::id ownerThread_ { std::this_thread::get_id() };
    std::atomic<std::uint64_t> publishedGeneration_ { 0 };
    mutable std::mutex inboxMutex_;
    std::deque<InboundEvent> inbox_;
    std::uint64_t droppedInbound_ { 0 };
    std::uint64_t reportedDroppedInbound_ { 0 };
    bool processingInbound_ { false };
};

} // namespace tb3::engine
