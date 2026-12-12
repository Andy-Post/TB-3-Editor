#include "tb3/library/PatchLibrary.h"

#include "tb3/protocol/RolandCodec.h"

#include <algorithm>
#include <atomic>
#include <array>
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
#include <cstring>
#include <ctime>
#include <iomanip>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    static constexpr char hex[] = "0123456789abcdef";
                    out += "\\u00";
                    out += hex[(static_cast<unsigned char>(ch) >> 4) & 0xf];
                    out += hex[static_cast<unsigned char>(ch) & 0xf];
                } else out += ch;
                break;
        }
    }
    return out;
}

struct JsonNumber { std::string text; };

struct Json {
    using Object = std::map<std::string, Json>;
    using Array = std::vector<Json>;
    std::variant<std::nullptr_t, bool, JsonNumber, std::string, Object, Array> value;

    Object& object() { return std::get<Object>(value); }
    const Object& object() const { return std::get<Object>(value); }
    const Array& array() const { return std::get<Array>(value); }
    const std::string& string() const { return std::get<std::string>(value); }
    int integer() const {
        const auto& text = std::get<JsonNumber>(value).text;
        std::size_t used = 0;
        const int result = std::stoi(text, &used);
        if (used != text.size()) throw std::invalid_argument("Expected integer patch field");
        return result;
    }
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
        if (starts("null")) { position_ += 4; return Json {nullptr}; }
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
            if (!result.emplace(key, value()).second) fail("duplicate object key");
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
        const auto hex4 = [&] {
            if (position_ + 4 > text_.size()) fail("incomplete Unicode escape");
            unsigned value = 0;
            for (int i = 0; i < 4; ++i) {
                const char ch = text_[position_++];
                value <<= 4;
                if (ch >= '0' && ch <= '9') value += static_cast<unsigned>(ch - '0');
                else if (ch >= 'a' && ch <= 'f') value += static_cast<unsigned>(ch - 'a' + 10);
                else if (ch >= 'A' && ch <= 'F') value += static_cast<unsigned>(ch - 'A' + 10);
                else fail("invalid Unicode escape");
            }
            return value;
        };
        const auto appendUtf8 = [&](unsigned codepoint) {
            if (codepoint <= 0x7f) result += static_cast<char>(codepoint);
            else if (codepoint <= 0x7ff) {
                result += static_cast<char>(0xc0 | (codepoint >> 6));
                result += static_cast<char>(0x80 | (codepoint & 0x3f));
            } else if (codepoint <= 0xffff) {
                result += static_cast<char>(0xe0 | (codepoint >> 12));
                result += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
                result += static_cast<char>(0x80 | (codepoint & 0x3f));
            } else {
                result += static_cast<char>(0xf0 | (codepoint >> 18));
                result += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
                result += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
                result += static_cast<char>(0x80 | (codepoint & 0x3f));
            }
        };
        while (position_ < text_.size()) {
            const unsigned char ch = static_cast<unsigned char>(text_[position_++]);
            if (ch == '"') return result;
            if (ch < 0x20) fail("control byte in string");
            if (ch == '\\') {
                if (position_ >= text_.size()) fail("unterminated escape");
                const char escaped = text_[position_++];
                switch (escaped) {
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    case 'b': result += '\b'; break;
                    case 'f': result += '\f'; break;
                    case '\\': result += '\\'; break;
                    case '/': result += '/'; break;
                    case '"': result += '"'; break;
                    case 'u': {
                        unsigned codepoint = hex4();
                        if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
                            if (position_ + 2 > text_.size() || text_[position_] != '\\' || text_[position_ + 1] != 'u')
                                fail("unpaired high surrogate");
                            position_ += 2;
                            const unsigned low = hex4();
                            if (low < 0xdc00 || low > 0xdfff) fail("invalid low surrogate");
                            codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
                        } else if (codepoint >= 0xdc00 && codepoint <= 0xdfff) fail("unpaired low surrogate");
                        appendUtf8(codepoint);
                        break;
                    }
                    default: fail("unsupported escape");
                }
            } else result += static_cast<char>(ch);
        }
        fail("unterminated string");
    }
    JsonNumber number() {
        whitespace();
        const auto start = position_;
        if (peek() == '-') ++position_;
        if (position_ >= text_.size()) fail("expected value");
        if (text_[position_] == '0') ++position_;
        else {
            if (!std::isdigit(static_cast<unsigned char>(text_[position_]))) fail("expected value");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
        if (position_ < text_.size() && text_[position_] == '.') {
            ++position_;
            if (position_ >= text_.size() || !std::isdigit(static_cast<unsigned char>(text_[position_]))) fail("invalid fraction");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
        if (position_ < text_.size() && (text_[position_] == 'e' || text_[position_] == 'E')) {
            ++position_;
            if (position_ < text_.size() && (text_[position_] == '+' || text_[position_] == '-')) ++position_;
            if (position_ >= text_.size() || !std::isdigit(static_cast<unsigned char>(text_[position_]))) fail("invalid exponent");
            while (position_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[position_]))) ++position_;
        }
        return {std::string(text_.substr(start, position_ - start))};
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

void encodeJson(std::ostringstream& out, const Json& json) {
    if (std::holds_alternative<std::nullptr_t>(json.value)) out << "null";
    else if (const auto* boolean = std::get_if<bool>(&json.value)) out << (*boolean ? "true" : "false");
    else if (const auto* number = std::get_if<JsonNumber>(&json.value)) out << number->text;
    else if (const auto* string = std::get_if<std::string>(&json.value)) out << '"' << escape(*string) << '"';
    else if (const auto* array = std::get_if<Json::Array>(&json.value)) {
        out << '[';
        bool first = true;
        for (const auto& item : *array) {
            if (!first) out << ',';
            first = false;
            encodeJson(out, item);
        }
        out << ']';
    } else {
        out << '{';
        bool first = true;
        for (const auto& [key, item] : std::get<Json::Object>(json.value)) {
            if (!first) out << ',';
            first = false;
            out << '"' << escape(key) << "\":";
            encodeJson(out, item);
        }
        out << '}';
    }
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
std::string utcTimestamp() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm utc {};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char buffer[32] {};
    std::strftime(buffer, sizeof buffer, "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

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

std::uint32_t rotateRight(std::uint32_t value, unsigned bits) { return (value >> bits) | (value << (32 - bits)); }

std::string sha256(std::string_view input) {
    static constexpr std::array<std::uint32_t, 64> constants {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::vector<std::uint8_t> bytes(input.begin(), input.end());
    const std::uint64_t bitLength = static_cast<std::uint64_t>(bytes.size()) * 8;
    bytes.push_back(0x80);
    while (bytes.size() % 64 != 56) bytes.push_back(0);
    for (int shift = 56; shift >= 0; shift -= 8) bytes.push_back(static_cast<std::uint8_t>(bitLength >> shift));
    std::array<std::uint32_t, 8> hash {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    for (std::size_t offset = 0; offset < bytes.size(); offset += 64) {
        std::array<std::uint32_t, 64> words {};
        for (std::size_t i = 0; i < 16; ++i) {
            const auto* p = bytes.data() + offset + i * 4;
            words[i] = (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16)
                | (static_cast<std::uint32_t>(p[2]) << 8) | p[3];
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const auto s0 = rotateRight(words[i-15], 7) ^ rotateRight(words[i-15], 18) ^ (words[i-15] >> 3);
            const auto s1 = rotateRight(words[i-2], 17) ^ rotateRight(words[i-2], 19) ^ (words[i-2] >> 10);
            words[i] = words[i-16] + s0 + words[i-7] + s1;
        }
        auto [a,b,c,d,e,f,g,h] = hash;
        for (std::size_t i = 0; i < 64; ++i) {
            const auto sum1 = rotateRight(e,6) ^ rotateRight(e,11) ^ rotateRight(e,25);
            const auto choice = (e & f) ^ (~e & g);
            const auto temp1 = h + sum1 + choice + constants[i] + words[i];
            const auto sum0 = rotateRight(a,2) ^ rotateRight(a,13) ^ rotateRight(a,22);
            const auto majority = (a & b) ^ (a & c) ^ (b & c);
            const auto temp2 = sum0 + majority;
            h=g; g=f; f=e; e=d+temp1; d=c; c=b; b=a; a=temp1+temp2;
        }
        for (std::size_t i = 0; i < 8; ++i) hash[i] += std::array{a,b,c,d,e,f,g,h}[i];
    }
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const auto word : hash) out << std::setw(8) << word;
    return out.str();
}

std::filesystem::path canonicalRoot(const std::filesystem::path& root) {
    std::error_code error;
    auto canonical = std::filesystem::weakly_canonical(root, error);
    if (error) throw SaveError(SaveStage::Prepare, root, error.message());
    return canonical;
}

bool hasReparsePoint(const std::filesystem::path& path) {
#ifdef _WIN32
    const auto attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
    std::error_code error;
    return std::filesystem::is_symlink(path, error);
#endif
}

std::string readSecureFile(const std::filesystem::path& root, const std::filesystem::path& candidate) {
    std::error_code error;
    const auto canonical = std::filesystem::canonical(candidate, error);
    if (error) throw std::runtime_error("Library source no longer exists: " + candidate.filename().string());
    if (canonical.parent_path() != canonicalRoot(root) || hasReparsePoint(candidate)
        || candidate.filename() == "working-state.tb3patch" || !std::filesystem::is_regular_file(canonical)
        || candidate.extension() != ".tb3patch")
        throw std::runtime_error("Library source is outside the library, reserved, or not a regular file");
    std::string content;
    if (!readWholeFile(canonical, content)) throw std::runtime_error("Library source cannot be read");
    return content;
}

} // namespace

std::string sha256Hex(std::string_view input) { return sha256(input); }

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
    if (patch.deviceData.effectAssignment)
        out << ",\n  \"effectAssignment\":" << static_cast<int>(*patch.deviceData.effectAssignment);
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
    if (const auto* assignment = optionalField(root, "effectAssignment")) {
        const int id = assignment->integer();
        if (id < 0 || id > 255) throw std::invalid_argument("EFFECT assignment out of range");
        patch.deviceData.effectAssignment = static_cast<std::uint8_t>(id);
    }
    if (const auto* extendedJson = optionalField(root, "extended")) {
        const auto& extendedObject = extendedJson->object();
        const int version = field(extendedObject, "protocolVersion").integer();
        if (version != extendedProtocolVersion)
            throw std::invalid_argument("Unsupported extended patch protocol version");
        patch.extended = ExtendedDeviceData {version, decodeMap(field(extendedObject, "values"))};
    }
    patch.sourceJson = std::string(text);
    return patch;
}

std::string PatchCodec::encodeWithMetadata(const Patch& patch, const PatchMetadata& metadata) {
    if (patch.sourceJson.empty()) {
        auto copy = patch;
        copy.metadata = metadata;
        copy.sourceJson.clear();
        return encode(copy);
    }
    auto root = JsonParser(patch.sourceJson).parse();
    auto& rootObject = root.object();
    auto& metadataObject = rootObject.at("metadata").object();
    const auto set = [&](const std::string& key, const std::string& value) { metadataObject[key] = Json {value}; };
    set("id", metadata.id);
    set("name", metadata.name);
    metadataObject["favorite"] = Json {metadata.favorite};
    set("category", metadata.category);
    set("notes", metadata.notes);
    set("origin", metadata.origin);
    set("createdAt", metadata.createdAt);
    set("modifiedAt", metadata.modifiedAt);
    Json::Array tags;
    for (const auto& tag : metadata.tags) tags.push_back(Json {tag});
    metadataObject["tags"] = Json {std::move(tags)};
    std::ostringstream out;
    encodeJson(out, root);
    out << '\n';
    return out.str();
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
        << "  \"referenceFile\":\"" << escape(snapshot.referenceFile) << "\",\n"
        << "  \"referenceDigest\":\"" << escape(snapshot.referenceDigest) << "\",\n"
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
    if (const auto* file = optionalField(root, "referenceFile")) snapshot.referenceFile = file->string();
    if (const auto* digest = optionalField(root, "referenceDigest")) snapshot.referenceDigest = digest->string();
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
void writeFileImpl(const std::filesystem::path& target, const std::string& content,
                   const SaveFaultInjector& faultInjector, bool replaceExisting,
                   const CommitObserver& commitObserver, const std::string& expectedDigest);

void PatchLibrary::writeAtomically(const std::filesystem::path& target, const std::string& content,
                                   const std::string& expectedDigest) {
    writeFileImpl(target, content, faultInjector_, true, commitObserver_, expectedDigest);
}

void writeFileImpl(const std::filesystem::path& target, const std::string& content,
                   const SaveFaultInjector& faultInjector, bool replaceExisting,
                   const CommitObserver& commitObserver, const std::string& expectedDigest = {}) {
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
    if (commitObserver) commitObserver(target);
    if (replaceExisting && !expectedDigest.empty()) {
        std::string current;
        if (!readWholeFile(target, current) || sha256(current) != expectedDigest) {
            discard();
            throw SaveError(SaveStage::Replace, target, "target changed before the atomic commit");
        }
    }
    if (replaceExisting) {
        std::filesystem::rename(temporary, target, error);
    } else {
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH))
            error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
#else
        std::filesystem::create_hard_link(temporary, target, error);
        if (!error) std::filesystem::remove(temporary, error);
#endif
    }
    if (error) {
        discard();
        throw SaveError(SaveStage::Replace, target, error.message());
    }
}

void writeFileAtomically(const std::filesystem::path& target, const std::string& content,
                         const SaveFaultInjector& faultInjector) {
    writeFileImpl(target, content, faultInjector, true, {});
}

void writeFileNoClobber(const std::filesystem::path& target, const std::string& content,
                        const SaveFaultInjector& faultInjector, const CommitObserver& commitObserver = {}) {
    writeFileImpl(target, content, faultInjector, false, commitObserver);
}

void PatchLibrary::save(const Patch& patch) {
    std::filesystem::path target;
    try {
        target = pathFor(patch.metadata.id);
    } catch (const std::exception& error) {
        throw SaveError(SaveStage::Prepare, root_, error.what());
    }
    writeFileNoClobber(target, PatchCodec::encode(patch), faultInjector_, commitObserver_);
}

Patch PatchLibrary::load(const std::string& id) const {
    std::ifstream file(pathFor(id), std::ios::binary);
    if (!file) throw std::runtime_error("Cannot load patch");
    std::ostringstream text;
    text << file.rdbuf();
    return PatchCodec::decode(text.str());
}

LibraryEntry PatchLibrary::verify(const std::filesystem::path& sourcePath, const std::string& expectedDigest) const {
    const auto content = readSecureFile(root_, sourcePath);
    const auto digest = sha256(content);
    if (!expectedDigest.empty() && digest != expectedDigest)
        throw std::runtime_error("Library source changed externally; save as a new patch instead");
    return {PatchCodec::decode(content), std::filesystem::canonical(sourcePath), digest};
}

LibraryEntry PatchLibrary::create(Patch patch) {
    patch.sourceJson.clear();
    // UX-002: every new file carries its creation time, so equally named presets stay distinguishable.
    if (patch.metadata.createdAt.empty()) patch.metadata.createdAt = utcTimestamp();
    if (patch.metadata.modifiedAt.empty()) patch.metadata.modifiedAt = patch.metadata.createdAt;
    for (int attempt = 0; attempt < 32; ++attempt) {
        patch.metadata.id = "patch-" + uniqueSuffix();
        const auto target = root_ / (patch.metadata.id + ".tb3patch");
        try {
            writeFileNoClobber(target, PatchCodec::encode(patch), faultInjector_, commitObserver_);
            return verify(target, {});
        } catch (const SaveError& error) {
            if (error.stage() != SaveStage::Replace || !std::filesystem::exists(target)) throw;
        }
    }
    throw SaveError(SaveStage::Replace, root_, "could not allocate a free patch id");
}

LibraryEntry PatchLibrary::duplicate(const LibraryEntry& expected, const std::string& newName) {
    const auto verified = verify(expected.sourcePath, expected.digest);
    auto metadata = verified.patch.metadata;
    metadata.name = newName.empty() ? metadata.name + " Copy" : newName;
    for (int attempt = 0; attempt < 32; ++attempt) {
        metadata.id = "patch-" + uniqueSuffix();
        const auto target = root_ / (metadata.id + ".tb3patch");
        try {
            writeFileNoClobber(target, PatchCodec::encodeWithMetadata(verified.patch, metadata), faultInjector_, commitObserver_);
            return verify(target, {});
        } catch (const SaveError& error) {
            if (error.stage() != SaveStage::Replace || !std::filesystem::exists(target)) throw;
        }
    }
    throw SaveError(SaveStage::Replace, root_, "could not allocate a free duplicate id");
}

TrashEntry PatchLibrary::backupToTrash(const LibraryEntry& expected, const std::string& content) {
    const auto trashRoot = root_ / "Trash";
    std::filesystem::create_directories(trashRoot);
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto directory = trashRoot / uniqueSuffix();
        std::error_code error;
        if (!std::filesystem::create_directory(directory, error)) continue;
        const auto target = directory / expected.sourcePath.filename();
        try {
            writeFileNoClobber(target, content, faultInjector_, commitObserver_);
        } catch (...) {
            std::filesystem::remove_all(directory, error);
            std::filesystem::remove(trashRoot, error); // only removes an empty directory
            throw;
        }
        return {target, expected.sourcePath, expected.sourcePath.filename().string(), sha256(content)};
    }
    std::error_code error;
    std::filesystem::remove(trashRoot, error);
    throw SaveError(SaveStage::Prepare, trashRoot, "could not allocate a trash entry");
}

