#pragma once

#include "studio/core/StateStore.h"
#include "tb3/protocol/ProtocolMap.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <stdexcept>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace tb3::library {

std::string sha256Hex(std::string_view input);

namespace core = ::studio::core;

enum class Completeness { Complete, Partial };

struct PatchMetadata {
    std::string id;
    std::string name;
    std::set<std::string> tags;
    bool favorite { false };
    std::string category;
    std::string notes;
    std::string origin;
    std::string createdAt;
    std::string modifiedAt;
};

struct DeviceData {
    std::map<core::ParameterId, int> officialValues;
    std::map<core::ParameterId, int> performanceSnapshot;
    std::set<protocol::BlockId> includedBlocks;
    std::map<protocol::BlockId, std::vector<std::uint8_t>> rawBlocks;
    // Optional EFFECT knob target (8-bit ID of 10 00 14 06). Absent in older presets;
    // absent means "do not touch the device assignment".
    std::optional<std::uint8_t> effectAssignment;
};

inline constexpr int extendedProtocolVersion = 1;

struct ExtendedDeviceData {
    int protocolVersion { extendedProtocolVersion };
    std::map<core::ParameterId, int> values;
};

struct Patch {
    PatchMetadata metadata;
    DeviceData deviceData;
    std::optional<ExtendedDeviceData> extended;
    Completeness completeness { Completeness::Partial };
    std::string sourceJson;
};

struct PatchDiff {
    core::ParameterId parameter;
    std::optional<int> patchValue;
    std::optional<int> currentValue;
    core::Confidence currentConfidence { core::Confidence::Unknown };
};

class PatchCodec {
public:
    [[nodiscard]] static std::string encode(const Patch& patch);
    [[nodiscard]] static Patch decode(std::string_view text);
    [[nodiscard]] static std::string encodeWithMetadata(const Patch& patch, const PatchMetadata& metadata);
};

// R2 F07: every library file is written atomically. Stages of one save, in order.
enum class SaveStage { Prepare, Open, Write, Flush, Close, Verify, Replace };
[[nodiscard]] std::string toString(SaveStage stage);

// Thrown when a save did not commit. The previous file at the target (if any)
// is unchanged and no temporary file is left behind.
class SaveError : public std::runtime_error {
public:
    SaveError(SaveStage stage, std::filesystem::path target, const std::string& detail);
    [[nodiscard]] SaveStage stage() const { return stage_; }
    [[nodiscard]] const std::filesystem::path& target() const { return target_; }

private:
    SaveStage stage_;
    std::filesystem::path target_;
};

// Test seam: returning false makes that stage fail as if the OS had reported an
// I/O error (e.g. a full volume). Never set in the product.
using SaveFaultInjector = std::function<bool(SaveStage)>;
using CommitObserver = std::function<void(const std::filesystem::path&)>;

// R2 F07 as a reusable unit (I1: the Pattern Lab store writes the same way):
// temporary file next to the target, every I/O result checked, flushed to the
// device, read back, then one rename. Throws SaveError; the previous target is
// unchanged and no temporary file is left behind.
void writeFileAtomically(const std::filesystem::path& target, const std::string& content,
                         const SaveFaultInjector& injector = {});
// Same checked write, but the final rename fails if the target exists by then.
// The observer runs immediately before that atomic no-clobber commit.
void writeFileNoClobber(const std::filesystem::path& target, const std::string& content,
                        const SaveFaultInjector& injector = {}, const CommitObserver& commitObserver = {});
// Moves a defective file aside as <stem>.corrupt-<stamp>-<n><ext>.bad next to it.
// Returns the new path or an empty path when the move failed.
[[nodiscard]] std::filesystem::path quarantineFile(const std::filesystem::path& file);

// R2 F08: recovery is its own small schema next to the exchange patch. It keeps
// the user's work and change intent, never device truth: on restart every value
// is reconstructed as unconfirmed (ASSUMED) and nothing is replayed to a device.
struct RecoveredParameter {
    int working {};
    // Set when the value was a local change not yet confirmed by the device
    // (pending, conflicting or written-but-unverified).
    std::optional<int> intended;
    std::optional<int> reference;
    bool pending { false };
    // AC5/R08: not part of the loaded patch (optional field, absent = false).
    // Such a value has no reference, so its dirty flag is stored explicitly.
    bool outsideReference { false };
    bool dirty { false };
};

inline constexpr int recoverySchemaVersion = 1;

struct RecoverySnapshot {
    int version { recoverySchemaVersion };
    std::string savedAt;
    bool extendedLayerEnabled { false };
    // Library patch the reference values came from (empty = none).
    std::string referenceId;
    std::string referenceName;
    std::string referenceFile;
    std::string referenceDigest;
    std::map<core::ParameterId, RecoveredParameter> parameters;
};

class RecoveryCodec {
public:
    [[nodiscard]] static std::string encode(const RecoverySnapshot& snapshot);
    [[nodiscard]] static RecoverySnapshot decode(std::string_view text);
};

