#include "tb3/pattern/StepTransfer.h"

#include "tb3/library/PatchLibrary.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace tb3::pattern {
namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::invalid_argument(message);
}

std::string read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Datei nicht lesbar: " + path.string());
    std::ostringstream out;
    out << input.rdbuf();
    return out.str();
}

void validatePattern(const PatternData& pattern) {
    if (const auto problem = validate(pattern)) throw std::invalid_argument(*problem);
    require(pattern.steps.size() <= 32, "Geführte Step-Eingabe ist auf 1..32 Steps begrenzt");
    require(pattern.stepsPerBeat == 3 || pattern.stepsPerBeat == 4, "Nur normales Raster 4 oder Triolenraster 3 ist zulässig");
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const auto& step = pattern.steps[i];
        require(step.p >= 12 && step.p <= 96,
                "Step " + std::to_string(i + 1) + ": Pitch außerhalb des dokumentierten Sequenzbereichs C0..C6 (MIDI 12..96)");
        if (step.e == 't') {
            require(i > 0 && pattern.steps[i - 1].e != 'r' && pattern.steps[i - 1].p == step.p,
                    "Step " + std::to_string(i + 1) + ": Tie ohne gleichhohen vorherigen Noten-Step");
        }
    }
}

std::string note(int pitch) {
    static constexpr const char* names[] {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[pitch % 12] + std::to_string(pitch / 12 - 1);
}

std::string json(const std::string& value) {
    std::string out;
    for (const char c : value) {
        if (c == '\\' || c == '"') out += '\\';
        if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::string timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm {};
#ifdef _WIN32
    gmtime_s(&tm, &time);
#else
    gmtime_r(&time, &tm);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buffer;
}

std::string guide(const PatternData& pattern, int slot, const std::string& source) {
    const int bank = (slot - 1) / 8 + 1;
    const int place = (slot - 1) % 8 + 1;
    std::ostringstream out;
    out << "# Step-Anleitung – Quelle " << source << " auf Slot " << slot << "\n\n"
        << "Direkt aus Pattern " << source << " erzeugt. Kein Backup und keine PRM-Datei erforderlich. "
        << "Kein USB-Restore, kein SysEx und kein automatischer MIDI-Write.\n\n"
        << "## Vorbereitung\n\n"
        << "1. TB-3 regulär einschalten und Bank " << bank << ", Platz " << place << " wählen (Slot " << slot << ").\n"
        << "2. Pattern Lock OFF stellen und Sequencer stoppen.\n"
        << "3. [STEP REC] drücken, [STEP REC] halten und mit [VALUE] die Länge " << pattern.steps.size() << " einstellen.\n"
        << "4. Raster: " << (pattern.stepsPerBeat == 3 ? "Triolen (TRIPLET=1)" : "Normal (TRIPLET=0)") << ".\n"
        << "5. Steps wie in der Tabelle eingeben. Rest mit [CLEAR], Note mit Keyboard-Pad, Accent und Slide/Tie mit den jeweiligen Pad-Funktionen.\n"
        << "6. [STEP REC] beenden, Slot wechseln, erneut wählen und Wiedergabe prüfen.\n\n"
        << "F2 ist quellseitig Slide/Tie, F3 Rest und F4 Accent.\n\n"
        << "| Step | Eingabe | MIDI / Note |\n|---|---|---:|\n";
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const auto& s = pattern.steps[i];
        std::string action = s.e == 'r' ? "Pause" : s.e == 't' ? "Tie (halten)" : "Note";
        if (s.a) action += " + Accent";
        if (s.s) action += " + Slide";
        out << "| " << i + 1 << " | " << action << " | " << s.p << " (" << note(s.p) << ") |\n";
    }
    return out.str();
}

} // namespace

