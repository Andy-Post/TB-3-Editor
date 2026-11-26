#include "tb3/library/PatchLibrary.h"

#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <random>
#include <system_error>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#include <sstream>
#include <stdexcept>
#include <variant>

namespace tb3::library {
namespace {

std::string escape(std::string_view value) {
    std::string out;
    for (const char ch : value) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += ch; break;
        }
    }
    return out;
}

struct Json {
    using Object = std::map<std::string, Json>;
    using Array = std::vector<Json>;
    std::variant<std::nullptr_t, bool, int, std::string, Object, Array> value;

    const Object& object() const { return std::get<Object>(value); }
    const Array& array() const { return std::get<Array>(value); }
    const std::string& string() const { return std::get<std::string>(value); }
    int integer() const { return std::get<int>(value); }
    bool boolean() const { return std::get<bool>(value); }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view text) : text_(text) {}
    Json parse() {
        auto result = value();
        whitespace();
        if (position_ != text_.size()) fail("trailing data");
        return result;
    }

private:
    Json value() {
        whitespace();
        if (peek() == '{') return object();
        if (peek() == '[') return array();
        if (peek() == '"') return Json {string()};
        if (starts("true")) { position_ += 4; return Json {true}; }
        if (starts("false")) { position_ += 5; return Json {false}; }
        return Json {number()};
    }
    Json object() {
        expect('{');
        Json::Object result;
        whitespace();
        if (peek() == '}') { ++position_; return Json {result}; }
        while (true) {
            const auto key = string();
            expect(':');
            result.emplace(key, value());
            whitespace();
            if (peek() == '}') { ++position_; break; }
            expect(',');
        }
        return Json {result};
    }
    Json array() {
        expect('[');
        Json::Array result;
        whitespace();
        if (peek() == ']') { ++position_; return Json {result}; }
        while (true) {
            result.push_back(value());
            whitespace();
            if (peek() == ']') { ++position_; break; }
            expect(',');
        }
        return Json {result};
    }
    std::string string() {
        whitespace();
        expect('"');
        std::string result;
        while (position_ < text_.size()) {
            char ch = text_[position_++];
            if (ch == '"') return result;
            if (ch == '\\') {
                if (position_ >= text_.size()) fail("unterminated escape");
                ch = text_[position_++];
                switch (ch) {
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    case '\\': result += '\\'; break;
                    case '"': result += '"'; break;
                    default: fail("unsupported escape");
                }
            } else result += ch;
        }
        fail("unterminated string");
    }
    int number() {
        whitespace();
        const auto start = position_;
        if (peek() == '-') ++position_;
        while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        if (start == position_) fail("expected value");
        return std::stoi(std::string(text_.substr(start, position_ - start)));
    }
    void whitespace() { while (position_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[position_]))) ++position_; }
    char peek() { whitespace(); return position_ < text_.size() ? text_[position_] : '\0'; }
    bool starts(std::string_view token) const { return text_.substr(position_, token.size()) == token; }
    void expect(char expected) { whitespace(); if (position_ >= text_.size() || text_[position_++] != expected) fail("unexpected token"); }
    [[noreturn]] void fail(const char* message) const { throw std::invalid_argument(std::string("Invalid patch JSON: ") + message); }
    std::string_view text_;
    std::size_t position_ {};
};

const Json& field(const Json::Object& object, const std::string& key) {
    const auto it = object.find(key);
    if (it == object.end()) throw std::invalid_argument("Missing patch field: " + key);
    return it->second;
}

const Json* optionalField(const Json::Object& object, const std::string& key) {
    const auto it = object.find(key);
    return it == object.end() ? nullptr : &it->second;
}

void encodeMap(std::ostringstream& out, const std::map<core::ParameterId, int>& values) {
    out << '{';
    bool first = true;
    for (const auto& [id, value] : values) {
        if (!first) out << ',';
        first = false;
        out << '"' << escape(id) << "\":" << value;
    }
    out << '}';
}

