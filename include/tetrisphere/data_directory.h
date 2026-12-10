#pragma once

#include <SDL.h>
#include <cstdlib>
#include <filesystem>

namespace tetrisphere {

// Every file the game makes (imported ROM, saves, settings, diagnostics) lives
// in one data directory. Resolution order:
//   1. RECOMPLAUNCHER_DATA: RecompLauncher's {data} folder (<install>/recompdata).
//      It wins over every other choice so the launcher can move, back up and
//      update the game as one folder.
//   2. TETRISPHERE_DATA_DIR: explicit override for QA sessions and the bundled
//      installer.
//   3. This program running from its mounted AppImage (read-only): the per-user
//      data folder.
//   4. Otherwise the portable data/ folder beside the executable.
inline std::filesystem::path application_data_directory() {
    for (const char* name : {"RECOMPLAUNCHER_DATA", "TETRISPHERE_DATA_DIR"}) {
        if (const char* override = std::getenv(name);
            override != nullptr && *override != '\0') {
            return std::filesystem::u8path(override);
        }
    }
    char* base = SDL_GetBasePath();
    if (base == nullptr) return {};
    auto directory = std::filesystem::u8path(base);
    SDL_free(base);
    directory = directory.lexically_normal();
    if (directory.filename().empty()) directory = directory.parent_path();
    // Only this program's own AppImage counts: APPIMAGE and APPDIR leak from
    // other AppImages to their children, so the executable must live in APPDIR.
    const char* appimage = std::getenv("APPIMAGE");
    const char* appdir = std::getenv("APPDIR");
    if (appimage != nullptr && *appimage != '\0' && appdir != nullptr && *appdir != '\0') {
        auto mount = std::filesystem::u8path(appdir).lexically_normal();
        if (mount.filename().empty()) mount = mount.parent_path();
        const auto relative = directory.lexically_relative(mount);
        if (!relative.empty() && *relative.begin() != "..") {
            char* preferences = SDL_GetPrefPath("", "Blocksphere");
            if (preferences == nullptr) return {};
            auto user_directory = std::filesystem::u8path(preferences);
            SDL_free(preferences);
            user_directory = user_directory.lexically_normal();
            if (user_directory.filename().empty()) user_directory = user_directory.parent_path();
            return user_directory;
        }
    }
    return directory / "data";
}

} // namespace tetrisphere