std::string stepTable(const PatternData& pattern) {
    std::ostringstream out;
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const auto& s = pattern.steps[i];
        out << i + 1 << ": " << (s.e == 'r' ? 'R' : s.e == 't' ? 'T' : 'N') << " p=" << s.p
            << " a=" << (s.a ? 1 : 0) << " s=" << (s.s ? 1 : 0) << '\n';
    }
    return out.str();
}

std::string stepTable(const PrmDocument& document) {
    return stepTable(patternFromPrm(document));
}

std::size_t patternBlockIndex(PatternBlock block) {
    const auto index = static_cast<std::size_t>(block);
    require(index < patternBlockCount, "Unbekannter Pattern-Block");
    return index;
}

protocol::Address patternBlockAddress(PatternBlock block) {
    static constexpr std::array<protocol::Address, patternBlockCount> addresses {{
        protocol::Address {{0x30, 0x00, 0x00, 0x00}},
        protocol::Address {{0x30, 0x00, 0x02, 0x00}},
        protocol::Address {{0x30, 0x00, 0x04, 0x00}},
        protocol::Address {{0x30, 0x00, 0x06, 0x00}},
        protocol::Address {{0x30, 0x00, 0x08, 0x00}}
    }};
    return addresses[patternBlockIndex(block)];
}

std::size_t patternPayloadSize(PatternBlock block) {
    return patternBlockIndex(block) == patternBlockIndex(PatternBlock::Settings) ? 3 : 32;
}

std::vector<std::uint8_t> encodePatternRq1(PatternBlock block) {
    const auto requestSize = block == PatternBlock::Pitch ? 50u : static_cast<std::uint32_t>(patternPayloadSize(block));
    return protocol::encodeRq1(protocol::defaultDeviceId, patternBlockAddress(block), requestSize);
}

namespace {

PatternFrames patternPayloads(const PrmDocument& document) {
    require(document.triplet == 0 || document.triplet == 1, "TRIPLET muss 0 oder 1 sein");
    require(document.lastStep >= 0 && document.lastStep <= 31, "LAST_STEP außerhalb 0..31");
    require(document.gateWidth >= 0 && document.gateWidth <= 127, "GATE_WIDTH außerhalb 0..127");
    PatternFrames payloads;
    payloads[0] = {static_cast<std::uint8_t>(document.triplet), static_cast<std::uint8_t>(document.lastStep),
                   static_cast<std::uint8_t>(document.gateWidth)};
    for (std::size_t block = 1; block < patternBlockCount; ++block) payloads[block].resize(32);
    for (std::size_t i = 0; i < document.steps.size(); ++i) {
        const auto& step = document.steps[i];
        require(step.pitch >= 12 && step.pitch <= 108, "Pattern-Pitch außerhalb 12..108 an Step " + std::to_string(i + 1));
        require(step.field2 == 0 || step.field2 == 1, "Slide muss 0 oder 1 sein");
        require(step.field3 == 0 || step.field3 == 1, "Gate muss 0 oder 1 sein");
        require(step.field4 == 0 || step.field4 == 1, "Accent muss 0 oder 1 sein");
        payloads[1][i] = static_cast<std::uint8_t>(step.pitch);
        payloads[2][i] = static_cast<std::uint8_t>(step.field2);
        payloads[3][i] = static_cast<std::uint8_t>(step.field3);
        payloads[4][i] = static_cast<std::uint8_t>(step.field4);
    }
    return payloads;
}

} // namespace

PatternFrames encodePatternDump(const PrmDocument& document) {
    const auto payloads = patternPayloads(document);
    PatternFrames frames;
    for (std::size_t block = 0; block < patternBlockCount; ++block)
        frames[block] = protocol::encodeDt1(protocol::defaultDeviceId, patternBlockAddress(static_cast<PatternBlock>(block)),
                                            payloads[block]);
    return frames;
}

