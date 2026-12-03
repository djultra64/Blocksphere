#ifdef _WIN32
#define SDL_MAIN_HANDLED
#endif

#include "tetrisphere/input_override.h"

#include <iostream>
#include <string>
#include <vector>

namespace {
int fail(const char* why) { std::cerr << why << '\n'; return 1; }
} // namespace

int main() {
    using namespace tetrisphere;
    const std::string text =
        "# comment\n"
        "[keyboard]\n"
        "A = Space, Z\n"
        "C-Down = Left Shift   ; trailing comment\n"
        "Up = W\n"
        "B = NoSuchKey\n"
        "[controller]\n"
        "a = b\n"
        "B = x\n"
        "Z = lefttrigger\n"
        "Left = leftx-, dpleft\n"
        "C-Up = righty-\n"
        "Start = none\n"
        "Bogus = a\n";
    std::vector<std::string> errors;
    const auto mapping = parse_input_override(text, errors);
    if (!mapping.has_keyboard || !mapping.has_controller) return fail("sections not detected");
    if (errors.size() != 2) {
        for (const auto& e : errors) std::cerr << e << '\n';
        return fail("expected two errors (unknown key, unknown input)");
    }
    const auto keys = keyboard_override_buttons(mapping, [](SDL_Scancode code) {
        return code == SDL_SCANCODE_SPACE || code == SDL_SCANCODE_LSHIFT;
    });
    if (keys != (n64_button_mask(N64Input::A) | n64_button_mask(N64Input::CDown)))
        return fail("keyboard mapping wrong");
    if (!keyboard_override_uses(mapping, SDL_SCANCODE_W) || keyboard_override_uses(mapping, SDL_SCANCODE_X))
        return fail("keyboard usage lookup wrong");

    ControllerSample sample{};
    sample.raw_buttons = 1u << SDL_CONTROLLER_BUTTON_B;
    sample.raw_axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = 30000;
    sample.raw_axes[SDL_CONTROLLER_AXIS_LEFTX] = -20000;
    sample.raw_axes[SDL_CONTROLLER_AXIS_RIGHTY] = 4000;  // inside the dead zone
    const auto pad = controller_override_buttons(mapping, sample);
    const auto expected = n64_button_mask(N64Input::A) | n64_button_mask(N64Input::Z) |
                          n64_button_mask(N64Input::Left);
    if (pad != expected) return fail("controller mapping wrong");
    if (!mapping.pad[static_cast<std::size_t>(N64Input::Start)].empty())
        return fail("'none' should leave an input unassigned");
    return 0;
}
