#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <utility>
#include <vector>

// Serializes outbound MIDI on one joinable worker so callers never run the
// potentially blocking device write themselves.
//
// Contract (R2 F02):
// - send() returning true means "accepted into the queue", never "sent" and
//   never "verified". The queue is bounded; a full queue rejects (backpressure).
// - stop() is the regular shutdown: refuses new messages, drains every accepted
//   one, then joins.
// - cancel() is the disconnect/abort path: refuses new messages, discards every
//   message not yet handed to the device, waits only for the one write already
//   in progress (a native call cannot be safely abandoned), then joins. It
//   returns how many accepted messages were discarded.
// - A failed device write is counted for flush() and reported once per failure
//   through the optional failure function, called on the worker thread.
class AsyncMidiSender final {
public:
    using Message = std::vector<std::uint8_t>;
    using SendFunction = std::function<void(const Message&)>;
    using FailureFunction = std::function<void()>;

    static constexpr std::size_t defaultMaxQueued = 1024;

    explicit AsyncMidiSender(SendFunction send, std::size_t maxQueued = defaultMaxQueued,
                             FailureFunction onFailure = {})
        : send_(std::move(send)), onFailure_(std::move(onFailure)),
          maxQueued_(maxQueued == 0 ? 1 : maxQueued), worker_([this] { run(); }) {}

    ~AsyncMidiSender() { stop(); }

    AsyncMidiSender(const AsyncMidiSender&) = delete;
    AsyncMidiSender& operator=(const AsyncMidiSender&) = delete;

    bool send(std::span<const std::uint8_t> message) {
        if (message.empty()) return false;
        {
            std::lock_guard lock(mutex_);
            if (stopping_) return false;
            if (messages_.size() >= maxQueued_) {
                ++rejectedFull_;
                return false;
            }
            messages_.emplace_back(message.begin(), message.end());
        }
        changed_.notify_all();
        return true;
    }

    // Waits until every message accepted so far has been handed to the send
    // function. Returns false if any accepted message failed or was discarded.
    [[nodiscard]] bool flush() {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [&] { return (messages_.empty() && !busy_) || finished_; });
        return messages_.empty() && !busy_ && failures_ == 0 && discarded_ == 0;
    }

    // Regular shutdown: refuses new messages, drains all accepted ones, then joins the worker.
    void stop() noexcept {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        changed_.notify_all();
        join();
    }

    // Disconnect/abort: discards queued messages that were not handed to the
    // device yet, waits for an in-progress write only, then joins the worker.
    std::size_t cancel() noexcept {
        std::size_t discarded = 0;
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
            discarded = messages_.size();
            discarded_ += discarded;
            messages_.clear();
        }
        changed_.notify_all();
        join();
        return discarded;
    }

    [[nodiscard]] std::size_t failureCount() const {
        std::lock_guard lock(mutex_);
        return failures_;
    }

    [[nodiscard]] std::size_t rejectedFullCount() const {
        std::lock_guard lock(mutex_);
        return rejectedFull_;
    }

private:
    void join() noexcept {
        // Called from the worker itself (e.g. via the failure function) the
        // join must not happen; the worker exits on its own because stopping_ is set.
        if (worker_.get_id() == std::this_thread::get_id()) return;
        if (worker_.joinable()) worker_.join();
        send_ = {};      // releases the device captured by the send function
        onFailure_ = {}; // no failure report after the sender has finished
    }

    void run() noexcept {
        for (;;) {
            Message message;
            {
                std::unique_lock lock(mutex_);
                changed_.wait(lock, [&] { return stopping_ || !messages_.empty(); });
                if (messages_.empty()) {
                    finished_ = true;
                    changed_.notify_all();
                    return;
                }
                message = std::move(messages_.front());
                messages_.pop_front();
                busy_ = true;
            }
            bool failed = false;
            try {
                send_(message);
            } catch (...) {
                // A transport failure must not terminate the process; it is
                // reported via flush() and the failure function.
                failed = true;
            }
            {
                std::lock_guard lock(mutex_);
                busy_ = false;
                if (failed) ++failures_;
            }
            changed_.notify_all();
            if (failed && onFailure_) {
                try { onFailure_(); } catch (...) {}
            }
        }
    }

    SendFunction send_;
    FailureFunction onFailure_;
    const std::size_t maxQueued_;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Message> messages_;
    bool stopping_ { false };
    bool busy_ { false };
    bool finished_ { false };
    std::size_t failures_ { 0 };
    std::size_t discarded_ { 0 };
    std::size_t rejectedFull_ { 0 };
    std::thread worker_;
};
