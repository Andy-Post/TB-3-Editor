#include "PatternLabBridge.h"

namespace tb3::patternlab {

bool isKnownMessageType(const juce::String& type) {
    static const juce::StringArray types {"hello", "ready", "loadPattern", "savePattern", "generate",
                                          "play", "stop", "setPlaybackSource", "exportSMF", "importSMF", "error"};
    return types.contains(type);
}

namespace {
juce::String toJson(const juce::var& value) { return juce::JSON::toString(value, true); }

juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject();
    for (const auto& [name, value] : properties) o->setProperty(name, value);
    return juce::var(o);
}
} // namespace

Bridge::Bridge(Handler handler) : handler_(std::move(handler)) {}

Bridge::~Bridge() {
    // Shutdown: no completion of a dead view is ever called, no callback outlives the bridge.
    queue_.clear();
    for (auto& [id, entry] : outbound_)
        if (entry.callback) entry.callback(false, errorObject("HANDLER_ERROR", "Pattern Lab beendet"));
    outbound_.clear();
}

std::uint64_t Bridge::attachView(Emitter emitter) {
    if (emitter_) detachView(viewId_);
    emitter_ = std::move(emitter);
    viewId_ = nextViewId_++;
    return viewId_;
}

void Bridge::detachView(std::uint64_t viewId) {
    if (viewId != viewId_ || !emitter_) return;
    emitter_ = {};
    // Completions belong to the destroyed browser: dropped, never called.
    for (auto it = queue_.begin(); it != queue_.end();) {
        if (it->viewId == viewId) {
            ++droppedFromOldViews_;
            it = queue_.erase(it);
        } else {
            ++it;
        }
    }
    failOutbound("HANDLER_ERROR", "Ansicht geschlossen oder neu aufgebaut");
}

void Bridge::failOutbound(const juce::String& code, const juce::String& message) {
    auto pending = std::move(outbound_);
    outbound_.clear();
    for (auto& [id, entry] : pending)
        if (entry.callback) entry.callback(false, errorObject(code, message));
}

juce::var Bridge::salvageId(const juce::String& text) {
    const auto after = text.fromFirstOccurrenceOf("\"id\"", false, false);
    if (after.isEmpty()) return {};
    const auto colon = after.indexOfChar(':');
    if (colon < 0) return {};
    const auto rest = after.substring(colon + 1).trimStart();
    if (!rest.startsWithChar('"')) return {};
    const auto id = rest.substring(1).upToFirstOccurrenceOf("\"", false, false);
    if (id.isEmpty() || id.length() > 128) return {};
    return id;
}

juce::var Bridge::errorObject(const juce::String& code, const juce::String& message) {
    return object({{"code", code}, {"message", message}});
}

juce::String Bridge::okResponse(const juce::String& id, const juce::var& result) {
    return toJson(object({{"v", protocolVersion}, {"id", id}, {"ok", true}, {"result", result}}));
}

juce::String Bridge::errorResponse(const juce::var& id, const juce::String& code, const juce::String& message) {
    return toJson(object({{"v", protocolVersion}, {"id", id}, {"ok", false}, {"error", errorObject(code, message)}}));
}

void Bridge::receive(std::uint64_t viewId, const juce::String& text, Completion completion) {
    if (viewId != viewId_ || !emitter_) {
        ++droppedFromOldViews_;
        return; // the sending browser is gone; its completion must not be called
    }
    const auto answer = [&](const juce::var& id, const juce::String& code, const juce::String& message) {
        if (completion) completion(errorResponse(id, code, message));
    };
    if (text.getNumBytesAsUTF8() > maxMessageBytes) {
        answer(salvageId(text.substring(0, 4096)), "PAYLOAD_TOO_LARGE",
               juce::String::fromUTF8("Nachricht gr\xC3\xB6\xC3\x9F" "er als ")
                   + juce::String(static_cast<int>(maxMessageBytes)) + " Bytes");
        return;
    }
    juce::var parsed;
    if (const auto result = juce::JSON::parse(text, parsed); result.failed()) {
        answer(salvageId(text), "BAD_JSON", "JSON-Parsing fehlgeschlagen: " + result.getErrorMessage());
        return;
    }
    if (!parsed.isObject() || parsed.isArray()) {
        answer(salvageId(text), "BAD_SCHEMA", "Umschlag ist kein Objekt");
        return;
    }
    const auto version = parsed.getProperty("v", {});
    // REVIEW §3.3: every version other than the negotiated one is rejected.
    if (!(version.isInt() || version.isInt64() || version.isDouble()) || static_cast<double>(version) != protocolVersion) {
        answer(salvageId(text), "VERSION_MISMATCH",
               "Protokollversion " + version.toString() + juce::String::fromUTF8(" wird nicht unterst\xC3\xBCtzt (erwartet 1)"));
        return;
    }
    // A response to one of our requests: "ok" present, no "type".
    if (parsed.hasProperty("ok") && !parsed.hasProperty("type")) {
        handleResponse(parsed);
        if (completion) completion({}); // acknowledges the native call itself
        return;
    }
    const auto id = parsed.getProperty("id", {});
    if (!id.isString() || id.toString().isEmpty()) {
        answer({}, "BAD_SCHEMA", "id fehlt oder ist kein String");
        return;
    }
    const auto type = parsed.getProperty("type", {});
    if (!type.isString() || !isKnownMessageType(type.toString())) {
        answer(id, "UNKNOWN_TYPE", "Unbekannter Nachrichtentyp \"" + type.toString() + "\"");
        return;
    }
    if (queue_.size() >= maxQueuedRequests) {
        answer(id, "HANDLER_ERROR", "queue full");
        return;
    }
    queue_.push_back({viewId, id.toString(), type.toString(), parsed.getProperty("payload", {}), std::move(completion)});
}

