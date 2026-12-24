#pragma once

#include <os/platform.h>
#include <os/launcher_data.h>
#include <cstdlib>
#include <filesystem>
#include <string>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace os::user_paths
{
    inline bool g_usePortableLayout = true;
    inline std::filesystem::path g_executableDirectory;
    // RecompLauncher's data folder once a Linux portable layout uses it.
    inline std::filesystem::path g_launcherDataRoot;
    inline bool IsExecutableDirWritable(const std::filesystem::path& path);
    inline void Initialize(const std::filesystem::path& executableDirectory)
    {
        g_executableDirectory = executableDirectory;
        g_launcherDataRoot.clear();
#ifdef _WIN32
        g_usePortableLayout = true;
#elif LO_PLATFORM_ANDROID || LO_PLATFORM_IOS
        g_usePortableLayout = false;
#elif LO_PLATFORM_APPLE
        // Never write into an app bundle: it may be user-writable, but changing
        // its contents breaks the code signature. Plain folders stay portable.
        const auto directory = executableDirectory.generic_string();
        g_usePortableLayout = directory.find(".app/Contents/") == std::string::npos &&
            IsExecutableDirWritable(executableDirectory);
#else
        // RecompLauncher plays the unpacked AppImage from a folder of its own
        // and passes a data folder: keep everything there, portable.
        std::error_code launcherDataError;
        if (const auto launcherData = launcher_data::Directory();
            !launcherData.empty() &&
            (std::filesystem::create_directories(launcherData, launcherDataError), !launcherDataError))
        {
            g_usePortableLayout = true;
            g_launcherDataRoot = launcherData;
            return;
        }
        // Extract-and-run AppImages have a writable temporary executable
        // directory. Keep their persistent files in XDG storage, just as when
        // the same AppImage is mounted read-only through FUSE.
        const char* appImage = std::getenv("APPIMAGE");
        g_usePortableLayout = (appImage == nullptr || *appImage == '\0') &&
            IsExecutableDirWritable(executableDirectory);
#endif
    }
    namespace detail
    {
        inline std::filesystem::path EnvironmentPath(const char* name,
                                                      const std::filesystem::path& fallback)
        {
            const char* value = std::getenv(name);
            return value != nullptr && *value != '\0' ? std::filesystem::path(value) : fallback;
        }
#if LO_PLATFORM_IOS
        // iOS: HOME is the app's sandbox container. Everything lives in
        // Documents, which Finder file sharing shows: the player copies the
        // installed game/ folder there and can read logs back.
        inline std::filesystem::path DocumentsPath()
        {
            return EnvironmentPath("HOME", std::filesystem::path{}) / "Documents";
        }
#elif LO_PLATFORM_APPLE
        // macOS keeps per-user app files under ~/Library, not the XDG directories.
        inline std::filesystem::path LibraryPath(const char* folder)
        {
            return EnvironmentPath("HOME", std::filesystem::path{}) / "Library" / folder / "LostOdysseyRecomp";
        }
#endif
    }

    inline std::filesystem::path ConfigDir(const std::filesystem::path& executableDirectory = {})
    {
#ifdef _WIN32
        return executableDirectory.empty() ? std::filesystem::current_path() : executableDirectory;
#elif LO_PLATFORM_ANDROID
        return g_executableDirectory / "config";
#elif LO_PLATFORM_IOS
        return detail::DocumentsPath();
#elif LO_PLATFORM_APPLE
        return detail::LibraryPath("Application Support");
#else
        const auto home = detail::EnvironmentPath("HOME", std::filesystem::path{});
        return detail::EnvironmentPath("XDG_CONFIG_HOME", home / ".config") / "lost-odyssey-recomp";
#endif
    }

    inline std::filesystem::path DataDir(const std::filesystem::path& executableDirectory = {})
    {
#ifdef _WIN32
        return executableDirectory.empty() ? std::filesystem::current_path() : executableDirectory;
#elif LO_PLATFORM_ANDROID
        return g_executableDirectory;
#elif LO_PLATFORM_IOS
        return detail::DocumentsPath();
#elif LO_PLATFORM_APPLE
        return detail::LibraryPath("Application Support");
#else
        if (std::getenv("FLATPAK_ID") != nullptr || std::filesystem::exists("/.flatpak-info"))
            return "/var/data";
        const auto home = detail::EnvironmentPath("HOME", std::filesystem::path{});
        return detail::EnvironmentPath("XDG_DATA_HOME", home / ".local/share") / "lost-odyssey-recomp";
#endif
    }

    inline std::filesystem::path StateDir(const std::filesystem::path& executableDirectory = {})
    {
#ifdef _WIN32
        return executableDirectory.empty() ? std::filesystem::current_path() : executableDirectory;
#elif LO_PLATFORM_ANDROID
        return g_executableDirectory / "state";
#elif LO_PLATFORM_IOS
        return detail::DocumentsPath();
#elif LO_PLATFORM_APPLE
        return detail::LibraryPath("Logs");
#else
        const auto home = detail::EnvironmentPath("HOME", std::filesystem::path{});
        return detail::EnvironmentPath("XDG_STATE_HOME", home / ".local/state") / "lost-odyssey-recomp";
#endif
    }

    inline bool IsExecutableDirWritable(const std::filesystem::path& path)
    {
        if (!std::filesystem::is_directory(path))
            return false;
#ifdef _WIN32
        return _waccess(path.c_str(), 2) == 0;
#else
        return access(path.c_str(), W_OK) == 0;
#endif
    }
    inline bool UsePortableLayout() { return g_usePortableLayout; }
    // The running executable's directory; empty before Initialize.
    inline const std::filesystem::path& ExecutableDir() { return g_executableDirectory; }
    // The folder a portable layout keeps settings, saves and mods in: the
    // executable's, or RecompLauncher's data folder on Linux.
    inline std::filesystem::path PortableRoot(const std::filesystem::path& executableDirectory)
    {
        return g_launcherDataRoot.empty() ? executableDirectory : g_launcherDataRoot;
    }

    // Bundled read-only assets follow the executable rather than the working
    // directory. Windows/dev folders use assets/, installed Linux packages use
    // share/lost-odyssey-recomp beside bin/, and macOS bundles use Resources/.
    inline std::filesystem::path AssetPath(const std::filesystem::path& relative)
    {
        const auto& executable = ExecutableDir();
        for (const auto& root : {executable / "assets",
                                executable.parent_path() / "share/lost-odyssey-recomp",
                                executable.parent_path() / "Resources/assets"}) {
            std::error_code error;
            if (std::filesystem::exists(root / relative, error)) return root / relative;
        }
        return executable / "assets" / relative;
    }

    // Portable launches deliberately retain the working-directory settings
    // contract, including isolated --game launches. Read-only installations
    // use the same XDG path for startup detection, preferences, and persistence.
    inline std::filesystem::path SettingsPath()
    {
        return UsePortableLayout() ? std::filesystem::path("settings.ini") : ConfigDir() / "settings.ini";
    }

    inline std::filesystem::path ProfileDir()
    {
        return detail::EnvironmentPath("LO_PROFILE_DIR",
            UsePortableLayout() ? std::filesystem::path("profile") : DataDir() / "profile");
    }

    inline std::filesystem::path SaveDir()
    {
        return detail::EnvironmentPath("LO_SAVE_DIR",
            (UsePortableLayout() ? std::filesystem::current_path() : DataDir()) / "save");
    }
}