std::map<core::ParameterId, int> decodeMap(const Json& json) {
    std::map<core::ParameterId, int> result;
    for (const auto& [id, value] : json.object()) result.emplace(id, value.integer());
    return result;
}

std::vector<std::uint8_t> parseHex(std::string_view value) {
    std::vector<std::uint8_t> result;
    std::istringstream input{std::string(value)};
    std::string token;
    // R2 F04/R13: strict lexing. Every token is exactly two hex digits and a
    // 7-bit MIDI data byte; no truncation of oversized tokens, no trailing junk.
    while (input >> token) {
        if (token.size() != 2 || !std::isxdigit(static_cast<unsigned char>(token[0]))
            || !std::isxdigit(static_cast<unsigned char>(token[1])))
            throw std::invalid_argument("Invalid raw byte token in patch: '" + token + "'");
        const auto byte = std::stoul(token, nullptr, 16);
        if (byte > 0x7f) throw std::invalid_argument("Raw patch byte exceeds 7-bit MIDI data: '" + token + "'");
        result.push_back(static_cast<std::uint8_t>(byte));
    }
    return result;
}

std::string safeId(std::string value) {
    if (value.empty()) throw std::invalid_argument("Patch id is empty");
    for (char& ch : value) if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_') ch = '-';
    return value;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

// Unique per process and call, so concurrent saves and several app instances
// never share a temporary file.
std::string uniqueSuffix() {
    static std::atomic<std::uint64_t> counter {0};
    static const std::uint64_t seed = [] {
        std::random_device device;
        return (static_cast<std::uint64_t>(device()) << 32) ^ device()
            ^ static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    }();
    std::ostringstream out;
    out << std::hex << seed << '-' << counter.fetch_add(1);
    return out.str();
}

std::FILE* openForWrite(const std::filesystem::path& path) {
#ifdef _WIN32
    std::FILE* file = nullptr;
    // "x": fail if the file exists, never write into someone else's temp file.
    if (_wfopen_s(&file, path.c_str(), L"wbx") != 0) return nullptr;
    return file;
#else
    return std::fopen(path.c_str(), "wbx");
#endif
}

bool commitToDisk(std::FILE* file) {
#ifdef _WIN32
    return _commit(_fileno(file)) == 0;
#else
    return ::fsync(fileno(file)) == 0;
#endif
}

bool readWholeFile(const std::filesystem::path& path, std::string& content) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::ostringstream text;
    text << file.rdbuf();
    if (file.bad()) return false;
    content = text.str();
    return true;
}

} // namespace

std::string PatchCodec::encode(const Patch& patch) {
    std::ostringstream out;
    out << "{\n  \"schema\":1,\n  \"metadata\":{"
        << "\"id\":\"" << escape(patch.metadata.id) << "\","
        << "\"name\":\"" << escape(patch.metadata.name) << "\","
        << "\"favorite\":" << (patch.metadata.favorite ? "true" : "false") << ','
        << "\"category\":\"" << escape(patch.metadata.category) << "\","
        << "\"notes\":\"" << escape(patch.metadata.notes) << "\","
        << "\"origin\":\"" << escape(patch.metadata.origin) << "\","
        << "\"createdAt\":\"" << escape(patch.metadata.createdAt) << "\","
        << "\"modifiedAt\":\"" << escape(patch.metadata.modifiedAt) << "\","
        << "\"tags\":[";
    bool first = true;
    for (const auto& tag : patch.metadata.tags) {
        if (!first) out << ',';
        first = false;
        out << '"' << escape(tag) << '"';
    }
    out << "]},\n  \"completeness\":\"" << (patch.completeness == Completeness::Complete ? "COMPLETE" : "PARTIAL") << "\",\n";
    out << "  \"official\":"; encodeMap(out, patch.deviceData.officialValues); out << ",\n";
    out << "  \"performance\":"; encodeMap(out, patch.deviceData.performanceSnapshot); out << ",\n";
    out << "  \"blocks\":{";
    first = true;
    for (const auto& [id, data] : patch.deviceData.rawBlocks) {
        if (!first) out << ',';
        first = false;
        out << '"' << protocol::toString(id) << "\":\"" << protocol::hex(data) << '"';
    }
    out << '}';
    if (patch.extended) {
        out << ",\n  \"extended\":{\"protocolVersion\":" << patch.extended->protocolVersion
            << ",\"values\":";
        encodeMap(out, patch.extended->values);
        out << '}';
    }
    out << "\n}\n";
    return out.str();
}