std::size_t Bridge::pump() {
    if (pumping_) return 0;
    pumping_ = true;
    std::size_t handled = 0;
    while (!queue_.empty()) {
        auto next = std::move(queue_.front());
        queue_.pop_front();
        if (next.viewId != viewId_) {
            ++droppedFromOldViews_;
            continue;
        }
        juce::String response;
        try {
            if (!handler_) throw BridgeError("NOT_IMPLEMENTED", "Kein Handler");
            response = okResponse(next.id, handler_(next.type, next.payload));
        } catch (const BridgeError& error) {
            response = errorResponse(next.id, error.code(), error.text());
        } catch (const std::exception& error) {
            response = errorResponse(next.id, "HANDLER_ERROR", juce::String::fromUTF8(error.what()));
        }
        ++handled;
        // The handler may have replaced the view (recreate): then the completion is dead.
        if (next.viewId == viewId_ && next.completion) next.completion(response);
    }
    pumping_ = false;
    return handled;
}

void Bridge::handleResponse(const juce::var& envelope) {
    const auto id = envelope.getProperty("id", {}).toString();
    const auto it = outbound_.find(id);
    if (it == outbound_.end()) return; // late (timed out) or unknown: ignored
    auto entry = std::move(it->second);
    outbound_.erase(it);
    const bool ok = static_cast<bool>(envelope.getProperty("ok", false));
    if (entry.callback)
        entry.callback(ok, ok ? envelope.getProperty("result", {})
                              : (envelope.getProperty("error", {}).isObject()
                                     ? envelope.getProperty("error", {})
                                     : errorObject("BAD_SCHEMA", "Antwort ohne error-Objekt")));
}

void Bridge::request(const juce::String& type, const juce::var& payload, ResponseCallback callback,
                     Clock::time_point now) {
    if (!emitter_) {
        if (callback) callback(false, errorObject("HANDLER_ERROR", "Pattern Lab ist nicht geladen"));
        return;
    }
    const auto id = "n-" + juce::String(static_cast<juce::int64>(nextOutboundId_++));
    const auto text = toJson(object({{"v", protocolVersion}, {"id", id}, {"type", type}, {"payload", payload}}));
    if (text.getNumBytesAsUTF8() > maxMessageBytes) {
        if (callback) callback(false, errorObject("PAYLOAD_TOO_LARGE", juce::String::fromUTF8("Anfrage zu gro\xC3\x9F")));
        return;
    }
    outbound_[id] = {viewId_, std::move(callback), now + requestTimeout};
    if (!emitter_(text)) {
        auto entry = std::move(outbound_[id]);
        outbound_.erase(id);
        if (entry.callback) entry.callback(false, errorObject("HANDLER_ERROR", "Pattern Lab ist nicht sichtbar"));
    }
}

bool Bridge::emitEvent(const juce::String& event, const juce::var& payload) {
    if (!emitter_) return false;
    return emitter_(toJson(object({{"v", protocolVersion}, {"event", event}, {"payload", payload}})));
}

void Bridge::tick(Clock::time_point now) {
    std::vector<ResponseCallback> expired;
    for (auto it = outbound_.begin(); it != outbound_.end();) {
        if (it->second.deadline <= now) {
            ++timeouts_;
            expired.push_back(std::move(it->second.callback));
            it = outbound_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& callback : expired)
        if (callback) callback(false, errorObject("TIMEOUT", "Keine Antwort innerhalb von 2000 ms"));
}

} // namespace tb3::patternlab
