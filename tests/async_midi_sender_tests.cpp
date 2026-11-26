#include "AsyncMidiSender.h"
#include "JuceMidiTransport.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using Message = AsyncMidiSender::Message;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

// A send function that blocks inside the device write until released, like a
// WinMM SysEx write waiting for MHDR_DONE.
class BlockingOutput {
public:
    void send(const Message& message) {
        {
            std::lock_guard lock(mutex_);
            sent_.push_back(message);
            entered_ = true;
        }
        changed_.notify_all();
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [&] { return released_; });
    }

    bool waitUntilEntered() {
        std::unique_lock lock(mutex_);
        return changed_.wait_for(lock, 2s, [&] { return entered_; });
    }

    void release() {
        {
            std::lock_guard lock(mutex_);
            released_ = true;
        }
        changed_.notify_all();
    }

    std::vector<Message> sent() {
        std::lock_guard lock(mutex_);
        return sent_;
    }

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<Message> sent_;
    bool entered_ { false };
    bool released_ { false };
};

// Declared after the object whose destructor joins a worker, so a failing test
// releases the blocked write first instead of hanging in that destructor.
struct ReleaseOnExit {
    BlockingOutput& output;
    ~ReleaseOnExit() { output.release(); }
};

// Runs a call on a joinable thread and reports whether it finished in time. On
// destruction it releases the blocking output first, so a failed check never
// hangs in the join.
class TimedCall {
public:
    template <typename Function>
    explicit TimedCall(Function function, BlockingOutput* blocking = nullptr)
        : blocking_(blocking), thread_([this, function]() mutable {
              function();
              {
                  std::lock_guard lock(mutex_);
                  done_ = true;
              }
              changed_.notify_all();
          }) {}

    ~TimedCall() {
        if (blocking_) blocking_->release();
        if (thread_.joinable()) thread_.join();
    }

    bool finishedWithin(std::chrono::milliseconds timeout) {
        std::unique_lock lock(mutex_);
        return changed_.wait_for(lock, timeout, [&] { return done_; });
    }

    void join() { thread_.join(); }

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    bool done_ { false };
    BlockingOutput* blocking_;
    std::thread thread_;
};

void fifoOrderIsPreserved() {
    std::vector<Message> sent;
    {
        AsyncMidiSender sender([&](const Message& message) { sent.push_back(message); });
        for (std::uint8_t i = 0; i < 64; ++i) {
            const Message message {0xb1, 0x4a, i};
            require(sender.send(message), "FIFO message was not accepted");
        }
        require(sender.flush(), "FIFO flush reported a failure");
        sender.stop();
    }
    require(sent.size() == 64, "FIFO lost or duplicated messages");
    for (std::uint8_t i = 0; i < 64; ++i)
        require(sent[i] == Message({0xb1, 0x4a, i}), "FIFO order was not preserved");
}

void stopDrainsAcceptedWritesAndJoins() {
    BlockingOutput output;
    auto sender = std::make_unique<AsyncMidiSender>([&](const Message& message) { output.send(message); });
    ReleaseOnExit release {output};

    const auto enqueueStarted = std::chrono::steady_clock::now();
    require(sender->send(Message {0xf0, 0x41, 0x01, 0xf7}), "first write was not accepted");
    require(std::chrono::steady_clock::now() - enqueueStarted < 100ms, "accepted write blocked its caller");
    require(output.waitUntilEntered(), "blocking output was not entered");
    require(sender->send(Message {0xf0, 0x41, 0x02, 0xf7}), "queued write was not accepted");

    TimedCall stopper([&] { sender->stop(); }, &output);
    require(!stopper.finishedWithin(50ms), "stop returned before accepted writes were processed");
    output.release();
    require(stopper.finishedWithin(2s), "stop did not finish after the output was released");
    stopper.join();

    const auto sent = output.sent();
    require(sent.size() == 2, "stop discarded an accepted write");
    require(sent[1] == Message({0xf0, 0x41, 0x02, 0xf7}), "drained write order changed");
    require(!sender->send(Message {0xf0, 0x41, 0x03, 0xf7}), "stopped sender accepted a write");
    sender.reset();
}