Patch PatchCodec::decode(std::string_view text) {
    const auto root = JsonParser(text).parse().object();
    if (field(root, "schema").integer() != 1) throw std::invalid_argument("Unsupported patch schema");
    Patch patch;
    const auto& metadata = field(root, "metadata").object();
    patch.metadata.id = field(metadata, "id").string();
    patch.metadata.name = field(metadata, "name").string();
    patch.metadata.favorite = field(metadata, "favorite").boolean();
    patch.metadata.category = field(metadata, "category").string();
    patch.metadata.notes = field(metadata, "notes").string();
    patch.metadata.origin = field(metadata, "origin").string();
    patch.metadata.createdAt = field(metadata, "createdAt").string();
    patch.metadata.modifiedAt = field(metadata, "modifiedAt").string();
    for (const auto& tag : field(metadata, "tags").array()) patch.metadata.tags.insert(tag.string());
    patch.completeness = field(root, "completeness").string() == "COMPLETE" ? Completeness::Complete : Completeness::Partial;
    patch.deviceData.officialValues = decodeMap(field(root, "official"));
    patch.deviceData.performanceSnapshot = decodeMap(field(root, "performance"));
    for (const auto& [name, data] : field(root, "blocks").object()) {
        protocol::BlockId id;
        if (name == "PATCH") id = protocol::BlockId::Patch;
        else if (name == "DISTORTION") id = protocol::BlockId::Distortion;
        else if (name == "EFX1") id = protocol::BlockId::Efx1;
        else if (name == "EFX2") id = protocol::BlockId::Efx2;
        else throw std::invalid_argument("Unknown patch block");
        patch.deviceData.rawBlocks[id] = parseHex(data.string());
        patch.deviceData.includedBlocks.insert(id);
    }
    if (const auto* extendedJson = optionalField(root, "extended")) {
        const auto& extendedObject = extendedJson->object();
        const int version = field(extendedObject, "protocolVersion").integer();
        if (version != extendedProtocolVersion)
            throw std::invalid_argument("Unsupported extended patch protocol version");
        patch.extended = ExtendedDeviceData {version, decodeMap(field(extendedObject, "values"))};
    }
    return patch;
}

std::string toString(SaveStage stage) {
    switch (stage) {
        case SaveStage::Prepare: return "prepare";
        case SaveStage::Open: return "open";
        case SaveStage::Write: return "write";
        case SaveStage::Flush: return "flush";
        case SaveStage::Close: return "close";
        case SaveStage::Verify: return "verify";
        case SaveStage::Replace: return "replace";
    }
    return "unknown";
}

SaveError::SaveError(SaveStage stage, std::filesystem::path target, const std::string& detail)
    : std::runtime_error("Save failed at " + toString(stage) + " for '" + target.filename().string() + "': " + detail),
      stage_(stage), target_(std::move(target)) {}

