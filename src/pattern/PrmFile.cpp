#include "tb3/pattern/PrmFile.h"

#include <charconv>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace tb3::pattern {
namespace {

int integer(std::string_view text, std::string_view field) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc {} || end != text.data() + text.size())
        throw std::invalid_argument(std::string(field) + ": keine ganze Zahl");
    return value;
}

int callArgument(std::string_view line, std::string_view call) {
    if (line.size() < call.size() + 3 || line.substr(0, call.size()) != call
        || line[call.size()] != '(' || line.substr(line.size() - 2) != ");")
        throw std::invalid_argument("ungültige PRM-Zeile: " + std::string(line));
    const auto args = line.substr(call.size() + 1, line.size() - call.size() - 3);
    return integer(args, call);
}

PrmStep step(std::string_view line, int index) {
    const auto call = "STEP" + std::to_string(index);
    if (line.size() < call.size() + 3 || line.substr(0, call.size()) != call
        || line[call.size()] != '(' || line.substr(line.size() - 2) != ");")
        throw std::invalid_argument("ungültige PRM-Zeile: " + std::string(line));
    const auto args = line.substr(call.size() + 1, line.size() - call.size() - 3);
    std::array<int, 4> values {};
    std::size_t begin = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto comma = args.find(',', begin);
        if ((i < values.size() - 1 && comma == std::string_view::npos)
            || (i == values.size() - 1 && comma != std::string_view::npos))
            throw std::invalid_argument(call + ": vier Felder erwartet");
        const auto end = comma == std::string_view::npos ? args.size() : comma;
        values[i] = integer(args.substr(begin, end - begin), call);
        begin = end + 1;
    }
    if (values[0] < 0 || values[0] > 127) throw std::invalid_argument(call + ": Pitch außerhalb 0..127");
    for (std::size_t i = 1; i < values.size(); ++i)
        if (values[i] < 0 || values[i] > 1) throw std::invalid_argument(call + ": Flag außerhalb 0..1");
    return {values[0], values[1], values[2], values[3]};
}

std::vector<std::string> lines(std::string_view text) {
    std::vector<std::string> result;
    std::size_t begin = 0;
    while (begin < text.size()) {
        const auto newline = text.find('\n', begin);
        const auto end = newline == std::string_view::npos ? text.size() : newline;
        auto line = std::string(text.substr(begin, end - begin));
        if (!line.empty() && line.back() == '\r') line.pop_back();
        result.push_back(std::move(line));
        if (newline == std::string_view::npos) return result;
        begin = newline + 1;
    }
    return result;
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Datei nicht lesbar: " + path.string());
    std::ostringstream bytes;
    bytes << input.rdbuf();
    if (!input.good() && !input.eof()) throw std::runtime_error("Lesefehler: " + path.string());
    return bytes.str();
}

struct Corpus {
    std::array<std::string, 64> bytes;
    std::array<PrmDocument, 64> documents;
};

Corpus readCorpus(const std::filesystem::path& directory) {
    if (!std::filesystem::is_directory(directory))
        throw std::runtime_error("Kein Backup-Ordner: " + directory.string());
    Corpus corpus;
    for (int slot = 1; slot <= 64; ++slot) {
        const auto path = prmPath(directory, slot);
        auto& target = corpus.bytes[static_cast<std::size_t>(slot - 1)];
        target = readFile(path);
        try {
            corpus.documents[static_cast<std::size_t>(slot - 1)] = parsePrm(target);
        } catch (const std::exception& error) {
            throw std::runtime_error(path.filename().string() + ": " + error.what());
        }
    }
    return corpus;
}

void check(RecordingEvidence& result, std::string id, bool passed, std::string detail) {
    result.checks.push_back({std::move(id), passed, std::move(detail)});
    result.passed = result.passed && result.checks.back().passed;
}

void featureChecks(RecordingEvidence& result, const PrmDocument& document) {
    const auto& s = document.steps;
    check(result, "length", document.lastStep == 7, "LAST_STEP muss 7 sein (acht Steps)");
    check(result, "grid", document.triplet == 0, "TRIPLET muss 0 sein");
    check(result, "pitch", s[0].pitch == 36 && s[1].pitch == 36 && s[2].pitch == 36
                              && s[4].pitch == 48 && s[5].pitch == 55 && s[6].pitch == 60,
          "Noten müssen die Pitches 36/36/36/48/55/60 haben");
    check(result, "rest", s[3].field2 == 0 && s[3].field3 == 1 && s[3].field4 == 0
                             && s[7].field2 == 0 && s[7].field3 == 1 && s[7].field4 == 0,
          "Steps 4 und 8 müssen Pausen ohne Artikulation sein");
    check(result, "reattack", s[0].field2 == 0 && s[0].field3 == 0 && s[0].field4 == 0
                                 && s[1].field2 == 0 && s[1].field3 == 0 && s[1].field4 == 0,
          "Steps 1 und 2 müssen zwei ungebundene Anschläge mit Pitch 36 sein");
    check(result, "tie", s[2].field2 == 1 && s[2].field3 == 0 && s[2].field4 == 0,
          "Step 3 muss Tie über F2 ohne Rest/Accent sein");
    check(result, "accent", s[4].field2 == 0 && s[4].field3 == 0 && s[4].field4 == 1,
          "Step 5 muss Accent-only über F4 sein");
    check(result, "slide", s[5].field2 == 1 && s[5].field3 == 0 && s[5].field4 == 0
                              && s[6].field2 == 0 && s[6].field3 == 0 && s[6].field4 == 0,
          "Step 6 muss Slide-only über F2 zu Step 7 sein");
}

} // namespace

