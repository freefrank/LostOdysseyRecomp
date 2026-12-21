#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace install
{
class Error : public std::runtime_error
{
public:
    explicit Error(std::string message, bool cancelled = false)
        : std::runtime_error(message), cancelled_(cancelled) {}
    bool cancelled() const { return cancelled_; }

private:
    bool cancelled_ = false;
};

enum class Kind { Folder, Iso, God };

struct DiscInfo
{
    std::filesystem::path path;
    Kind kind = Kind::Folder;
    uint32_t files = 0;
    uint64_t bytes = 0;
    uint32_t disc = 0;
    uint32_t discs = 4;
    uint32_t version = 0;
    uint32_t base = 0;
    std::string title;
    std::string media;
    std::string edition;
    bool alreadyInstalled = false;
};

struct DlcPackageInfo
{
    std::filesystem::path path;
    std::string contentId;
    std::string displayName;
    uint32_t licenseMask = 0;
    std::string format;
    uint32_t files = 0;
    uint64_t bytes = 0;
};

struct Scan
{
    std::vector<DiscInfo> discs;
    std::vector<DlcPackageInfo> packages;
    std::vector<std::pair<std::filesystem::path, std::string>> rejected;
};

struct ContentScan
{
    std::vector<DiscInfo> discs;
    std::vector<DlcPackageInfo> packages;
    std::vector<std::pair<std::filesystem::path, std::string>> rejected;
};

struct InstallResult
{
    std::vector<int> discs;
    std::vector<std::string> dlcImported;
    std::vector<std::string> dlcUnchanged;
    std::string destination;
    std::string warning;
    std::string error;
    bool cancelled = false;
    uint64_t sharedBytes = 0; // disc archive copies stored as links to an identical copy on another disc
};

struct CompactResult
{
    uint64_t freedBytes = 0;  // copies this run replaced; copy-on-write clones of an earlier run count again
    uint64_t sharedBytes = 0; // archive copies now stored once, including earlier runs and imports
    uint32_t replaced = 0;    // copies this run replaced with a shared file
    uint32_t failed = 0;      // identical copies the file system would not share, or unreadable ones
};

using Progress = std::function<void(uint64_t done, uint64_t total, std::string_view label)>;
using Cancelled = std::function<bool()>;
// Called after all selected slots are published but before old slots are deleted.
// Throw on path-persistence failure to restore every selected old slot.
using Commit = std::function<void(const InstallResult&)>;

// The headless setup step's record of a finished build in a game folder. Every
// import into the folder removes it, since the folder then holds other content.
inline constexpr std::string_view BuildMarkerName = ".lo-build-version";

// Holds <root>/.import.lock: one import or compaction per game folder at a time.
// A killed run does not block the next one: Windows deletes the file when the
// handle closes, and elsewhere the flock ends with the process. Imports this
// thread runs into the same folder while it is held share it. Throws Error
// when another run owns the folder.
class DestinationLock
{
public:
    explicit DestinationLock(const std::filesystem::path& root);
    DestinationLock(const DestinationLock&) = delete;
    DestinationLock& operator=(const DestinationLock&) = delete;
    struct Handle;

private:
    std::shared_ptr<Handle> handle_;
};

std::vector<std::filesystem::path> Discover(const std::filesystem::path& path);
Scan ScanSource(const std::filesystem::path& path, const Cancelled& cancelled = {});

// Comprehensive discovery and scanning for both Discs and STFS DLC packages
ContentScan ScanContent(const std::vector<std::filesystem::path>& paths, const Cancelled& cancelled = {},
                        const std::filesystem::path& destination = {});
inline ContentScan ScanContent(const std::filesystem::path& path, const Cancelled& cancelled = {})
{
    return ScanContent(std::vector<std::filesystem::path>{path}, cancelled);
}

std::vector<int> InstallDiscs(const std::filesystem::path& source,
                              const std::filesystem::path& gameDir,
                              const Progress* progress,
                              const Cancelled* cancelled);
inline std::vector<int> InstallDiscs(const std::filesystem::path& source,
                                     const std::filesystem::path& gameDir,
                                     const Progress& progress = {},
                                     const Cancelled& cancelled = {})
{
    return InstallDiscs(source, gameDir, progress ? &progress : nullptr, cancelled ? &cancelled : nullptr);
}

// Integrated install for scanned discs and DLC packages
InstallResult InstallContent(const ContentScan& selection,
                              const std::filesystem::path& destination,
                              const Progress& progress = {},
                              const Cancelled& cancelled = {});

// Replace only selected discN and dlc/<contentId> slots. `destination` must be
// the exact installation root, even if its own name is discN. A root with
// a flat default.xex requires a separate destination when replacing discs.
// Persist result.destination in commit; failure rolls back before returning.
// commit is skipped (with a warning) when a DLC-only destination has no bootable
// default.xex or disc1/default.xex; do not make such a new root the game default.
InstallResult ReimportContent(const ContentScan& selection,
                              const std::filesystem::path& destination,
                              const Progress& progress = {},
                              const Cancelled& cancelled = {},
                              const Commit& commit = {});

// Stores disc archives that are identical on several discN folders once: after
// comparing SHA-256 digests, each later copy is atomically replaced by a link
// (or a copy-on-write clone) of the first. Every discN folder stays complete.
// Safe to interrupt; holds .import.lock. `gameFolder` may also be a discN folder.
CompactResult CompactGameData(const std::filesystem::path& gameFolder, const Progress& progress = {},
                              const Cancelled& cancelled = {});

// Cheap, read-only estimate from archive names, sizes and file identities in the
// four discN folders; never reads archive contents. Same-sized different content
// and existing copy-on-write clones may overestimate the space compaction frees.
// Already hard-linked copies and missing discs do not contribute to the estimate.
uint64_t EstimateCompactGameDataBytes(const std::filesystem::path& gameFolder);

// Tests the compactor's link/clone and atomic replacement using tiny temporary
// files on the installation's file system. Leaves archives untouched and removes
// the probe files before returning, including when sharing is unsupported.
bool CanShareGameData(const std::filesystem::path& gameFolder);

std::filesystem::path DefaultGameDirectory(const std::filesystem::path& executableDirectory);
bool WriteGamePath(const std::filesystem::path& executableDirectory,
                   const std::filesystem::path& gameDirectory,
                   std::string& error);

#ifdef LO_IMPORT_TESTING
void SetTestDlcWriteFailure(std::string_view filename, std::string_view stage);
void SetTestDiscWriteFailure(std::string_view filename, std::string_view stage);
void SetTestPublishFailure(std::string_view slot, std::string_view stage);
// "link": sharing fails (copies are kept); "no-clone": hard links only;
// "rename": stop after the temporary link.
void SetTestShareFailure(std::string_view stage);
#endif
}
