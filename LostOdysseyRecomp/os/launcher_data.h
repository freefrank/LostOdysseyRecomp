#pragma once

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

// RecompLauncher passes the game's data folder as RECOMPLAUNCHER_DATA. Its
// backups, cloud saves, Uninstall and Move look after that folder; files
// written beside the executable are outside it.
namespace os::launcher_data
{
    inline std::filesystem::path Directory()
    {
        const char* value = std::getenv("RECOMPLAUNCHER_DATA");
        if (value == nullptr || *value == '\0') return {};
        std::error_code error;
        auto path = std::filesystem::absolute(std::filesystem::path(value), error);
        return error ? std::filesystem::path(value) : path.lexically_normal();
    }

    // Up to v1.2.0 the unpacked Linux AppImage wrote beside its executable, and
    // the launcher profile named another save folder, so launcher backups hold
    // none of it. Copy each item the data folder lacks; the originals stay.
    // Each copy gets its name only once whole, so an interrupted one is retried.
    inline void CopyEarlierFiles(const std::filesystem::path& program, const std::filesystem::path& data)
    {
        namespace fs = std::filesystem;
        for (const char* name : {"save", "profile", "settings.ini"})
        {
            const auto from = program / name, to = data / name, partial = data / (std::string(name) + ".partial");
            std::error_code error;
            if (!fs::exists(from, error) || error) continue;
            // An empty folder holds nothing to lose; anything else is the player's.
            const bool present = fs::exists(to, error);
            if (error || (present && (!fs::is_directory(to, error) || !fs::is_empty(to, error) || error))) continue;
            fs::remove_all(partial, error);
            if (!error) fs::copy(from, partial, fs::copy_options::recursive, error);
            if (!error) fs::rename(partial, to, error);
            if (!error) continue;
            std::fprintf(stderr, "Could not copy %s to %s: %s\n", from.string().c_str(), to.string().c_str(), error.message().c_str());
            fs::remove_all(partial, error);
        }
    }
}