std::string RecoveryCodec::encode(const RecoverySnapshot& snapshot) {
    std::ostringstream out;
    out << "{\n  \"schema\":\"tb3-recovery\",\n  \"version\":" << snapshot.version << ",\n"
        << "  \"savedAt\":\"" << escape(snapshot.savedAt) << "\",\n"
        << "  \"extendedLayerEnabled\":" << (snapshot.extendedLayerEnabled ? "true" : "false") << ",\n"
        << "  \"referenceId\":\"" << escape(snapshot.referenceId) << "\",\n"
        << "  \"referenceName\":\"" << escape(snapshot.referenceName) << "\",\n"
        << "  \"parameters\":{";
    bool first = true;
    for (const auto& [id, parameter] : snapshot.parameters) {
        out << (first ? "\n    " : ",\n    ");
        first = false;
        out << '"' << escape(id) << "\":{\"working\":" << parameter.working
            << ",\"pending\":" << (parameter.pending ? "true" : "false");
        if (parameter.intended) out << ",\"intended\":" << *parameter.intended;
        if (parameter.reference) out << ",\"reference\":" << *parameter.reference;
        if (parameter.outsideReference)
            out << ",\"outsideReference\":true,\"dirty\":" << (parameter.dirty ? "true" : "false");
        out << '}';
    }
    out << "\n  }\n}\n";
    return out.str();
}

RecoverySnapshot RecoveryCodec::decode(std::string_view text) {
    const auto root = JsonParser(text).parse().object();
    if (field(root, "schema").string() != "tb3-recovery") throw std::invalid_argument("Not a TB-3 recovery file");
    RecoverySnapshot snapshot;
    snapshot.version = field(root, "version").integer();
    if (snapshot.version != recoverySchemaVersion) throw std::invalid_argument("Unsupported recovery schema version");
    snapshot.savedAt = field(root, "savedAt").string();
    snapshot.extendedLayerEnabled = field(root, "extendedLayerEnabled").boolean();
    snapshot.referenceId = field(root, "referenceId").string();
    snapshot.referenceName = field(root, "referenceName").string();
    for (const auto& [id, json] : field(root, "parameters").object()) {
        const auto& object = json.object();
        RecoveredParameter parameter;
        parameter.working = field(object, "working").integer();
        parameter.pending = field(object, "pending").boolean();
        if (const auto* intended = optionalField(object, "intended")) parameter.intended = intended->integer();
        if (const auto* reference = optionalField(object, "reference")) parameter.reference = reference->integer();
        if (const auto* outside = optionalField(object, "outsideReference")) parameter.outsideReference = outside->boolean();
        if (const auto* dirty = optionalField(object, "dirty")) parameter.dirty = dirty->boolean();
        if (parameter.pending && !parameter.intended)
            throw std::invalid_argument("Recovery entry " + id + " is pending without an intended value");
        snapshot.parameters.emplace(id, parameter);
    }
    return snapshot;
}

PatchLibrary::PatchLibrary(std::filesystem::path root) : root_(std::move(root)) {
    // Not fatal here: an unusable directory is reported by the first save as a
    // SaveError, and loading simply finds nothing.
    std::error_code ignored;
    std::filesystem::create_directories(root_, ignored);
}

void PatchLibrary::setFaultInjectorForTesting(SaveFaultInjector injector) { faultInjector_ = std::move(injector); }

// R2 F07: write into a fresh temporary file next to the target, check every I/O
// result, force the data to the device, read it back, and only then replace the
// target in one rename. Any failure leaves the previous target untouched and
// removes the temporary file. Durability limit: the file content is flushed
// (_commit/fsync) before the rename; the directory entry itself is not fsynced.
void PatchLibrary::writeAtomically(const std::filesystem::path& target, const std::string& content) {
    writeFileAtomically(target, content, faultInjector_);
}

