#pragma once

#include <cstdlib>
#include <optional>
#include <string_view>

// RecompLauncher integration (see docs/RECOMPLAUNCHER.md). Every game it starts
// receives RECOMPLAUNCHER=1, RECOMPLAUNCHER_MODE (bigpicture|desktop) and
// RECOMPLAUNCHER_PAD (xbox|playstation); the data folder arrives as
// RECOMPLAUNCHER_DATA and is handled by application_data_directory().

namespace tetrisphere {

inline bool recomplauncher_flag_set(const char* value) {
    return value != nullptr && std::string_view(value) == "1";
}

inline bool launched_by_recomplauncher() {
    return recomplauncher_flag_set(std::getenv("RECOMPLAUNCHER"));
}

// Big Picture: the player may have no mouse or keyboard in reach.
inline bool recomplauncher_big_picture() {
    const char* mode = std::getenv("RECOMPLAUNCHER_MODE");
    return mode != nullptr && std::string_view(mode) == "bigpicture";
}

// Big Picture starts full screen; desktop keeps the player's saved window mode.
inline std::optional<bool> recomplauncher_fullscreen_request(const char* mode) {
    if (mode != nullptr && std::string_view(mode) == "bigpicture") return true;
    return std::nullopt;
}

} // namespace tetrisphere
