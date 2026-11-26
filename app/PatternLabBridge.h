#pragma once

// I1: native side of the Pattern Lab bridge, protocol v1 (generator
// handoff/TB3-K0/CONTRACT-DRAFT.md as approved in REVIEW.md, plus the additive
// importSMF type from Andy's K0 decision E1). Pure C++/juce_core: no WebView,
// testable without a browser.
//
// Wire: one JSON text per message. JS -> native through the native function
// "aplBridge" (requests AND responses to native requests); native -> JS through
// the event "aplBridge" (requests AND events). Rules:
//  - 256 KiB max per message (UTF-8 bytes), else PAYLOAD_TOO_LARGE;
//  - every v other than 1 -> VERSION_MISMATCH, nothing processed;
//  - inbound requests go through a bounded FIFO (32); overflow -> HANDLER_ERROR "queue full";
//  - native -> JS requests time out after 2000 ms (TIMEOUT);
//  - exactly one view is attached; attaching a new one (WebView recreate)
//    drops the old view's queued requests WITHOUT calling their completions
//    (the old browser is gone) and fails its outbound requests.

#include <juce_core/juce_core.h>

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <stdexcept>

namespace tb3::patternlab {

inline constexpr int protocolVersion = 1;
inline constexpr std::size_t maxMessageBytes = 256 * 1024;
inline constexpr std::chrono::milliseconds requestTimeout {2000};
inline constexpr std::size_t maxQueuedRequests = 32;

// The v1 message types (contract §4) plus importSMF (additive, K0 decision E1).
[[nodiscard]] bool isKnownMessageType(const juce::String& type);

class BridgeError : public std::runtime_error {
public:
    BridgeError(juce::String code, const juce::String& message)
        : std::runtime_error(message.toStdString()), code_(std::move(code)), message_(message) {}
    [[nodiscard]] const juce::String& code() const { return code_; }
    [[nodiscard]] const juce::String& text() const { return message_; }
private:
    juce::String code_;
    juce::String message_;
};

class Bridge {
public:
    using Clock = std::chrono::steady_clock;
    using Completion = std::function<void(const juce::String& responseJson)>;
    // Delivers one message to the attached view; false = not delivered (no view / hidden).
    using Emitter = std::function<bool(const juce::String& messageJson)>;
    // Handles one validated request; returns the result or throws BridgeError.
    using Handler = std::function<juce::var(const juce::String& type, const juce::var& payload)>;
    // Result of a native -> JS request: ok + result, or !ok + {code, message}.
    using ResponseCallback = std::function<void(bool ok, const juce::var& resultOrError)>;

    explicit Bridge(Handler handler);
    ~Bridge();

    std::uint64_t attachView(Emitter emitter);
    void detachView(std::uint64_t viewId);
    [[nodiscard]] std::uint64_t currentView() const { return viewId_; }
    [[nodiscard]] std::size_t listenerCount() const { return emitter_ ? 1u : 0u; }

    // One message from the view. Requests are queued (answered in pump());
    // malformed messages are answered at once. A message from a detached view is dropped.
    void receive(std::uint64_t viewId, const juce::String& text, Completion completion);
    std::size_t pump();
    [[nodiscard]] std::size_t queuedRequests() const { return queue_.size(); }

    // native -> JS
    void request(const juce::String& type, const juce::var& payload, ResponseCallback callback,
                 Clock::time_point now = Clock::now());
    bool emitEvent(const juce::String& event, const juce::var& payload);
    void tick(Clock::time_point now = Clock::now());
    [[nodiscard]] std::size_t pendingOutbound() const { return outbound_.size(); }

    [[nodiscard]] std::uint64_t droppedFromOldViews() const { return droppedFromOldViews_; }
    [[nodiscard]] std::uint64_t timeouts() const { return timeouts_; }

    [[nodiscard]] static juce::String okResponse(const juce::String& id, const juce::var& result);
    [[nodiscard]] static juce::String errorResponse(const juce::var& id, const juce::String& code,
                                                    const juce::String& message);
    [[nodiscard]] static juce::var errorObject(const juce::String& code, const juce::String& message);
    [[nodiscard]] static juce::var salvageId(const juce::String& text);

private:
    struct Queued {
        std::uint64_t viewId {};
        juce::String id;
        juce::String type;
        juce::var payload;
        Completion completion;
    };
    struct Outbound {
        std::uint64_t viewId {};
        ResponseCallback callback;
        Clock::time_point deadline;
    };
    void handleResponse(const juce::var& envelope);
    void failOutbound(const juce::String& code, const juce::String& message);

    Handler handler_;
    Emitter emitter_;
    std::uint64_t viewId_ { 0 };
    std::uint64_t nextViewId_ { 1 };
    std::deque<Queued> queue_;
    std::map<juce::String, Outbound> outbound_;
    std::uint64_t nextOutboundId_ { 1 };
    std::uint64_t droppedFromOldViews_ { 0 };
    std::uint64_t timeouts_ { 0 };
    bool pumping_ { false };
};

} // namespace tb3::patternlab