void writeFileAtomically(const std::filesystem::path& target, const std::string& content,
                         const SaveFaultInjector& faultInjector) {
    const auto injected = [&](SaveStage stage) { return faultInjector && !faultInjector(stage); };
    const auto directory = target.parent_path();
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error || injected(SaveStage::Prepare) || !std::filesystem::is_directory(directory))
        throw SaveError(SaveStage::Prepare, target, error ? error.message() : "library directory unavailable");

    const auto temporary = directory / ("." + target.filename().string() + ".tmp-" + uniqueSuffix());
    const auto discard = [&] { std::error_code ignored; std::filesystem::remove(temporary, ignored); };
    const auto errnoText = [] { return std::generic_category().message(errno); };

    std::FILE* file = openForWrite(temporary);
    if (!file || injected(SaveStage::Open)) {
        const auto detail = file ? std::string("injected open failure") : errnoText();
        if (file) std::fclose(file);
        discard();
        throw SaveError(SaveStage::Open, target, detail);
    }
    const bool written = std::fwrite(content.data(), 1, content.size(), file) == content.size();
    if (!written || injected(SaveStage::Write)) {
        const auto detail = written ? std::string("injected write failure (e.g. volume full)") : errnoText();
        std::fclose(file);
        discard();
        throw SaveError(SaveStage::Write, target, detail);
    }
    const bool flushed = std::fflush(file) == 0 && commitToDisk(file);
    if (!flushed || injected(SaveStage::Flush)) {
        const auto detail = flushed ? std::string("injected flush failure") : errnoText();
        std::fclose(file);
        discard();
        throw SaveError(SaveStage::Flush, target, detail);
    }
    const bool closed = std::fclose(file) == 0;
    if (!closed || injected(SaveStage::Close)) {
        discard();
        throw SaveError(SaveStage::Close, target, closed ? std::string("injected close failure") : errnoText());
    }
    std::string readBack;
    const bool readable = readWholeFile(temporary, readBack);
    if (!readable || readBack != content || injected(SaveStage::Verify)) {
        discard();
        throw SaveError(SaveStage::Verify, target, readable ? "temporary file does not match the written content"
                                                            : "temporary file cannot be read back");
    }
    if (injected(SaveStage::Replace)) {
        discard();
        throw SaveError(SaveStage::Replace, target, "injected replace failure");
    }
    std::filesystem::rename(temporary, target, error); // replaces an existing file in one step
    if (error) {
        discard();
        throw SaveError(SaveStage::Replace, target, error.message());
    }
}

void PatchLibrary::save(const Patch& patch) {
    std::filesystem::path target;
    try {
        target = pathFor(patch.metadata.id);
    } catch (const std::exception& error) {
        throw SaveError(SaveStage::Prepare, root_, error.what());
    }
    writeAtomically(target, PatchCodec::encode(patch));
}

Patch PatchLibrary::load(const std::string& id) const {
    std::ifstream file(pathFor(id), std::ios::binary);
    if (!file) throw std::runtime_error("Cannot load patch");
    std::ostringstream text;
    text << file.rdbuf();
    return PatchCodec::decode(text.str());
}

std::vector<Patch> PatchLibrary::search(std::string_view text, std::optional<std::string> tag, bool favoritesOnly) const {
    return searchReport(text, std::move(tag), favoritesOnly).patches;
}

LibrarySearch PatchLibrary::searchReport(std::string_view text, std::optional<std::string> tag, bool favoritesOnly) const {
    LibrarySearch report;
    auto& result = report.patches;
    if (!std::filesystem::exists(root_)) return report;
    const auto query = lower(std::string(text));
    for (const auto& entry : std::filesystem::directory_iterator(root_)) {
        if (entry.path().extension() != ".tb3patch" || entry.path().filename() == "working-state.tb3patch") continue;
        try {
            std::ifstream file(entry.path(), std::ios::binary);
            if (!file) throw std::runtime_error("cannot open file");
            std::ostringstream body; body << file.rdbuf();
            auto patch = PatchCodec::decode(body.str());
            if (favoritesOnly && !patch.metadata.favorite) continue;
            if (tag && !patch.metadata.tags.contains(*tag)) continue;
            // E1/MVP: tags are searchable text too, otherwise they could be set but never found.
            std::string tagText;
            for (const auto& patchTag : patch.metadata.tags) tagText += " " + patchTag;
            const auto haystack = lower(patch.metadata.name + " " + patch.metadata.category + " " + patch.metadata.notes
                                        + tagText);
            if (!query.empty() && haystack.find(query) == std::string::npos) continue;
            result.push_back(std::move(patch));
        } catch (const std::exception& error) {
            report.unreadable.push_back({entry.path(), error.what()});
        }
    }
    std::sort(result.begin(), result.end(), [](const Patch& a, const Patch& b) { return a.metadata.name < b.metadata.name; });
    std::sort(report.unreadable.begin(), report.unreadable.end(),
              [](const auto& a, const auto& b) { return a.path.filename() < b.path.filename(); });
    return report;
}