PrmDocument parsePrm(std::string_view text) {
    const auto input = lines(text);
    if (input.size() != 37) throw std::invalid_argument("37 Zeilen erwartet, erhalten: " + std::to_string(input.size()));
    PrmDocument document;
    const auto firstNewline = text.find('\n');
    document.lineEnding = firstNewline != std::string_view::npos && firstNewline > 0 && text[firstNewline - 1] == '\r' ? "\r\n" : "\n";
    document.trailingNewline = !text.empty() && text.back() == '\n';
    std::size_t begin = 0;
    while (const auto newline = text.find('\n', begin)) {
        if (newline == std::string_view::npos) break;
        const bool crlf = newline > 0 && text[newline - 1] == '\r';
        if ((document.lineEnding == "\r\n") != crlf) throw std::invalid_argument("Gemischte Zeilenenden sind nicht zulässig");
        begin = newline + 1;
    }
    document.triplet = callArgument(input[0], "TRIPLET");
    document.lastStep = callArgument(input[1], "LAST_STEP");
    document.gateWidth = callArgument(input[2], "GATE_WIDTH");
    if (document.triplet < 0 || document.triplet > 1) throw std::invalid_argument("TRIPLET außerhalb 0..1");
    if (document.lastStep < 0 || document.lastStep > 31) throw std::invalid_argument("LAST_STEP außerhalb 0..31");
    if (document.gateWidth < 0 || document.gateWidth > 127) throw std::invalid_argument("GATE_WIDTH außerhalb 0..127");
    for (int i = 0; i < 32; ++i) document.steps[static_cast<std::size_t>(i)] = step(input[static_cast<std::size_t>(i + 3)], i + 1);
    document.bank = callArgument(input[35], "BANK");
    document.patch = callArgument(input[36], "PATCH");
    return document;
}

std::string serializePrm(const PrmDocument& document) {
    if (document.triplet < 0 || document.triplet > 1 || document.lastStep < 0 || document.lastStep > 31
        || document.gateWidth < 0 || document.gateWidth > 127)
        throw std::invalid_argument("PRM-Metadaten außerhalb des zulässigen Bereichs");
    if (document.lineEnding != "\n" && document.lineEnding != "\r\n")
        throw std::invalid_argument("Unzulässiges PRM-Zeilenende");
    std::vector<std::string> outputLines;
    outputLines.reserve(37);
    outputLines.push_back("TRIPLET(" + std::to_string(document.triplet) + ");");
    outputLines.push_back("LAST_STEP(" + std::to_string(document.lastStep) + ");");
    outputLines.push_back("GATE_WIDTH(" + std::to_string(document.gateWidth) + ");");
    for (std::size_t i = 0; i < document.steps.size(); ++i) {
        const auto& s = document.steps[i];
        if (s.pitch < 0 || s.pitch > 127 || s.field2 < 0 || s.field2 > 1 || s.field3 < 0 || s.field3 > 1
            || s.field4 < 0 || s.field4 > 1)
            throw std::invalid_argument("STEP" + std::to_string(i + 1) + " außerhalb des zulässigen Bereichs");
        outputLines.push_back("STEP" + std::to_string(i + 1) + '(' + std::to_string(s.pitch) + ','
                              + std::to_string(s.field2) + ',' + std::to_string(s.field3) + ','
                              + std::to_string(s.field4) + ");");
    }
    outputLines.push_back("BANK(" + std::to_string(document.bank) + ");");
    outputLines.push_back("PATCH(" + std::to_string(document.patch) + ");");
    std::ostringstream out;
    for (const auto& line : outputLines) out << line << document.lineEnding;
    auto result = out.str();
    if (!document.trailingNewline && !result.empty()) result.erase(result.size() - document.lineEnding.size());
    return result;
}

std::filesystem::path prmPath(const std::filesystem::path& directory, int slot) {
    if (slot < 1 || slot > 64) throw std::invalid_argument("PRM-Slot außerhalb 1..64");
    return directory / ("TB3_PTN" + std::to_string(slot) + ".PRM");
}

