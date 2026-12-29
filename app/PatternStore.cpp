#include "PatternStore.h"

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace tb3::patternlab {

namespace {
bool isNumber(const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); }
bool isInteger(const juce::var& v) {
    if (v.isInt() || v.isInt64()) return true;
    if (!v.isDouble()) return false;
    const double d = v;
    return std::isfinite(d) && std::floor(d) == d;
}
juce::String n(int value) { return juce::String(value); }

juce::String normalizedPath(const std::filesystem::path& path) {
    std::error_code error;
    const auto absolute = std::filesystem::absolute(path, error);
    if (error) throw std::runtime_error("Pattern-Pfad kann nicht aufgeloest werden: " + error.message());
    auto text = juce::String(absolute.lexically_normal().wstring().c_str());
#ifdef _WIN32
    text = text.toLowerCase();
#endif
    return text;
}
} // namespace

std::optional<juce::String> validateDto(const juce::var& dto) {
    using namespace tb3::pattern;
    if (!dto.isObject() || dto.isArray()) return juce::String("DTO ist kein Objekt");
    if (dto.getProperty("format", {}).toString() != "apl-pattern")
        return "format muss \"apl-pattern\" sein, ist \"" + dto.getProperty("format", {}).toString() + "\"";
    const auto version = dto.getProperty("version", {});
    if (!isInteger(version) || static_cast<int>(version) != 1) return "version muss 1 sein, ist " + version.toString();
    const auto steps = dto.getProperty("steps", {});
    if (!steps.isArray()) return juce::String("steps fehlt oder ist kein Array");
    const int count = steps.size();
    if (count < minPatternLength || count > maxPatternLength)
        return "steps: " + n(count) + juce::String::fromUTF8(" au\xC3\x9F" "erhalb 1\xE2\x80\xA6" "64");
    const auto spb = dto.getProperty("stepsPerBeat", {});
    if (!spb.isVoid() && (!isInteger(spb) || static_cast<int>(spb) < minStepsPerBeat || static_cast<int>(spb) > maxStepsPerBeat))
        return juce::String::fromUTF8("stepsPerBeat au\xC3\x9F" "erhalb 1\xE2\x80\xA6" "16");
    for (int i = 0; i < count; ++i) {
        const auto step = steps[i];
        if (!step.isObject()) return "Step " + n(i + 1) + " ist kein Objekt";
        const auto e = step.getProperty("e", {}).toString();
        if (!step.getProperty("e", {}).isString() || (e != "n" && e != "t" && e != "r"))
            return "Step " + n(i + 1) + ": e muss n/t/r sein";
        const auto p = step.getProperty("p", {});
        if (!isInteger(p) || static_cast<int>(p) < 0 || static_cast<int>(p) > 127)
            return "Step " + n(i + 1) + juce::String::fromUTF8(": p (Note) au\xC3\x9F" "erhalb 0\xE2\x80\xA6" "127");
    }
    const auto tempo = dto.getProperty("tempo", {});
    if (!tempo.isVoid() && (!isNumber(tempo) || !(static_cast<double>(tempo) > 0.0) || static_cast<double>(tempo) > maxTempoBpm))
        return juce::String("tempo muss eine Zahl in (0, 1000] sein");
    return std::nullopt;
}

tb3::pattern::PatternData toPatternData(const juce::var& dto) {
    tb3::pattern::PatternData data;
    const auto steps = dto.getProperty("steps", {});
    for (int i = 0; i < steps.size(); ++i) {
        const auto step = steps[i];
        tb3::pattern::PatternStep s;
        s.e = step.getProperty("e", "r").toString()[0] == 'n' ? 'n' : step.getProperty("e", "r").toString()[0] == 't' ? 't' : 'r';
        s.p = static_cast<int>(step.getProperty("p", 36));
        s.a = step.getProperty("a", false).isBool() && static_cast<bool>(step.getProperty("a", false));
        s.s = step.getProperty("s", false).isBool() && static_cast<bool>(step.getProperty("s", false));
        data.steps.push_back(s);
    }
    const auto spb = dto.getProperty("stepsPerBeat", {});
    data.stepsPerBeat = spb.isVoid() ? 4 : static_cast<int>(spb);
    const auto tempo = dto.getProperty("tempo", {});
    data.tempoBpm = tempo.isVoid() ? tb3::pattern::defaultTempoBpm : static_cast<double>(tempo);
    return data;
}