LibraryEntry PatchLibrary::replaceBytes(const LibraryEntry& expected, const std::string& content) {
    auto verified = verify(expected.sourcePath, expected.digest);
    std::string oldContent;
    if (!readWholeFile(verified.sourcePath, oldContent) || sha256(oldContent) != verified.digest)
        throw std::runtime_error("Expected library version could not be verified");
    backupToTrash(verified, oldContent);
    verified = verify(expected.sourcePath, expected.digest);
    writeAtomically(verified.sourcePath, content, verified.digest);
    return verify(verified.sourcePath, {});
}

LibraryEntry PatchLibrary::replace(const LibraryEntry& expected, const Patch& patch) {
    auto content = patch;
    content.sourceJson.clear();
    return replaceBytes(expected, PatchCodec::encode(content));
}

LibraryEntry PatchLibrary::updateMetadata(const LibraryEntry& expected, const PatchMetadata& metadata) {
    const auto verified = verify(expected.sourcePath, expected.digest);
    return replaceBytes(verified, PatchCodec::encodeWithMetadata(verified.patch, metadata));
}

TrashEntry PatchLibrary::moveToTrash(const LibraryEntry& expected) {
    const auto verified = verify(expected.sourcePath, expected.digest);
    std::string content;
    if (!readWholeFile(verified.sourcePath, content)) throw std::runtime_error("Library source cannot be read");
    const auto trashRoot = root_ / "Trash";
    std::filesystem::create_directories(trashRoot);
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto directory = trashRoot / uniqueSuffix();
        std::error_code error;
        if (!std::filesystem::create_directory(directory, error)) continue;
        const auto target = directory / verified.sourcePath.filename();
        std::filesystem::rename(verified.sourcePath, target, error);
        if (error) {
            std::filesystem::remove(directory, error);
            throw SaveError(SaveStage::Replace, verified.sourcePath, "move to trash failed");
        }
        std::string moved;
        if (!readWholeFile(target, moved) || sha256(moved) != verified.digest) {
            std::filesystem::rename(target, verified.sourcePath, error);
            throw SaveError(SaveStage::Verify, target, "trashed bytes failed verification");
        }
        return {target, verified.sourcePath, verified.sourcePath.filename().string(), verified.digest};
    }
    throw SaveError(SaveStage::Prepare, trashRoot, "could not allocate a trash entry");
}