void flushReportsFailedWrites() {
    AsyncMidiSender sender([](const Message&) { throw std::runtime_error("device write failed"); });
    require(sender.send(Message {0xb1, 0x4a, 0x00}), "write was not accepted");
    require(!sender.flush(), "flush reported success for a failed write");
}

void transportStaysResponsiveWhileOutputBlocks() {
    BlockingOutput output;
    JuceMidiTransport transport;
    ReleaseOnExit release {output};
    require(transport.openWithSendFunctionForTesting([&](const Message& message) { output.send(message); }),
            "test transport did not open");

    // The original fault: send() held JuceMidiTransport::mutex_ during the device
    // write, so isOpen() from the message thread blocked behind it.
    const Message request {0xf0, 0x41, 0x10, 0x00, 0x00, 0x7b, 0x11, 0xf7};
    TimedCall midiCallbackSend([&] { (void) transport.send(request); }, &output);
    require(output.waitUntilEntered(), "blocking transport output was not entered");
    require(midiCallbackSend.finishedWithin(500ms), "transport send blocked its caller");

    bool open = false;
    TimedCall messageThreadQuery([&] { open = transport.isOpen(); }, &output);
    require(messageThreadQuery.finishedWithin(500ms), "isOpen blocked behind the MIDI output write");
    messageThreadQuery.join();
    require(open, "transport was not open while writing");

    require(transport.send(Message {0xb1, 0x4a, 0x40}), "second write was not accepted");
    TimedCall closer([&] { transport.close(); }, &output);
    require(!closer.finishedWithin(50ms), "close returned while a device write was still in progress");
    TimedCall queryDuringClose([&] { (void) transport.isOpen(); }, &output);
    require(queryDuringClose.finishedWithin(500ms), "close held the transport mutex while waiting");
    output.release();
    require(closer.finishedWithin(2s), "close did not finish after the output was released");
    closer.join();

    // C1-02/F02: close is the abort path. The in-progress write completes; the
    // queued one never reaches the device and is reported as discarded.
    require(output.sent().size() == 1, "close drained a queued write to the device");
    require(transport.discardedOnLastClose() == 1, "discarded write was not reported");
    require(!transport.isOpen(), "transport stayed open after close");
    require(!transport.send(request), "closed transport accepted a write");
}

void reopenNeverReachesThePreviousOutput() {
    JuceMidiTransport transport;
    std::atomic<int> firstCount { 0 };
    std::atomic<int> secondCount { 0 };
    auto firstDevice = std::make_shared<int>(1);
    auto secondDevice = std::make_shared<int>(2);

    require(transport.openWithSendFunctionForTesting([&, device = firstDevice](const Message&) { (void) device; ++firstCount; }),
            "first open failed");
    require(transport.send(Message {0xb1, 0x4a, 0x01}), "first write was not accepted");
    require(transport.flush(), "first write was not processed");
    transport.close();
    require(firstCount == 1, "first connection lost its accepted write");
    require(firstDevice.use_count() == 1, "previous output survived close");

    require(transport.openWithSendFunctionForTesting([&, device = secondDevice](const Message&) { (void) device; ++secondCount; }),
            "second open failed");
    require(transport.send(Message {0xb1, 0x4a, 0x02}), "second write was not accepted");
    require(transport.flush(), "second write was not processed");
    transport.close();
    require(firstCount == 1 && secondCount == 1, "a write reached the wrong connection");
    require(secondDevice.use_count() == 1, "second output survived close");
}