PatternStore::PatternStore(std::filesystem::path directory) : directory_(std::move(directory)) {
    std::error_code ignored;
    std::filesystem::create_directories(directory_, ignored);
}

juce::String PatternStore::encode(const juce::var& dto) {
    return encode(dto, {}, "A", "A");
}

juce::String PatternStore::encode(const juce::var& dto, const juce::var& candidate, const juce::String& slot, const juce::String& source) {
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "tb3-pattern-project");
    root->setProperty("version", 2);
    root->setProperty("savedAt", juce::Time::getCurrentTime().toISO8601(true));
    root->setProperty("pattern", dto);
    root->setProperty("candidatePattern", candidate);
    root->setProperty("slot", slot);
    root->setProperty("source", source);
    return juce::JSON::toString(juce::var(root), false) + "\n";
}

LoadResult PatternStore::decodeProject(const juce::String& text) {
    juce::var parsed;
    if (juce::JSON::parse(text, parsed).failed() || !parsed.isObject())
        throw std::runtime_error("Pattern-Datei ist kein JSON-Objekt");
    if (parsed.getProperty("format", {}).toString() != "tb3-pattern-project")
        throw std::runtime_error("Pattern-Datei hat ein unbekanntes Format");
    const int version = static_cast<int>(parsed.getProperty("version", 0));
    if (version != 1 && version != 2)
        throw std::runtime_error("Pattern-Datei hat eine nicht unterstuetzte Version");
    LoadResult result;
    result.status = LoadStatus::Loaded;
    result.dto = parsed.getProperty("pattern", {});
    if (const auto problem = validateDto(result.dto)) throw std::runtime_error(problem->toStdString());
    if (version == 2) {
        result.candidateDto = parsed.getProperty("candidatePattern", {});
        if (!result.candidateDto.isVoid()) {
            if (const auto problem = validateDto(result.candidateDto)) throw std::runtime_error("Kandidat: " + problem->toStdString());
        } else {
            result.candidateDto = juce::var();
        }
        result.playbackSlot = parsed.getProperty("slot", "A").toString();
        result.playbackSource = parsed.getProperty("source", result.playbackSlot).toString();
        if ((result.playbackSlot != "A" && result.playbackSlot != "B")
            || (result.playbackSource != "TB3" && result.playbackSource != "A" && result.playbackSource != "B"))
            throw std::runtime_error("Pattern-Datei enthaelt eine ungueltige Wiedergabequelle");
        if (result.playbackSlot == "B" && result.candidateDto.isVoid()) result.playbackSlot = "A";
        if (result.playbackSource == "B" && result.candidateDto.isVoid()) result.playbackSource = "A";
    }
    return result;
}

juce::var PatternStore::decode(const juce::String& text) {
    return decodeProject(text).dto;
}

juce::String PatternStore::encodeNamed(const juce::var& dto, const juce::String& slot) {
    if (const auto problem = validateDto(dto)) throw std::invalid_argument(problem->toStdString());
    if (slot != "A" && slot != "B") throw std::invalid_argument("Pattern-Slot muss A oder B sein");
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "tb3-pattern");
    root->setProperty("version", 1);
    root->setProperty("savedAt", juce::Time::getCurrentTime().toISO8601(true));
    root->setProperty("slot", slot);
    root->setProperty("pattern", dto);
    return juce::JSON::toString(juce::var(root), false) + "\n";
}

NamedPattern PatternStore::decodeNamed(const juce::String& text) {
    juce::var parsed;
    if (juce::JSON::parse(text, parsed).failed() || !parsed.isObject() || parsed.isArray())
        throw std::runtime_error("Benannte Pattern-Datei ist kein JSON-Objekt");
    if (parsed.getProperty("format", {}).toString() != "tb3-pattern")
        throw std::runtime_error("Datei ist kein benanntes TB-3-Pattern (Recovery, Preset, SMF und PRM sind andere Formate)");
    const auto version = parsed.getProperty("version", {});
    if (!isInteger(version) || static_cast<int>(version) != 1)
        throw std::runtime_error("Benannte Pattern-Datei hat eine nicht unterstuetzte Version");
    NamedPattern result;
    result.slot = parsed.getProperty("slot", {}).toString();
    if (result.slot != "A" && result.slot != "B")
        throw std::runtime_error("Benannte Pattern-Datei enthaelt keinen gueltigen Slot A/B");
    result.dto = parsed.getProperty("pattern", {});
    if (const auto problem = validateDto(result.dto))
        throw std::runtime_error("Benanntes Pattern ist ungueltig: " + problem->toStdString());
    return result;
}