std::vector<TrashEntry> PatchLibrary::trash() const {
    std::vector<TrashEntry> result;
    const auto trashRoot = root_ / "Trash";
    std::error_code error;
    if (!std::filesystem::is_directory(trashRoot, error)) return result;
    for (const auto& directory : std::filesystem::directory_iterator(trashRoot)) {
        if (!directory.is_directory() || hasReparsePoint(directory.path())) continue;
        for (const auto& file : std::filesystem::directory_iterator(directory.path())) {
            if (file.path().extension() != ".tb3patch" || hasReparsePoint(file.path())) continue;
            std::string content;
            if (!readWholeFile(file.path(), content)) continue;
            result.push_back({file.path(), root_ / file.path().filename(), file.path().filename().string(), sha256(content)});
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
    return result;
}

LibraryEntry PatchLibrary::restore(const TrashEntry& entry, RestoreConflict conflict) {
    std::error_code error;
    const auto canonicalTrash = std::filesystem::weakly_canonical(root_ / "Trash", error);
    const auto canonicalSource = std::filesystem::canonical(entry.path, error);
    if (error || canonicalSource.parent_path().parent_path() != canonicalTrash || hasReparsePoint(entry.path))
        throw std::runtime_error("Trash entry is invalid");
    std::string content;
    if (!readWholeFile(canonicalSource, content) || sha256(content) != entry.digest)
        throw std::runtime_error("Trash entry changed; restore aborted");
    auto target = root_ / entry.originalName;
    if (std::filesystem::exists(target)) {
        if (conflict == RestoreConflict::Abort) throw std::runtime_error("Original filename exists; restore aborted, both files kept");
        for (int attempt = 0; attempt < 32; ++attempt) {
            const auto candidate = root_ / (target.stem().string() + "-restored-" + uniqueSuffix() + target.extension().string());
            if (!std::filesystem::exists(candidate)) { target = candidate; break; }
        }
    }
    writeFileNoClobber(target, content, faultInjector_, commitObserver_);
    const auto restored = verify(target, entry.digest);
    std::filesystem::remove(canonicalSource, error);
    if (error) throw SaveError(SaveStage::Replace, canonicalSource, "restored copy is safe, but the trash entry could not be removed");
    return restored;
}

std::vector<Patch> PatchLibrary::search(std::string_view text, std::optional<std::string> tag, bool favoritesOnly) const {
    return searchReport(text, std::move(tag), favoritesOnly).patches;
}

LibrarySearch PatchLibrary::searchReport(std::string_view text, std::optional<std::string> tag, bool favoritesOnly) const {
    LibrarySearch report;
    if (!std::filesystem::exists(root_)) return report;
    const auto query = lower(std::string(text));
    for (const auto& entry : std::filesystem::directory_iterator(root_)) {
        if (lower(entry.path().extension().string()) != ".tb3patch" || entry.path().filename() == "working-state.tb3patch") continue;
        try {
            if (hasReparsePoint(entry.path())) throw std::runtime_error("reparse/symlink patch files are not accepted");
            const auto content = readSecureFile(root_, entry.path());
            auto patch = PatchCodec::decode(content);
            if (favoritesOnly && !patch.metadata.favorite) continue;
            if (tag && !patch.metadata.tags.contains(*tag)) continue;
            std::string tagText;
            for (const auto& patchTag : patch.metadata.tags) tagText += " " + patchTag;
            const auto haystack = lower(patch.metadata.name + " " + patch.metadata.category + " " + patch.metadata.notes
                                        + tagText);
            if (!query.empty() && haystack.find(query) == std::string::npos) continue;
            report.entries.push_back({patch, std::filesystem::canonical(entry.path()), sha256(content)});
        } catch (const std::exception& error) {
            report.unreadable.push_back({entry.path(), error.what()});
        }
    }
    std::sort(report.entries.begin(), report.entries.end(), [](const auto& a, const auto& b) {
        if (a.patch.metadata.name != b.patch.metadata.name) return a.patch.metadata.name < b.patch.metadata.name;
        return a.sourcePath < b.sourcePath;
    });
    for (const auto& entry : report.entries) report.patches.push_back(entry.patch);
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
                                 bool includeExtended, std::string referenceId, std::string referenceName,
                                 std::string referenceFile, std::string referenceDigest) {
    RecoverySnapshot snapshot;
    snapshot.savedAt = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
        core::Clock::now().time_since_epoch()).count());
    snapshot.extendedLayerEnabled = includeExtended;
    snapshot.referenceId = std::move(referenceId);
    snapshot.referenceName = std::move(referenceName);
    snapshot.referenceFile = std::move(referenceFile);
    snapshot.referenceDigest = std::move(referenceDigest);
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
        if (protocol::deviceOutputOnly(parameter)) continue; // sequencer output, not part of the sound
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
