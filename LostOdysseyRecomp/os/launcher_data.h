#pragma once

#include <cstdlib>
#include <filesystem>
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
}
