#pragma once

#include "ReadAllFeedback.h"
#include "studio/core/StateStore.h"
#include "tb3/engine/Tb3Engine.h"
#include "tb3/library/PatchLibrary.h"
#include "tb3/protocol/ProtocolMap.h"

#include <set>
#include <string>
#include <vector>

// AC06: the Send notification names verified blocks and values that cannot be
// read back separately. UI-only; derives everything from SendProgress and the
// StateStore and never changes send or verify semantics.
namespace tb3::ui {

// Values of a send snapshot that the device can only receive (CC/controller
// values without an RQ1 readback). After the send they stay WRITTEN.
inline std::vector<studio::core::ParameterId> unreadableSendValues(const protocol::ParameterRegistry& registry,
                                                                    const library::Patch& snapshot) {
    std::vector<studio::core::ParameterId> ids;
    for (const auto& parameter : registry.all()) {
        if (parameter.protocol != studio::core::ProtocolClass::Official || readableViaRq1(registry, parameter)) continue;
        if (snapshot.deviceData.performanceSnapshot.contains(parameter.id)
            || snapshot.deviceData.officialValues.contains(parameter.id))
            ids.push_back(parameter.id);
    }
    return ids;
}

struct SendFeedback {
    std::string status;       // one line for the transfer label
    std::string detail;       // names, for tooltip and log
    bool finished { false };  // dispatch done and every sent block verified or failed
    bool unconfirmed { false }; // incomplete, or at least one sent block is not confirmed: shown red
};

inline std::string blockName(protocol::BlockId id) {
    switch (id) {
        case protocol::BlockId::Patch: return "Patch";
        case protocol::BlockId::Distortion: return "Distortion";
        case protocol::BlockId::Efx1: return "EFX 1";
        case protocol::BlockId::Efx2: return "EFX 2";
        case protocol::BlockId::ExtendedLfo: return "LFO (Extended)";
        case protocol::BlockId::ExtendedVcf: return "VCF (Extended)";
    }
    return "?";
}

inline std::string joinNames(const std::vector<std::string>& names) {
    if (names.empty()) return "\xE2\x80\x93";
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) out += (i ? ", " : "") + names[i];
    return out;
}

// verifyAborted (H4 review, 17 Nov 2026): the connection ended after the dispatch while blocks
// still waited for their read-back. Those reads never come (the engine clears them on
// disconnect and a reconnect does not repeat them), so they are reported as unconfirmed
// instead of "verifying" for ever.
inline SendFeedback sendFeedback(const engine::SendProgress& progress, const protocol::ParameterRegistry& registry,
                                 const studio::core::StateStore& state,
                                 const std::vector<studio::core::ParameterId>& unreadable,
                                 bool verifyAborted = false) {
    std::vector<std::string> verified, differs, failed, waiting, aborted, notReadable;
    for (const auto block : progress.sentBlocks) {
        if (progress.verifiedBlocks.contains(block)) verified.push_back(blockName(block));
        else if (progress.verifyMismatchBlocks.contains(block)) differs.push_back(blockName(block));
        else if (progress.verifyFailedBlocks.contains(block)) failed.push_back(blockName(block));
        else if (verifyAborted) aborted.push_back(blockName(block));
        else waiting.push_back(blockName(block));
    }
    // Only values that really went out (WRITTEN) are named as "not readable back".
    for (const auto& id : unreadable)
        if (state.contains(id) && state.get(id).confidence == studio::core::Confidence::Written)
            notReadable.push_back(registry.byId(id).technicalName);

    SendFeedback feedback;
    const auto sent = std::to_string(progress.sentMessages) + "/" + std::to_string(progress.totalMessages) + " sent";
    if (progress.incomplete) {
        feedback.status = "Transfer incomplete \xC2\xB7 " + sent;
    } else {
        feedback.status = sent + " \xC2\xB7 " + std::to_string(verified.size()) + "/"
            + std::to_string(progress.sentBlocks.size()) + " blocks verified identical";
        if (!waiting.empty()) feedback.status += " (" + std::to_string(waiting.size()) + " verifying)";
        if (!differs.empty())
            feedback.status += " \xC2\xB7 " + std::to_string(differs.size()) + " DIFFERENT on device (read back != sent)";
        if (!failed.empty()) feedback.status += " \xC2\xB7 " + std::to_string(failed.size()) + " unconfirmed (verify failed)";
        if (!aborted.empty())
            feedback.status += " \xC2\xB7 " + std::to_string(aborted.size()) + " unconfirmed (verify aborted: disconnected)";
        feedback.status += " \xC2\xB7 " + std::to_string(notReadable.size()) + " values not readable back (not compared)";
    }
    feedback.finished = !progress.incomplete && progress.complete && waiting.empty();
    feedback.unconfirmed = progress.incomplete || !differs.empty() || !failed.empty() || !aborted.empty();
    feedback.detail = "Verified blocks (read back identical to the bytes sent): " + joinNames(verified)
        + "\nRead back DIFFERENT from the bytes sent: " + joinNames(differs)
        + "\nVerify pending: " + joinNames(waiting)
        + "\nVerify failed (unconfirmed): " + joinNames(failed)
        + "\nVerify aborted by disconnect (unconfirmed): " + joinNames(aborted)
        + "\nNot readable back, not compared, stay WRITTEN (" + std::to_string(notReadable.size()) + "): "
        + joinNames(notReadable);
    return feedback;
}

} // namespace tb3::ui