PrmDocument decodePatternDump(const PatternFrames& frames) {
    PatternFrames payloads;
    for (std::size_t block = 0; block < patternBlockCount; ++block) {
        const auto kind = static_cast<PatternBlock>(block);
        const auto decoded = protocol::decodeRawDt1(frames[block], protocol::defaultDeviceId);
        require(decoded.error == protocol::DecodeError::None && decoded.message,
                "Pattern-DT1 ungültig an Block " + std::to_string(block) + ": "
                    + protocol::toString(decoded.error));
        require(decoded.message->address == patternBlockAddress(kind), "Falsche Pattern-DT1-Adresse");
        require(decoded.message->data.size() == patternPayloadSize(kind), "Falsche Pattern-DT1-Länge");
        payloads[block] = decoded.message->data;
    }
    PrmDocument document;
    document.triplet = payloads[0][0];
    document.lastStep = payloads[0][1];
    document.gateWidth = payloads[0][2];
    document.patch = -1;
    for (std::size_t i = 0; i < document.steps.size(); ++i)
        document.steps[i] = {payloads[1][i], payloads[2][i], payloads[3][i], payloads[4][i]};
    (void)patternPayloads(document);
    return document;
}

std::vector<std::uint8_t> encodePatternStepDt1(PatternBlock block, int stepIndex, int value) {
    require(block != PatternBlock::Settings, "Settings sind kein Einzel-Step-Feld");
    require(stepIndex >= 0 && stepIndex < 32, "Step außerhalb 1..32");
    if (block == PatternBlock::Pitch) require(value >= 12 && value <= 108, "Pitch außerhalb 12..108");
    else require(value == 0 || value == 1, "Slide/Gate/Accent müssen 0 oder 1 sein");
    auto address = patternBlockAddress(block);
    address.bytes[3] = static_cast<std::uint8_t>(stepIndex);
    const std::array<std::uint8_t, 1> data {static_cast<std::uint8_t>(value)};
    return protocol::encodeDt1(protocol::defaultDeviceId, address, data);
}

std::string prepareStepGuide(const PatternData& pattern, int slot, const std::string& source) {
    require(slot >= 1 && slot <= 64, "Zielslot außerhalb 1..64");
    require(source == "A" || source == "B", "Patternquelle muss A oder B sein");
    validatePattern(pattern);
    return guide(pattern, slot, source);
}

std::string exportStepGuide(const PatternData& pattern, int slot, const std::string& source,
                            const std::filesystem::path& outputFile) {
    require(!std::filesystem::is_directory(outputFile), "Ziel ist keine Markdown-Datei");
    auto text = prepareStepGuide(pattern, slot, source);
    library::writeFileAtomically(outputFile, text);
    return text;
}

StepTransferPackage prepareStepTransfer(const PatternData& pattern, const PrmDocument& targetTemplate,
                                        int slot, const std::string& source) {
    require(slot >= 1 && slot <= 64, "Zielslot außerhalb 1..64");
    require(source == "A" || source == "B", "Patternquelle muss A oder B sein");
    validatePattern(pattern);
    StepTransferPackage result;
    result.document = targetTemplate;
    result.document.triplet = pattern.stepsPerBeat == 3 ? 1 : 0;
    result.document.lastStep = static_cast<int>(pattern.steps.size()) - 1;
    const auto n = static_cast<int>(pattern.steps.size());
    for (int i = 0; i < n; ++i) {
        const auto& s = pattern.steps[static_cast<std::size_t>(i)];
        auto& target = result.document.steps[static_cast<std::size_t>(i)];
        if (s.e != 'r') target.pitch = s.p;
        target.field2 = 0;
        target.field3 = s.e == 'r' ? 1 : 0;
        target.field4 = s.e == 'n' && s.a ? 1 : 0;
        if (s.e != 'n') continue;
        int next = i + 1;
        bool slide = s.s;
        while (next < n && pattern.steps[static_cast<std::size_t>(next)].e == 't') {
            slide = slide || pattern.steps[static_cast<std::size_t>(next)].s;
            ++next;
        }
        const bool tied = next > i + 1;
        const auto& following = pattern.steps[static_cast<std::size_t>(next % n)];
        target.field2 = tied || (slide && following.e == 'n') ? 1 : 0;
    }
    result.prmText = serializePrm(result.document);
    return result;
}