namespace {
std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) return std::nullopt;
    return buffer.str();
}
} // namespace

LoadResult PatternStore::load() {
    LoadResult result;
    std::error_code error;
    const bool hasCurrent = std::filesystem::exists(currentPath(), error);
    if (hasCurrent) {
        try {
            const auto text = readFile(currentPath());
            if (!text) throw std::runtime_error("Pattern-Datei nicht lesbar");
            result = decodeProject(juce::String::fromUTF8(text->data(), static_cast<int>(text->size())));
            result.status = LoadStatus::Loaded;
            return result;
        } catch (const std::exception& problem) {
            result.problem = juce::String::fromUTF8(problem.what());
            result.quarantinedAs = tb3::library::quarantineFile(currentPath());
        }
    }
    if (std::filesystem::exists(previousPath(), error)) {
        try {
            const auto text = readFile(previousPath());
            if (!text) throw std::runtime_error("vorheriger Stand nicht lesbar");
            const auto recovered = decodeProject(juce::String::fromUTF8(text->data(), static_cast<int>(text->size())));
            result.dto = recovered.dto;
            result.candidateDto = recovered.candidateDto;
            result.playbackSlot = recovered.playbackSlot;
            result.playbackSource = recovered.playbackSource;
            result.status = LoadStatus::RecoveredFromPrevious;
            // The recovered state becomes the current file again (atomic).
            try { tb3::library::writeFileAtomically(currentPath(), *text, injector_); } catch (...) {}
            return result;
        } catch (const std::exception& problem) {
            if (result.problem.isEmpty()) result.problem = juce::String::fromUTF8(problem.what());
            else result.problem += "; vorheriger Stand: " + juce::String::fromUTF8(problem.what());
        }
    }
    result.status = hasCurrent || result.problem.isNotEmpty() ? LoadStatus::Corrupt : LoadStatus::None;
    result.dto = juce::var();
    return result;
}

void PatternStore::save(const juce::var& dto) {
    save(dto, {}, "A", "A");
}

void PatternStore::save(const juce::var& dto, const juce::var& candidate, const juce::String& slot, const juce::String& source) {
    if (const auto problem = validateDto(dto)) throw std::invalid_argument(problem->toStdString());
    if (!candidate.isVoid()) {
        if (const auto problem = validateDto(candidate)) throw std::invalid_argument("Kandidat: " + problem->toStdString());
    }
    if ((slot != "A" && slot != "B") || (source != "TB3" && source != "A" && source != "B"))
        throw std::invalid_argument("Ungueltige Wiedergabequelle");
    if ((slot == "B" || source == "B") && (candidate.isVoid()))
        throw std::invalid_argument("Kandidat B fehlt");
    const auto content = encode(dto, candidate, slot, source).toStdString();
    // Keep the last valid state as "previous" before it is replaced.
    std::error_code error;
    if (std::filesystem::exists(currentPath(), error)) {
        if (const auto old = readFile(currentPath())) {
            bool valid = true;
            try { (void)decode(juce::String::fromUTF8(old->data(), static_cast<int>(old->size()))); } catch (...) { valid = false; }
            if (valid) tb3::library::writeFileAtomically(previousPath(), *old, injector_);
        }
    }
    tb3::library::writeFileAtomically(currentPath(), content, injector_);
}

void PatternStore::saveNamed(const std::filesystem::path& target, const juce::var& dto,
                             const juce::String& slot, bool overwrite) {
    const auto normalizedTarget = normalizedPath(target);
    if (normalizedTarget == normalizedPath(currentPath()) || normalizedTarget == normalizedPath(previousPath()))
        throw std::invalid_argument("current.tb3pattern und previous.tb3pattern sind fuer Recovery reserviert");
    const auto content = encodeNamed(dto, slot).toStdString();
    if (overwrite) tb3::library::writeFileAtomically(target, content, injector_);
    else tb3::library::writeFileNoClobber(target, content, injector_);
}

NamedPattern PatternStore::loadNamed(const std::filesystem::path& source) const {
    const auto text = readFile(source);
    if (!text) throw std::runtime_error("Benannte Pattern-Datei nicht lesbar");
    return decodeNamed(juce::String::fromUTF8(text->data(), static_cast<int>(text->size())));
}

} // namespace tb3::patternlab