void PatchLibrary::saveRecovery(const RecoverySnapshot& snapshot) {
    writeAtomically(recoveryPath(), RecoveryCodec::encode(snapshot));
    // The pre-C3 autosave is superseded; it must never act as a stale fallback
    // if the current recovery file is later quarantined.
    std::error_code ignored;
    std::filesystem::remove(legacyRecoveryPath(), ignored);
}

RecoveryLoad PatchLibrary::loadRecovery() {
    RecoveryLoad result;
    std::error_code error;
    const bool hasCurrent = std::filesystem::exists(recoveryPath(), error);
    const bool hasLegacy = std::filesystem::exists(legacyRecoveryPath(), error);
    if (!hasCurrent && !hasLegacy) return result;
    const auto file = hasCurrent ? recoveryPath() : legacyRecoveryPath();
    try {
        std::string text;
        if (!readWholeFile(file, text)) throw std::runtime_error("recovery file cannot be read");
        if (hasCurrent) {
            result.snapshot = RecoveryCodec::decode(text);
        } else {
            // Legacy autosave: values only. They become the local reference, as
            // before, but are never marked as observed or pending.
            const auto patch = PatchCodec::decode(text);
            RecoverySnapshot snapshot;
            snapshot.extendedLayerEnabled = patch.extended.has_value();
            const auto add = [&](const std::map<core::ParameterId, int>& values) {
                for (const auto& [id, value] : values) snapshot.parameters[id] = RecoveredParameter {value, std::nullopt, value, false};
            };
            add(patch.deviceData.officialValues);
            add(patch.deviceData.performanceSnapshot);
            if (patch.extended) add(patch.extended->values);
            result.snapshot = std::move(snapshot);
            result.legacy = true;
        }
        result.status = RecoveryStatus::Restored;
    } catch (const std::exception& failure) {
        result.status = RecoveryStatus::Corrupt;
        result.snapshot.reset();
        result.error = failure.what();
        result.quarantinedAs = quarantine(file);
    }
    return result;
}

std::filesystem::path PatchLibrary::quarantineRecovery() {
    std::error_code error;
    if (std::filesystem::exists(recoveryPath(), error)) return quarantine(recoveryPath());
    if (std::filesystem::exists(legacyRecoveryPath(), error)) return quarantine(legacyRecoveryPath());
    return {};
}

// Moves a defective file aside (never deletes it) so the next start is clean and
// the data stays available for diagnosis.
std::filesystem::path PatchLibrary::quarantine(const std::filesystem::path& file) { return quarantineFile(file); }

std::filesystem::path quarantineFile(const std::filesystem::path& file) {
    const auto stamp = std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    const auto aside = file.parent_path()
        / (file.stem().string() + ".corrupt-" + stamp + "-" + uniqueSuffix() + file.extension().string() + ".bad");
    std::error_code error;
    std::filesystem::rename(file, aside, error);
    return error ? std::filesystem::path {} : aside;
}

const std::filesystem::path& PatchLibrary::root() const { return root_; }
std::filesystem::path PatchLibrary::recoveryPath() const { return root_ / "working-state.tb3recovery"; }
std::filesystem::path PatchLibrary::legacyRecoveryPath() const { return root_ / "working-state.tb3patch"; }