// R2 R19 counterpart: an abort must not deliver writes that were still queued.
void cancelDiscardsQueuedWrites() {
    BlockingOutput output;
    auto sender = std::make_unique<AsyncMidiSender>([&](const Message& message) { output.send(message); });
    ReleaseOnExit release {output};
    require(sender->send(Message {0xf0, 0x41, 0x01, 0xf7}), "first write was not accepted");
    require(output.waitUntilEntered(), "blocking output was not entered");
    require(sender->send(Message {0xf0, 0x41, 0x02, 0xf7}), "second write was not accepted");
    require(sender->send(Message {0xf0, 0x41, 0x03, 0xf7}), "third write was not accepted");

    std::size_t discarded = 0;
    TimedCall canceller([&] { discarded = sender->cancel(); }, &output);
    require(!canceller.finishedWithin(50ms), "cancel abandoned the in-progress native write");
    output.release();
    require(canceller.finishedWithin(2s), "cancel did not finish after the output was released");
    canceller.join();

    require(discarded == 2, "cancel did not report the discarded writes");
    require(output.sent().size() == 1, "cancel delivered queued writes");
    require(!sender->flush(), "flush reported success after discarded writes");
    require(!sender->send(Message {0xf0, 0x41, 0x04, 0xf7}), "cancelled sender accepted a write");
    sender.reset();
}

void queueIsBoundedWithBackpressure() {
    BlockingOutput output;
    auto sender = std::make_unique<AsyncMidiSender>([&](const Message& message) { output.send(message); }, 2);
    ReleaseOnExit release {output};
    require(sender->send(Message {0xb1, 0x4a, 0x01}), "first write was not accepted");
    require(output.waitUntilEntered(), "blocking output was not entered");
    require(sender->send(Message {0xb1, 0x4a, 0x02}), "queued write 1 was not accepted");
    require(sender->send(Message {0xb1, 0x4a, 0x03}), "queued write 2 was not accepted");
    require(!sender->send(Message {0xb1, 0x4a, 0x04}), "full queue accepted another write");
    require(sender->rejectedFullCount() == 1, "rejected write was not counted");
    output.release();
    require(sender->flush(), "bounded queue did not drain");
    require(output.sent().size() == 3, "bounded queue lost an accepted write");
    sender.reset();
}

// R2 R18 counterpart: a failed device write is reported, not only via flush().
void failedWriteIsReported() {
    std::atomic<int> reports {0};
    AsyncMidiSender sender([](const Message&) { throw std::runtime_error("device write failed"); },
                           AsyncMidiSender::defaultMaxQueued, [&] { ++reports; });
    require(sender.send(Message {0xb1, 0x4a, 0x00}), "write was not accepted");
    require(!sender.flush(), "flush reported success for a failed write");
    for (int i = 0; i < 200 && reports.load() == 0; ++i) std::this_thread::sleep_for(5ms);
    require(reports.load() == 1, "failure function was not called exactly once");
    require(sender.failureCount() == 1, "failure was not counted");
}

void transportReportsWriteFailureAsDisconnect() {
    JuceMidiTransport transport;
    std::atomic<int> disconnects {0};
    transport.setDisconnectHandler([&] { ++disconnects; });
    require(transport.openWithSendFunctionForTesting([](const Message&) { throw std::runtime_error("driver failed"); }),
            "test transport did not open");
    require(transport.send(Message {0xb1, 0x4a, 0x10}), "write was not accepted");
    require(!transport.flush(), "flush hid the failed device write");
    for (int i = 0; i < 200 && disconnects.load() == 0; ++i) std::this_thread::sleep_for(5ms);
    require(disconnects.load() == 1, "failed device write was not reported as disconnect");
    transport.close();
}

} // namespace

int main() {
    try {
        juce::ScopedJuceInitialiser_GUI juce;
        fifoOrderIsPreserved();
        stopDrainsAcceptedWritesAndJoins();
        flushReportsFailedWrites();
        transportStaysResponsiveWhileOutputBlocks();
        reopenNeverReachesThePreviousOutput();
        cancelDiscardsQueuedWrites();
        queueIsBoundedWithBackpressure();
        failedWriteIsReported();
        transportReportsWriteFailureAsDisconnect();
        std::cout << "PASS async MIDI sender and transport lifecycle\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
