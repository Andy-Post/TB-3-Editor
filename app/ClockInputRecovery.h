#pragma once

// UX-007 F-01: decides when the clock input must be closed or opened again. The operating system
// can re-enumerate a USB device under the same port identifier; the handle opened before then stays
// "open" but never delivers another byte, and nothing reports that. Pure logic: no port, no timer.
// Rules:
//  - a delivering input is never touched;
//  - port gone from the list: close it; port listed but not open: open it, at most every retryMs;
//  - open but silent: open it again ONCE after a lost signal or a changed port list. A master that is
//    merely idle is therefore not reopened over and over, which could swallow its next Start (FA).
// Recovery only restores reception. It never arms, starts or sends anything.

#include <string>
#include <vector>

namespace tb3::ui {

class ClockInputRecovery {
public:
    enum class Action { None, Close, Open, Reopen };
    static constexpr double retryMs = 2000.0;
    static constexpr double silenceMs = 1000.0; // on top of ExternalClock::signalTimeout

    // Clock source internal, or no port chosen: forget everything.
    void reset() { *this = {}; }

    // inputs: identifiers of all listed MIDI inputs. listed/open: state of the chosen clock port.
    Action observe(const std::vector<std::string>& inputs, bool listed, bool open, bool signal, double nowMs) {
        if (known_ && inputs != inputs_) recheck_ = true;
        inputs_ = inputs;
        known_ = true;
        if (!listed) {
            silentSinceMs_ = -1.0;
            return open ? Action::Close : Action::None;
        }
        if (!open) {
            silentSinceMs_ = -1.0;
            if (nowMs - lastOpenMs_ < retryMs) return Action::None;
            lastOpenMs_ = nowMs;
            recheck_ = false; // a fresh handle
            return Action::Open;
        }
        if (signal) {
            recheck_ = true; // if this signal ends, the handle is checked once
            silentSinceMs_ = -1.0;
            return Action::None;
        }
        if (silentSinceMs_ < 0.0) silentSinceMs_ = nowMs;
        if (!recheck_ || nowMs - silentSinceMs_ < silenceMs) return Action::None;
        recheck_ = false;
        silentSinceMs_ = -1.0;
        lastOpenMs_ = nowMs;
        return Action::Reopen;
    }

private:
    std::vector<std::string> inputs_;
    bool known_ { false };
    bool recheck_ { false };
    double silentSinceMs_ { -1.0 };
    double lastOpenMs_ { -1.0e12 };
};

} // namespace tb3::ui