RecoverySnapshot captureRecovery(const core::StateStore& state, const protocol::ParameterRegistry& registry,
                                 bool includeExtended, std::string referenceId, std::string referenceName) {
    RecoverySnapshot snapshot;
    snapshot.savedAt = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
        core::Clock::now().time_since_epoch()).count());
    snapshot.extendedLayerEnabled = includeExtended;
    snapshot.referenceId = std::move(referenceId);
    snapshot.referenceName = std::move(referenceName);
    for (const auto& parameter : registry.all()) {
        if (!state.contains(parameter.id)) continue;
        if (parameter.protocol != core::ProtocolClass::Official
            && !(includeExtended && registry.presentation(parameter, true) != core::CapabilityPresentation::Hidden))
            continue;
        const auto current = state.get(parameter.id);
        if (!current.workingValue) continue;
        RecoveredParameter recovered;
        recovered.working = *current.workingValue;
        recovered.reference = current.presetReferenceValue;
        recovered.outsideReference = current.outsideReference;
        recovered.dirty = current.dirty;
        // A change the device has not confirmed stays an intent across restart.
        recovered.pending = current.pending || current.conflict || current.confidence == core::Confidence::Written;
        if (recovered.pending) recovered.intended = current.intendedValue.value_or(*current.workingValue);
        snapshot.parameters.emplace(parameter.id, recovered);
    }
    return snapshot;
}

std::filesystem::path PatchLibrary::pathFor(const std::string& id) const {
    return root_ / (safeId(id) + ".tb3patch");
}

Patch capturePatch(const std::string& id, const std::string& name,
                   const core::StateStore& state,
                   const protocol::ParameterRegistry& registry,
                   bool includeExtended) {
    Patch patch;
    patch.metadata.id = id;
    patch.metadata.name = name;
    patch.metadata.origin = "Created in software";
    bool complete = true;
    for (const auto& parameter : registry.all()) {
        if (parameter.protocol != core::ProtocolClass::Official) {
            if (includeExtended
                && registry.presentation(parameter, true) != core::CapabilityPresentation::Hidden) {
                const auto value = state.get(parameter.id).workingValue;
                if (value) {
                    if (!patch.extended) patch.extended = ExtendedDeviceData {};
                    patch.extended->values[parameter.id] = *value;
                }
            }
            continue;
        }
        const auto value = state.get(parameter.id).workingValue;
        if (!value) { complete = false; continue; }
        if (parameter.cc) patch.deviceData.performanceSnapshot[parameter.id] = *value;
        else patch.deviceData.officialValues[parameter.id] = *value;
    }
    for (const auto& block : registry.blocks()) {
        bool all = true;
        for (const auto* parameter : registry.parametersIn(block.id))
            if (!state.get(parameter->id).workingValue) { all = false; break; }
        if (all) patch.deviceData.includedBlocks.insert(block.id);
    }
    patch.completeness = complete ? Completeness::Complete : Completeness::Partial;
    return patch;
}

std::vector<PatchDiff> compare(const Patch& patch, const core::StateStore& state,
                               bool includeExtended) {
    std::map<core::ParameterId, int> combined = patch.deviceData.officialValues;
    combined.insert(patch.deviceData.performanceSnapshot.begin(), patch.deviceData.performanceSnapshot.end());
    if (includeExtended && patch.extended)
        combined.insert(patch.extended->values.begin(), patch.extended->values.end());
    std::vector<PatchDiff> result;
    for (const auto& [id, patchValue] : combined) {
        if (!state.contains(id)) continue;
        const auto current = state.get(id);
        if (current.workingValue != std::optional<int>(patchValue))
            result.push_back({id, patchValue, current.workingValue, current.confidence});
    }
    return result;
}

} // namespace tb3::library