enum class RecoveryStatus { None, Restored, Corrupt };

struct RecoveryLoad {
    RecoveryStatus status { RecoveryStatus::None };
    std::optional<RecoverySnapshot> snapshot;
    // True when the snapshot came from the pre-C3 working-state patch, which
    // carried values only (no pending/reference context).
    bool legacy { false };
    std::string error;
    // Where a defective file was moved; empty if it could not be moved.
    std::filesystem::path quarantinedAs;
};

// Autosave loss boundary (R2 F08): the app writes the recovery file every
// `autosaveInterval` and on regular shutdown. After an abrupt process loss,
// changes from at most the last interval can be missing. A crash during the
// write itself leaves the previous recovery file intact (atomic replace).
inline constexpr std::chrono::seconds autosaveInterval { 5 };

// E1b/S3: a library file that cannot be read is reported, never skipped silently.
struct UnreadablePatchFile {
    std::filesystem::path path;
    std::string error;
};

struct LibraryEntry {
    Patch patch;
    std::filesystem::path sourcePath;
    std::string digest;
};

struct TrashEntry {
    std::filesystem::path path;
    std::filesystem::path originalPath;
    std::string originalName;
    std::string digest;
};

enum class RestoreConflict { Abort, KeepBoth };

struct LibrarySearch {
    std::vector<Patch> patches;
    std::vector<LibraryEntry> entries;
    std::vector<UnreadablePatchFile> unreadable; // independent of the search filters
};

class PatchLibrary {
public:
    explicit PatchLibrary(std::filesystem::path root);
    // Atomic no-clobber creation at the patch's explicit id. Existing targets
    // are never replaced; use replace() with a verified LibraryEntry instead.
    void save(const Patch& patch);
    [[nodiscard]] Patch load(const std::string& id) const;
    [[nodiscard]] LibraryEntry create(Patch patch);
    [[nodiscard]] LibraryEntry verify(const std::filesystem::path& sourcePath,
                                      const std::string& expectedDigest) const;
    [[nodiscard]] LibraryEntry replace(const LibraryEntry& expected, const Patch& patch);
    [[nodiscard]] LibraryEntry updateMetadata(const LibraryEntry& expected, const PatchMetadata& metadata);
    [[nodiscard]] LibraryEntry duplicate(const LibraryEntry& expected, const std::string& newName);
    [[nodiscard]] TrashEntry moveToTrash(const LibraryEntry& expected);
    [[nodiscard]] std::vector<TrashEntry> trash() const;
    [[nodiscard]] LibraryEntry restore(const TrashEntry& entry, RestoreConflict conflict = RestoreConflict::Abort);
    [[nodiscard]] std::vector<Patch> search(std::string_view text,
                                            std::optional<std::string> tag = std::nullopt,
                                            bool favoritesOnly = false) const;
    [[nodiscard]] LibrarySearch searchReport(std::string_view text,
                                             std::optional<std::string> tag = std::nullopt,
                                             bool favoritesOnly = false) const;
    // Atomic like save(); throws SaveError.
    void saveRecovery(const RecoverySnapshot& snapshot);
    // Never throws for defective content: a defective recovery file is moved
    // aside and reported as Corrupt, so the app can start offline without it.
    [[nodiscard]] RecoveryLoad loadRecovery();
    // Moves the current recovery file aside (e.g. when its values were rejected).
    std::filesystem::path quarantineRecovery();
    [[nodiscard]] const std::filesystem::path& root() const;
    [[nodiscard]] std::filesystem::path recoveryPath() const;
    [[nodiscard]] std::filesystem::path legacyRecoveryPath() const;

    void setFaultInjectorForTesting(SaveFaultInjector injector);
    void setCommitObserverForTesting(CommitObserver observer) { commitObserver_ = std::move(observer); }

private:
    std::filesystem::path pathFor(const std::string& id) const;
    LibraryEntry replaceBytes(const LibraryEntry& expected, const std::string& content);
    TrashEntry backupToTrash(const LibraryEntry& expected, const std::string& content);
    void writeAtomically(const std::filesystem::path& target, const std::string& content,
                         const std::string& expectedDigest = {});
    std::filesystem::path quarantine(const std::filesystem::path& file);
    std::filesystem::path root_;
    SaveFaultInjector faultInjector_;
    CommitObserver commitObserver_;
};

[[nodiscard]] RecoverySnapshot captureRecovery(const core::StateStore& state,
                                               const protocol::ParameterRegistry& registry,
                                               bool includeExtended,
                                               std::string referenceId = {},
                                               std::string referenceName = {},
                                               std::string referenceFile = {},
                                               std::string referenceDigest = {});

[[nodiscard]] Patch capturePatch(const std::string& id, const std::string& name,
                                  const core::StateStore& state,
                                  const protocol::ParameterRegistry& registry,
                                  bool includeExtended = false);
[[nodiscard]] std::vector<PatchDiff> compare(const Patch& patch, const core::StateStore& state,
                                             bool includeExtended = false);

} // namespace tb3::library
