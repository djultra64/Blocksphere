#pragma once

#include <SDL.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace tetrisphere {

class KeyboardState {
public:
    bool handle_event(const SDL_Event& event);
    std::uint16_t buttons() const;

private:
    bool key_down(SDL_Scancode scancode) const;
    std::atomic<std::uint32_t> buttons_{0};
    // Every key, for the optional input.ini remapping.
    std::array<std::atomic<std::uint64_t>, (SDL_NUM_SCANCODES + 63) / 64> raw_{};
};

} // namespace tetrisphere