StepTransferPackage exportStepTransfer(const PatternData& pattern, int slot, const std::string& source,
                                       const std::filesystem::path& backupDirectory,
                                       const std::filesystem::path& outputDirectory) {
    require(std::filesystem::is_directory(backupDirectory), "Vollständiger Backup-Ordner fehlt");
    const auto backup = std::filesystem::weakly_canonical(backupDirectory);
    const auto output = std::filesystem::weakly_canonical(outputDirectory);
    require(backup != output && output != backup / "RESTORE", "Ausgabe muss ein neuer lokaler Ordner sein");
    std::error_code error;
    auto relative = output.lexically_relative(backup);
    require(relative.empty() || *relative.begin() == "..",
            "Ausgabe darf nicht innerhalb des Original-Backups liegen: " + output.string() + " unter " + backup.string()
                + " (relativ: " + relative.string() + ")");
    require(!std::filesystem::exists(output) || (std::filesystem::is_directory(output) && std::filesystem::is_empty(output)),
            "Ausgabeordner existiert bereits und ist nicht leer");
    std::array<std::string, 64> hashes;
    std::array<PrmDocument, 64> documents;
    for (int i = 1; i <= 64; ++i) {
        const auto path = prmPath(backup, i);
        const auto text = read(path);
        hashes[static_cast<std::size_t>(i - 1)] = library::sha256Hex(text);
        try {
            documents[static_cast<std::size_t>(i - 1)] = parsePrm(text);
        } catch (const std::exception& e) {
            throw std::invalid_argument(path.filename().string() + ": " + e.what());
        }
    }
    auto result = prepareStepTransfer(pattern, documents[static_cast<std::size_t>(slot - 1)], slot, source);
    std::ostringstream manifest;
    manifest << "{\n  \"schema\": 1,\n  \"route\": \"prm-export\",\n  \"source\": \"" << source
             << "\",\n  \"slot\": " << slot << ",\n  \"bank\": " << (slot - 1) / 8 + 1
             << ",\n  \"place\": " << (slot - 1) % 8 + 1 << ",\n  \"createdUtc\": \"" << timestamp()
             << "\",\n  \"backupOrigin\": \"" << json(backup.string()) << "\",\n  \"targetSha256\": \""
             << library::sha256Hex(result.prmText) << "\",\n  \"restoreAllowed\": false,\n  \"backupSha256\": {\n";
    for (int i = 1; i <= 64; ++i)
        manifest << "    \"TB3_PTN" << i << ".PRM\": \"" << hashes[static_cast<std::size_t>(i - 1)] << (i < 64 ? "\",\n" : "\"\n");
    manifest << "  }\n}\n";
    result.manifestText = manifest.str();
    std::filesystem::create_directories(output);
    library::writeFileAtomically(prmPath(output, slot), result.prmText);
    library::writeFileAtomically(output / "manifest.json", result.manifestText);
    return result;
}

PatternData patternFromPrm(const PrmDocument& document) {
    PatternData pattern;
    pattern.stepsPerBeat = document.triplet == 1 ? 3 : 4;
    const auto n = static_cast<std::size_t>(document.lastStep + 1);
    pattern.steps.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& source = document.steps[i];
        auto& target = pattern.steps[i];
        target.p = source.pitch;
        target.a = source.field4 == 1;
        if (source.field3 == 1) {
            target.e = 'r';
            continue;
        }
        const auto previous = (i + n - 1) % n;
        const auto& before = document.steps[previous];
        target.e = before.field3 == 0 && before.field2 == 1 && before.pitch == source.pitch ? 't' : 'n';
        const auto next = (i + 1) % n;
        const auto& following = document.steps[next];
        target.s = source.field2 == 1 && following.field3 == 0 && following.pitch != source.pitch;
    }
    return pattern;
}

} // namespace tb3::pattern
