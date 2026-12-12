#include "MainComponent.h"
#include "SaveFlow.h"
#include "studio/midi/FakeMidiTransport.h"

#include <juce_events/juce_events.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

struct R1MainComponentProbe {
    static tb3::library::PatchLibrary& library(MainComponent& c) { return c.library_; }
    static studio::core::StateStore& state(MainComponent& c) { return c.state_; }
    static tb3::engine::Tb3Engine& engine(MainComponent& c) { return c.engine_; }
    static tb3::patternlab::Controller& patternLab(MainComponent& c) { return c.patternLab_; }
    static JuceMidiTransport& transport(MainComponent& c) { return c.transport_; }
    static juce::TextEditor& patchName(MainComponent& c) { return c.patchName_; }
    static juce::TextEditor& selectedName(MainComponent& c) { return c.selectedName_; }
    static juce::TextEditor& tags(MainComponent& c) { return c.tags_; }
    static juce::TextEditor& category(MainComponent& c) { return c.category_; }
    static juce::TextEditor& notes(MainComponent& c) { return c.notes_; }
    static juce::ToggleButton& favorite(MainComponent& c) { return c.favorite_; }
    static juce::TextEditor& search(MainComponent& c) { return c.search_; }
    static juce::Label& status(MainComponent& c) { return c.transferStatus_; }
    static juce::Component& libraryContent(MainComponent& c) { return c.libraryContent_; }
    static juce::Viewport& libraryViewport(MainComponent& c) { return c.libraryViewport_; }
    static juce::TextButton& saveAs(MainComponent& c) { return c.saveAsButton_; }
    static juce::TextButton& trash(MainComponent& c) { return c.trashButton_; }
    static juce::TextButton& restore(MainComponent& c) { return c.restoreButton_; }
    static juce::ComboBox& trashList(MainComponent& c) { return c.trashList_; }
    static std::filesystem::path referencePath(MainComponent& c) { return c.referencePatchPath_; }
    static std::string selectedPatchName(MainComponent& c) { return c.currentPatch_ ? c.currentPatch_->metadata.name : std::string(); }
    static void showLibrary(MainComponent& c) { c.showView(MainComponent::View::Library); }
    static void refresh(MainComponent& c) { c.refreshLibrary(); }
    static void autosave(MainComponent& c) { c.autosave(); }
    static void tick(MainComponent& c) { c.timerCallback(); }
    static bool select(MainComponent& c, const juce::String& name) {
        // UX-002: equally named entries carry origin/date/id in the list text; select by the stored name.
        for (int i = 0; i < c.patchList_.getNumItems() && i < static_cast<int>(c.searchEntries_.size()); ++i) {
            if (c.searchEntries_[static_cast<std::size_t>(i)].patch.metadata.name != name.toStdString()) continue;
            c.patchList_.setSelectedItemIndex(i, juce::dontSendNotification);
            c.patchList_.onChange();
            return true;
        }
        return false;
    }
    // These R1 flows load deliberately over local edits (the review fix asks first; accepted here).
    static void load(MainComponent& c) {
        c.confirmLoadReplaces_ = [](const juce::String&) { return true; };
        c.loadButton_.onClick();
    }
    // These R1 flows save deliberately under names that may already exist (UX-002 asks first).
    static void acceptDuplicateNames(MainComponent& c) { c.confirmDuplicateName_ = [](const juce::String&) { return true; }; }
    static void save(MainComponent& c) { acceptDuplicateNames(c); c.saveButton_.onClick(); }
    static void saveAsNew(MainComponent& c) { acceptDuplicateNames(c); c.saveAsButton_.onClick(); }
    static void duplicate(MainComponent& c) { c.duplicateButton_.onClick(); }
    static void moveToTrash(MainComponent& c) { c.trashButton_.onClick(); }
    static void restoreTrash(MainComponent& c) { c.restoreButton_.onClick(); }
    static void rename(MainComponent& c) { c.renameButton_.onClick(); }
    static void metadata(MainComponent& c) { c.metadataButton_.onClick(); }
    static void confirmReplace(MainComponent& c, bool answer, std::vector<juce::String>* messages = nullptr) {
        c.confirmReplace_ = [answer, messages](const juce::String& message) {
            if (messages) messages->push_back(message);
            return answer;
        };
    }
    static void confirmTrash(MainComponent& c, bool answer = true) { c.confirmTrash_ = [answer](const juce::String&) { return answer; }; }
    static void confirmRestore(MainComponent& c, bool answer = true) { c.confirmRestoreKeepBoth_ = [answer](const juce::String&) { return answer; }; }
};

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename F>
void throws(F&& function, const std::string& message) {
    try { function(); } catch (const std::exception&) { return; }
    throw std::runtime_error(message);
}