RecordingEvidence evaluateRecordingEvidence(const std::filesystem::path& before,
                                            const std::filesystem::path& recorded,
                                            const std::filesystem::path& cold) {
    RecordingEvidence result {true, {}};
    try {
        const auto initial = readCorpus(before);
        const auto afterRecording = readCorpus(recorded);
        const auto afterCold = readCorpus(cold);
        int unchangedRecorded = 0;
        int unchangedCold = 0;
        for (int slot = 1; slot <= 64; ++slot) {
            if (slot == 34) continue;
            const auto index = static_cast<std::size_t>(slot - 1);
            if (initial.bytes[index] == afterRecording.bytes[index]) ++unchangedRecorded;
            if (initial.bytes[index] == afterCold.bytes[index]) ++unchangedCold;
        }
        check(result, "neighbours_recorded", unchangedRecorded == 63,
              std::to_string(unchangedRecorded) + "/63 Nichtziel-Slots nach Aufnahme bytegleich");
        check(result, "neighbours_cold", unchangedCold == 63,
              std::to_string(unchangedCold) + "/63 Nichtziel-Slots nach Kaltstart bytegleich");
        constexpr std::size_t target = 33;
        check(result, "target_changed", initial.bytes[target] != afterRecording.bytes[target],
              "Slot 34 muss sich durch die Aufnahme ändern");
        check(result, "persistent", afterRecording.bytes[target] == afterCold.bytes[target],
              "Slot 34 muss nach dem Kaltstart bytegleich bleiben");
        featureChecks(result, afterRecording.documents[target]);
        const auto& initialTarget = initial.documents[target];
        const auto& actual = afterRecording.documents[target];
        bool blankBaseline = initialTarget.lastStep == 7;
        for (const auto& step : initialTarget.steps)
            blankBaseline = blankBaseline && step.field2 == 0 && step.field3 == 1 && step.field4 == 0;
        check(result, "blank_baseline", blankBaseline,
              "Das Baseline-Backup nach CLEAR muss LAST_STEP=7 und 32 Pausen ohne Artikulation enthalten");
        check(result, "target_metadata", actual.gateWidth == initialTarget.gateWidth && actual.bank == initialTarget.bank
                                            && actual.patch == initialTarget.patch,
              "GATE_WIDTH, BANK und PATCH müssen der Ausgangsvorlage entsprechen");
        bool inactivePreserved = true;
        for (std::size_t i = 8; i < actual.steps.size(); ++i) inactivePreserved = inactivePreserved && actual.steps[i] == initialTarget.steps[i];
        check(result, "inactive_steps", inactivePreserved, "Steps 9–32 müssen unverändert bleiben");
    } catch (const std::exception& error) {
        check(result, "structure", false, error.what());
    }
    return result;
}

RecordingEvidence evaluateSysexPitchProbeEvidence(const std::filesystem::path& before,
                                                  const std::filesystem::path& live,
                                                  const std::filesystem::path& cold,
                                                  int targetPitch) {
    RecordingEvidence result {true, {}};
    try {
        if (targetPitch < 12 || targetPitch > 108) throw std::invalid_argument("Ziel-Pitch außerhalb 12..108");
        const auto initial = readCorpus(before);
        const auto afterLive = readCorpus(live);
        const auto afterCold = readCorpus(cold);
        constexpr std::size_t target = 33;
        check(result, "baseline", initial.documents[target].steps[0].pitch != targetPitch,
              "Slot-34-Baseline muss sich vom Ziel-Pitch unterscheiden");
        auto expected = initial.documents[target];
        expected.steps[0].pitch = targetPitch;
        const auto expectedText = serializePrm(expected);
        check(result, "live_target_only", afterLive.bytes[target] == expectedText,
              "Live: Slot 34 darf sich ausschließlich in STEP1-Pitch auf den Zielwert ändern");
        check(result, "persistent_target", afterCold.bytes[target] == expectedText,
              "Kaltstart: Slot 34 muss bytegleich zum erwarteten Live-Ziel bleiben");
        int liveNeighbours = 0;
        int coldNeighbours = 0;
        for (int slot = 1; slot <= 64; ++slot) {
            if (slot == 34) continue;
            const auto index = static_cast<std::size_t>(slot - 1);
            if (initial.bytes[index] == afterLive.bytes[index]) ++liveNeighbours;
            if (initial.bytes[index] == afterCold.bytes[index]) ++coldNeighbours;
        }
        check(result, "live_neighbours", liveNeighbours == 63,
              std::to_string(liveNeighbours) + "/63 Nichtziel-Slots nach dem DT1 bytegleich");
        check(result, "cold_neighbours", coldNeighbours == 63,
              std::to_string(coldNeighbours) + "/63 Nichtziel-Slots nach dem Kaltstart bytegleich");
    } catch (const std::exception& error) {
        check(result, "structure", false, error.what());
    }
    return result;
}

PatternData recordingProbePattern() {
    PatternData pattern;
    pattern.tempoBpm = 120.0;
    pattern.stepsPerBeat = 4;
    pattern.steps = {
        {'n', 36, false, false},
        {'n', 36, false, false},
        {'t', 36, false, false},
        {'r', 36, false, false},
        {'n', 48, true, false},
        {'n', 55, false, true},
        {'n', 60, false, false},
        {'r', 60, false, false},
    };
    return pattern;
}

} // namespace tb3::pattern
