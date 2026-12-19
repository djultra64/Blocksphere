#pragma once

#include "tetrisphere/controller_slot.h"

#include <SDL.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace tetrisphere {

// Optional full remapping from data/input.ini. Each N64 input lists the
// keyboard keys and controller buttons or stick/trigger directions that press
// it. A [keyboard] or [controller] section replaces the built-in layout of
// that device; a missing section keeps the built-in layout and the in-game
// Controls assignments for it.
enum class N64Input {
    A, B, Z, Start, L, R, CUp, CDown, CLeft, CRight, Up, Down, Left, Right, Count
};

constexpr std::size_t n64_input_count = static_cast<std::size_t>(N64Input::Count);

struct PadSource {
    enum class Kind { Button, AxisNegative, AxisPositive };
    Kind kind = Kind::Button;
    int index = 0;  // SDL_GameControllerButton or SDL_GameControllerAxis
};

struct InputOverride {
    bool has_keyboard = false;
    bool has_controller = false;
    std::array<std::vector<SDL_Scancode>, n64_input_count> keys{};
    std::array<std::vector<PadSource>, n64_input_count> pad{};
};

// Parses input.ini text. Problems are listed in errors (with line numbers);
// valid lines still apply.
InputOverride parse_input_override(const std::string& text, std::vector<std::string>& errors);

// Loads <data directory>/input.ini once at startup and reports the result.
void initialize_input_override();
// nullptr when no input.ini was loaded.
const InputOverride* active_input_override();

std::uint16_t n64_button_mask(N64Input input);
std::uint16_t keyboard_override_buttons(const InputOverride& mapping,
                                        const std::function<bool(SDL_Scancode)>& key_down);
std::uint16_t controller_override_buttons(const InputOverride& mapping,
                                          const ControllerSample& sample);
bool keyboard_override_uses(const InputOverride& mapping, SDL_Scancode scancode);

// With TETRISPHERE_INPUT_DEBUG set, prints the input.ini name of each key,
// controller button or axis direction as it is pressed.
void log_input_event_names(const SDL_Event& event);

} // namespace tetrisphere