std::filesystem::path testRoot(const std::string& name) {
    static int counter = 0;
    const auto path = std::filesystem::temp_directory_path()
        / ("tb3-r1-" + name + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
           + "-" + std::to_string(++counter));
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

void useDataDirectory(const std::filesystem::path& path) {
#ifdef _WIN32
    _putenv_s("TB3EDITOR_DATA_DIR", path.string().c_str());
#else
    setenv("TB3EDITOR_DATA_DIR", path.string().c_str(), 1);
#endif
}

std::string fileText(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << text;
    output.close();
    require(output.good(), "could not write test fixture");
}

tb3::library::Patch makePatch(const std::string& name, int drive = 10) {
    tb3::library::Patch patch;
    patch.metadata.id = "requested-id";
    patch.metadata.name = name;
    patch.metadata.origin = "R1 test";
    patch.metadata.createdAt = "2026-01-01";
    patch.metadata.modifiedAt = "2026-01-02";
    patch.deviceData.officialValues["distortion-drive"] = drive;
    patch.deviceData.performanceSnapshot["cutoff"] = 64;
    patch.deviceData.rawBlocks[tb3::protocol::BlockId::Distortion] = {1, 6, static_cast<std::uint8_t>(drive), 47, 50, 66, 3};
    patch.deviceData.includedBlocks.insert(tb3::protocol::BlockId::Distortion);
    patch.extended = tb3::library::ExtendedDeviceData {};
    patch.extended->values["extended-lfo-rate"] = 17;
    return patch;
}

std::string withUnknownFields(std::string json) {
    const auto metadata = json.find("\"metadata\":{");
    require(metadata != std::string::npos, "metadata insertion point missing");
    json.insert(metadata + std::string("\"metadata\":{").size(), "\"futureMeta\":\"keep\",");
    const auto end = json.rfind("\n}\n");
    require(end != std::string::npos, "root insertion point missing");
    json.insert(end, ",\n  \"future\":{\"ratio\":1.5,\"ok\":true,\"nothing\":null,\"text\":\"\\u03a9\"}");
    return json;
}

void requireDeviceEqual(const tb3::library::Patch& a, const tb3::library::Patch& b, const std::string& where) {
    require(a.deviceData.officialValues == b.deviceData.officialValues
            && a.deviceData.performanceSnapshot == b.deviceData.performanceSnapshot
            && a.deviceData.rawBlocks == b.deviceData.rawBlocks
            && a.deviceData.includedBlocks == b.deviceData.includedBlocks
            && a.completeness == b.completeness
            && a.extended->values == b.extended->values, where + ": device data changed");
}

void identity(const std::filesystem::path& root) {
    tb3::library::PatchLibrary library(root);
    std::filesystem::copy_file(std::filesystem::path(TB3_TEST_FIXTURE_DIR) / "g2test.tb3patch", root / "known-digest.tb3patch");
    require(library.verify(root / "known-digest.tb3patch", {}).digest
            == "5e8c11247d4e37c4ea459cdd694c3ba06a87391f6e28530bd4eed0bec6a8bf9b",
            "SHA-256 version digest differs from the independent fixture hash");
    std::filesystem::remove(root / "known-digest.tb3patch");
    auto first = library.create(makePatch("Acid 1"));
    auto second = library.create(makePatch("Acid1", 20));
    require(first.patch.metadata.id != second.patch.metadata.id, "Acid 1/Acid1 collided");
    require(first.sourcePath != second.sourcePath, "same-name patches share a file");
    auto explicitPatch = makePatch("Explicit");
    explicitPatch.metadata.id = "explicit";
    library.save(explicitPatch);
    const auto explicitBytes = fileText(root / "explicit.tb3patch");
    explicitPatch.metadata.name = "Must not overwrite";
    throws([&] { library.save(explicitPatch); }, "legacy save silently replaced an existing target");
    require(fileText(root / "explicit.tb3patch") == explicitBytes, "no-clobber save changed the original");
    std::filesystem::remove(root / "explicit.tb3patch");
    const std::string unicodeName = "B\xC3\xA4" "sse \xCE\xA9";
    auto unicode = library.create(makePatch(unicodeName, 30));
    require(unicode.patch.metadata.name == unicodeName, "Unicode name changed");

    const auto renamed = root / "manually-renamed.tb3patch";
    std::filesystem::rename(first.sourcePath, renamed);
    auto entries = library.searchReport("").entries;
    const auto actual = std::find_if(entries.begin(), entries.end(), [&](const auto& entry) {
        return entry.patch.metadata.id == first.patch.metadata.id;
    });
    require(actual != entries.end() && actual->sourcePath == std::filesystem::canonical(renamed),
            "search did not retain the actual renamed source path");

    writeText(root / "duplicate-internal-id.tb3patch", fileText(renamed));
    writeText(root / "working-state.tb3patch", fileText(renamed));
    writeText(root / "broken.tb3patch", "{\"schema\":");
    const auto report = library.searchReport("");
    require(report.entries.size() == 4, "duplicate internal id or Unicode patch was lost");
    require(std::any_of(report.unreadable.begin(), report.unreadable.end(), [](const auto& file) {
        return file.path.filename() == "broken.tb3patch";
    }), "invalid JSON was not reported with its path");
    require(std::none_of(report.entries.begin(), report.entries.end(), [](const auto& entry) {
        return entry.sourcePath.filename() == "working-state.tb3patch";
    }), "reserved recovery file was listed");

    auto duplicateEntry = library.verify(root / "duplicate-internal-id.tb3patch", {});
#ifdef _WIN32
    require(library.verify(root / "DUPLICATE-INTERNAL-ID.tb3patch", {}).patch.metadata.id == first.patch.metadata.id,
            "case-insensitive source resolution failed");
#endif
    library.moveToTrash(duplicateEntry);
    require(std::filesystem::exists(renamed), "deleting one duplicate id removed the other file");

    const auto outsideRoot = testRoot("identity-outside");
    writeText(outsideRoot / "outside.tb3patch", tb3::library::PatchCodec::encode(makePatch("Outside")));
    throws([&] { library.verify(root / ".." / outsideRoot.filename() / "outside.tb3patch", {}); },
           "path traversal was accepted");
#ifdef _WIN32
    const auto quoted = [](const std::filesystem::path& path) { return "\"" + path.string() + "\""; };
    const auto link = root / "reparse-link";
    const auto command = "cmd.exe /d /c mklink /J " + quoted(link) + " " + quoted(outsideRoot);
    require(std::system(command.c_str()) == 0, "could not create required test junction");
#else
    std::filesystem::create_directory_symlink(outsideRoot, root / "reparse-link");
#endif
    throws([&] { library.verify(root / "reparse-link" / "outside.tb3patch", {}); },
           "reparse/symlink source was accepted");
    std::filesystem::remove_all(outsideRoot);
    std::cout << "identity: independent ids, actual paths, duplicate ids, Unicode, reserved/invalid/traversal/reparse cases passed\n";
}

void trashCase(const std::filesystem::path& root) {
    tb3::library::PatchLibrary library(root);
    const auto path = root / "same-name.tb3patch";
    const auto original = withUnknownFields(tb3::library::PatchCodec::encode(makePatch("Original")));
    writeText(path, original);
    const auto expected = library.verify(path, {});
    const auto firstTrash = library.moveToTrash(expected);
    require(!std::filesystem::exists(path) && fileText(firstTrash.path) == original, "move did not preserve original bytes");

    {
        tb3::library::PatchLibrary restarted(root);
        const auto entries = restarted.trash();
        require(entries.size() == 1 && entries.front().originalName == "same-name.tb3patch", "restart lost trash entry/name");
        const auto restored = restarted.restore(entries.front());
        require(restored.sourcePath.filename() == "same-name.tb3patch" && fileText(restored.sourcePath) == original,
                "restore did not reproduce filename and bytes");
    }

    auto again = library.verify(path, {});
    const auto secondTrash = library.moveToTrash(again);
    writeText(path, withUnknownFields(tb3::library::PatchCodec::encode(makePatch("New occupant", 99))));
    const auto occupantBytes = fileText(path);
    writeText(root / "second-original.tb3patch", original);
    std::filesystem::rename(root / "second-original.tb3patch", root / "to-delete.tb3patch");
    std::filesystem::rename(root / "to-delete.tb3patch", root / "same-name-copy.tb3patch");
    const auto sameInternal = library.verify(root / "same-name-copy.tb3patch", {});
    const auto thirdTrash = library.moveToTrash(sameInternal);
    require(firstTrash.path != secondTrash.path && secondTrash.path != thirdTrash.path, "trash entries collided");

    throws([&] { library.restore(secondTrash, tb3::library::RestoreConflict::Abort); }, "restore conflict did not abort");
    require(fileText(path) == occupantBytes && fileText(secondTrash.path) == original, "abort lost one side of the conflict");
    const auto kept = library.restore(secondTrash, tb3::library::RestoreConflict::KeepBoth);
    require(kept.sourcePath != path && fileText(kept.sourcePath) == original && fileText(path) == occupantBytes,
            "keep-both restore did not retain both versions");
    require(!library.trash().empty(), "restore automatically purged other trash entries");
    std::cout << "trash: byte/name recovery, restart, repeated names, abort and keep-both passed\n";
}

void saveTargets(const std::filesystem::path& data) {
    useDataDirectory(data);
    const auto root = data / "Library";
    tb3::library::PatchLibrary setup(root);
    const auto x = setup.create(makePatch("X", 10));
    const auto y = setup.create(makePatch("Y", 20));
    const auto yBefore = fileText(y.sourcePath);

    {
        MainComponent c;
        R1MainComponentProbe::confirmTrash(c);
        std::vector<juce::String> confirmations;
        R1MainComponentProbe::confirmReplace(c, true, &confirmations);
        R1MainComponentProbe::refresh(c);
        require(R1MainComponentProbe::select(c, "X"), "X not listed");
        R1MainComponentProbe::load(c);
        R1MainComponentProbe::state(c).setIntended("distortion-drive", 55, studio::core::ValueSource::Application, false);
        require(R1MainComponentProbe::select(c, "Y"), "Y not listed");
        require(R1MainComponentProbe::state(c).get("distortion-drive").workingValue == std::optional(55),
                "selection loaded Y or changed working data");
        R1MainComponentProbe::search(c).setText("Y");
        R1MainComponentProbe::save(c);
        require(confirmations.size() == 1 && confirmations.front().contains("X") && !confirmations.front().contains("Replace 'Y'"),
                "Save confirmation did not name loaded target X");
        require(fileText(y.sourcePath) == yBefore, "selected/filtered Y changed");
        require(tb3::library::PatchLibrary(root).verify(x.sourcePath, {}).patch.deviceData.officialValues.at("distortion-drive") == 55,
                "working state was not saved to X");

        R1MainComponentProbe::search(c).setText("");
        R1MainComponentProbe::patchName(c).setText("Acid 1", false);
        R1MainComponentProbe::saveAsNew(c);
        const auto firstNew = R1MainComponentProbe::referencePath(c);
        R1MainComponentProbe::patchName(c).setText("Acid1", false);
        R1MainComponentProbe::saveAsNew(c);
        const auto secondNew = R1MainComponentProbe::referencePath(c);
        require(firstNew != secondNew && firstNew.filename() != "acid1.tb3patch" && secondNew.filename() != "acid1.tb3patch",
                "Save As reused a name-derived id");

        const auto externalBefore = withUnknownFields(tb3::library::PatchCodec::encode(makePatch("External", 77)));
        writeText(secondNew, externalBefore);
        R1MainComponentProbe::save(c);
        require(fileText(secondNew) == externalBefore && R1MainComponentProbe::referencePath(c) != secondNew,
                "stale target was overwritten instead of Save As");

        const auto deleted = R1MainComponentProbe::referencePath(c);
        std::filesystem::remove(deleted);
        R1MainComponentProbe::save(c);
        require(R1MainComponentProbe::referencePath(c) != deleted && !std::filesystem::exists(deleted),
                "deleted reference was not redirected to Save As");

        R1MainComponentProbe::state(c).setIntended("distortion-drive", 88, studio::core::ValueSource::Application, false);
        const auto abortTarget = R1MainComponentProbe::referencePath(c);
        const auto abortBytes = fileText(abortTarget);
        R1MainComponentProbe::confirmReplace(c, false);
        R1MainComponentProbe::save(c);
        require(fileText(abortTarget) == abortBytes && R1MainComponentProbe::state(c).get("distortion-drive").dirty,
                "aborted replace changed file or dirty state");

        const auto missingAfterRestart = R1MainComponentProbe::referencePath(c);
        std::filesystem::remove(missingAfterRestart);
        R1MainComponentProbe::autosave(c);
        R1MainComponentProbe::refresh(c);
        R1MainComponentProbe::confirmReplace(c, true);
        {
            MainComponent restarted;
            R1MainComponentProbe::confirmReplace(restarted, true);
            require(R1MainComponentProbe::referencePath(restarted) == missingAfterRestart,
                    "recovery lost the exact file reference");
            R1MainComponentProbe::save(restarted);
            require(R1MainComponentProbe::referencePath(restarted) != missingAfterRestart,
                    "recovered missing reference did not lead to Save As");
        }
    }

    MainComponent layout;
    for (const auto size : {std::pair{1280, 760}, {900, 600}, {720, 480}}) {
        layout.setSize(size.first, size.second);
        R1MainComponentProbe::showLibrary(layout);
        require(R1MainComponentProbe::libraryViewport(layout).canScrollVertically() || size.first == 1280,
                "Library does not scroll in a constrained layout");
        require(R1MainComponentProbe::saveAs(layout).getWidth() >= 50
                && R1MainComponentProbe::trash(layout).getWidth() >= 50
                && R1MainComponentProbe::restore(layout).getWidth() >= 50,
                "Save As/Trash/Restore is not reachable");
        const auto content = R1MainComponentProbe::libraryContent(layout).getLocalBounds();
        for (auto* child : R1MainComponentProbe::libraryContent(layout).getChildren())
            require(content.contains(child->getBounds()), "Library action outside scroll content");
    }
    std::cout << "save targets: loaded reference != selection, confirmation, Save As, stale/delete/recovery and layouts passed\n";
}

void failureAtomic(const std::filesystem::path& root) {
    tb3::library::PatchLibrary library(root);
    auto expected = library.create(makePatch("Version 1"));
    const auto originalBytes = fileText(expected.sourcePath);

    bool raced = false;
    library.setCommitObserverForTesting([&](const std::filesystem::path& target) {
        if (raced) return;
        raced = true;
        writeText(target, "competing file");
    });
    const auto raceResult = library.create(makePatch("Race"));
    library.setCommitObserverForTesting({});
    require(raced && raceResult.sourcePath != expected.sourcePath, "race injection did not run");
    std::vector<std::string> competitors;
    for (const auto& entry : std::filesystem::directory_iterator(root))
        if (entry.path().extension() == ".tb3patch" && fileText(entry.path()) == "competing file") competitors.push_back(entry.path().string());
    require(competitors.size() == 1, "concurrent no-clobber commit overwrote or duplicated the competitor");

    studio::midi::FakeMidiTransport transport;
    studio::core::StateStore state;
    studio::diagnostics::SessionLog log;
    studio::diagnostics::CapabilityReport capabilities;
    tb3::engine::Tb3Engine engine(transport, state, log, capabilities);
    state.setIntended("cutoff", 99, studio::core::ValueSource::Application, false);
    const auto referenceBefore = state.get("cutoff").presetReferenceValue;

    for (const auto stage : {tb3::library::SaveStage::Prepare, tb3::library::SaveStage::Open,
                             tb3::library::SaveStage::Write, tb3::library::SaveStage::Flush,
                             tb3::library::SaveStage::Close, tb3::library::SaveStage::Verify,
                             tb3::library::SaveStage::Replace}) {
        library.setFaultInjectorForTesting([stage](tb3::library::SaveStage current) { return current != stage; });
        auto changed = expected.patch;
        changed.deviceData.officialValues["distortion-drive"] = 66;
        const auto outcome = tb3::ui::replacePatchAndAdoptReference(engine, library, expected, changed);
        require(!outcome.saved && !outcome.error.empty(), "injected failure reported Saved");
        require(fileText(expected.sourcePath) == originalBytes, "failed replace wrote a partial target");
        require(state.get("cutoff").dirty && state.get("cutoff").presetReferenceValue == referenceBefore,
                "failed replace changed dirty/reference state");
    }
    library.setFaultInjectorForTesting({});

    auto changed = expected.patch;
    changed.deviceData.officialValues["distortion-drive"] = 66;
    const auto committed = tb3::ui::replacePatchAndAdoptReference(engine, library, expected, changed);
    require(committed.saved && committed.entry, "valid replace failed");
    require(!library.trash().empty() && fileText(library.trash().front().path) == originalBytes,
            "replace did not retain the exact previous version");
    const auto staleBytes = fileText(expected.sourcePath);
    writeText(expected.sourcePath, tb3::library::PatchCodec::encode(makePatch("External", 91)));
    throws([&] { library.replace(expected, changed); }, "stale expected version was replaced");
    require(fileText(expected.sourcePath) != staleBytes, "test premise: external content did not change");

    auto commitRace = library.verify(committed.entry->sourcePath, {});
    library.setCommitObserverForTesting([&](const std::filesystem::path& target) {
        if (target == commitRace.sourcePath) writeText(target, "last-second change");
    });
    throws([&] { library.replace(commitRace, changed); }, "last-second stale target was overwritten");
    library.setCommitObserverForTesting({});
    require(fileText(commitRace.sourcePath) == "last-second change", "last-second competitor was not preserved");

#ifdef _WIN32
    auto locked = library.create(makePatch("Locked"));
    const auto lockedBytes = fileText(locked.sourcePath);
    auto* handle = CreateFileW(locked.sourcePath.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(handle != INVALID_HANDLE_VALUE, "could not open required lock fixture");
    throws([&] { library.replace(locked, changed); }, "replace over a locked file reported success");
    CloseHandle(handle);
    require(fileText(locked.sourcePath) == lockedBytes, "locked-file failure changed original");
#endif
    std::cout << "failure atomic: no-clobber race, all injected stages, dirty preservation, stale target, backup and lock passed\n";
}

void metadata(const std::filesystem::path& root) {
    tb3::library::PatchLibrary library(root);
    const auto path = root / "manual-name.tb3patch";
    auto base = makePatch("Before", 42);
    base.metadata.category = "old-category";
    base.metadata.notes = "old-notes";
    base.metadata.tags = {"old"};
    base.metadata.favorite = false;
    const auto source = withUnknownFields(tb3::library::PatchCodec::encode(base));
    writeText(path, source);
    const auto original = library.verify(path, {});
    auto edited = original.patch.metadata;
    edited.name = "After Ω";
    edited.category = "Bass";
    edited.notes = "Note";
    edited.tags = {"acid", "favorite"};
    edited.favorite = true;
    const auto updated = library.updateMetadata(original, edited);
    require(updated.sourcePath == path && updated.patch.metadata.id == original.patch.metadata.id,
            "metadata update moved the file or changed its id");
    require(updated.patch.metadata.createdAt == base.metadata.createdAt
            && updated.patch.metadata.modifiedAt == base.metadata.modifiedAt
            && updated.patch.metadata.origin == base.metadata.origin,
            "metadata update changed time/origin fields");
    requireDeviceEqual(updated.patch, original.patch, "metadata update");
    const auto updatedText = fileText(path);
    require(updatedText.find("futureMeta") != std::string::npos && updatedText.find("\"ratio\":1.5") != std::string::npos
            && updatedText.find("\"nothing\":null") != std::string::npos && updatedText.find("Ω") != std::string::npos,
            "compatible unknown JSON fields were lost");

    const auto duplicate = library.duplicate(updated, "Duplicated");
    require(duplicate.patch.metadata.id != updated.patch.metadata.id && duplicate.patch.metadata.name == "Duplicated",
            "duplicate did not allocate an independent id/name");
    requireDeviceEqual(duplicate.patch, updated.patch, "duplicate");
    require(updated.patch.completeness == tb3::library::Completeness::Partial
            && duplicate.patch.completeness == tb3::library::Completeness::Partial,
            "Partial completeness changed");
    require(fileText(duplicate.sourcePath).find("futureMeta") != std::string::npos, "duplicate lost unknown fields");
    auto complete = base;
    complete.completeness = tb3::library::Completeness::Complete;
    const auto completePath = root / "complete.tb3patch";
    writeText(completePath, withUnknownFields(tb3::library::PatchCodec::encode(complete)));
    const auto completeUpdated = library.updateMetadata(library.verify(completePath, {}), edited);
    require(completeUpdated.patch.completeness == tb3::library::Completeness::Complete,
            "Complete completeness changed");
    const auto oldWorking = makePatch("Unrelated working", 120);
    require(duplicate.patch.deviceData.officialValues.at("distortion-drive") == 42
            && oldWorking.deviceData.officialValues.at("distortion-drive") == 120,
            "duplicate used working data instead of the selected saved patch");
    std::cout << "metadata: stable id, selected-source duplicate, raw/performance/extended/times/origin/unknown JSON passed\n";
}

juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* result = new juce::DynamicObject();
    for (const auto& [key, value] : properties) result->setProperty(key, value);
    return juce::var(result);
}

void installPlaybackPattern(tb3::patternlab::Controller& lab) {
    lab.setPostFunction({});
    std::uint64_t view = 0;
    view = lab.attachView([&](const juce::String& text) {
        juce::var message;
        juce::JSON::parse(text, message);
        if (message.hasProperty("type")) {
            auto response = object({{"v", 1}, {"id", message["id"]}, {"ok", true},
                                    {"result", object({{"applied", true}})}});
            lab.receiveFromView(view, juce::JSON::toString(response, true), [](const juce::String&) {});
        }
        return true;
    });
    int request = 0;
    const auto send = [&](const juce::String& type, const juce::var& payload) {
        auto envelope = object({{"v", 1}, {"id", "r1-" + juce::String(++request)}, {"type", type}, {"payload", payload}});
        juce::var response;
        lab.receiveFromView(view, juce::JSON::toString(envelope, true), [&](const juce::String& text) {
            juce::JSON::parse(text, response);
        });
        return response;
    };
    send("hello", object({{"side", "web"}, {"maxVersion", 1}}));
    juce::Array<juce::var> steps;
    for (int i = 0; i < 16; ++i) steps.add(object({{"e", "n"}, {"p", 36 + i % 3}}));
    const auto pattern = object({{"format", "apl-pattern"}, {"version", 1}, {"id", "r1-playback"},
        {"length", 16}, {"stepsPerBeat", 4}, {"tempo", 120}, {"steps", juce::var(steps)}});
    const auto saved = send("savePattern", object({{"pattern", pattern}}));
    require(saved["ok"].equals(true), "could not install playback control pattern");
    lab.detachView(view);
}

void noMidi(const std::filesystem::path& data) {
    useDataDirectory(data);
    tb3::library::PatchLibrary setup(data / "Library");
    setup.create(makePatch("Local", 33));
    MainComponent c;
    std::vector<std::vector<std::uint8_t>> output;
    require(R1MainComponentProbe::transport(c).openWithSendFunctionForTesting(
        [&](const std::vector<std::uint8_t>& message) { output.push_back(message); }), "fake transport did not open");
    const std::vector<std::uint8_t> identityReply {0xf0, 0x7e, 0x10, 0x06, 0x02, 0x41, 0x7b, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf7};
    R1MainComponentProbe::transport(c).injectForTesting(identityReply);
    R1MainComponentProbe::tick(c);
    output.clear();
    R1MainComponentProbe::confirmReplace(c, true);
    R1MainComponentProbe::confirmTrash(c);
    R1MainComponentProbe::confirmRestore(c);
    R1MainComponentProbe::refresh(c);
    require(R1MainComponentProbe::select(c, "Local"), "local patch not listed");
    require(output.empty(), "selection emitted MIDI");
    R1MainComponentProbe::load(c);
    require(R1MainComponentProbe::state(c).get("distortion-drive").workingValue == std::optional(33)
            && R1MainComponentProbe::state(c).get("distortion-drive").confidence == studio::core::Confidence::Assumed
            && output.empty(), "local load confused local/device state or emitted MIDI");
    R1MainComponentProbe::saveAsNew(c);
    R1MainComponentProbe::duplicate(c);
    R1MainComponentProbe::category(c).setText("Bass", false);
    R1MainComponentProbe::notes(c).setText("offline", false);
    R1MainComponentProbe::metadata(c);
    R1MainComponentProbe::selectedName(c).setText("Renamed", false);
    R1MainComponentProbe::rename(c);
    R1MainComponentProbe::moveToTrash(c);
    R1MainComponentProbe::restoreTrash(c);
    require(output.empty(), "library action emitted MIDI");

    auto& lab = R1MainComponentProbe::patternLab(c);
    installPlaybackPattern(lab);
    lab.setHardwarePlaybackReleased(true);
    const auto start = std::chrono::steady_clock::now();
    lab.play(start);
    require(lab.playing(), "playback control did not start");
    output.clear();
    require(R1MainComponentProbe::select(c, "Local"), "playback selection fixture missing");
    R1MainComponentProbe::saveAsNew(c);
    R1MainComponentProbe::duplicate(c);
    require(output.empty() && lab.playing(), "library actions added playback messages or stopped the source");
    lab.tick(start + std::chrono::milliseconds(200));
    require(R1MainComponentProbe::transport(c).flush(), "playback control messages did not flush");
    require(!output.empty(), "playback control run emitted no notes; comparison premise failed");
    output.clear();
    R1MainComponentProbe::category(c).setText("During playback", false);
    R1MainComponentProbe::metadata(c);
    require(output.empty() && lab.playing(), "metadata added messages to the playback control stream");
    lab.panic();
    require(R1MainComponentProbe::transport(c).flush(), "playback panic did not flush");
    output.clear();
    R1MainComponentProbe::transport(c).close();
    require(R1MainComponentProbe::transport(c).openWithSendFunctionForTesting(
        [&](const std::vector<std::uint8_t>& message) { output.push_back(message); }), "fake reconnect failed");
    R1MainComponentProbe::tick(c);
    require(output.empty(), "library action replayed after reconnect");
    std::cout << "no midi: real UI/controller actions through fake transport emitted zero messages and replayed nothing\n";
}

using Test = void(*)(const std::filesystem::path&);

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: tb3_r1_tests <tb3_r1_identity|tb3_r1_trash|tb3_r1_save_targets|tb3_r1_failure_atomic|tb3_r1_metadata|tb3_r1_no_midi>\n";
        return 2;
    }
    const std::string name = argv[1];
    const std::pair<const char*, Test> cases[] {
        {"tb3_r1_identity", identity}, {"tb3_r1_trash", trashCase}, {"tb3_r1_save_targets", saveTargets},
        {"tb3_r1_failure_atomic", failureAtomic}, {"tb3_r1_metadata", metadata}, {"tb3_r1_no_midi", noMidi}
    };
    const auto found = std::find_if(std::begin(cases), std::end(cases), [&](const auto& item) { return name == item.first; });
    if (found == std::end(cases)) return 2;
    const auto root = testRoot(name);
    try {
        juce::ScopedJuceInitialiser_GUI juce;
        found->second(root);
        std::filesystem::remove_all(root);
        std::cout << "PASS " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        std::filesystem::remove_all(root);
        return 1;
    }
}
