#include "tetrisphere/input_override.h"

#include "tetrisphere/data_directory.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>

namespace tetrisphere {
namespace {

constexpr int axis_threshold = 8192;

struct InputName {
    const char* name;
    N64Input input;
};

constexpr InputName input_names[] = {
    {"a", N64Input::A},          {"b", N64Input::B},
    {"z", N64Input::Z},          {"start", N64Input::Start},
    {"l", N64Input::L},          {"r", N64Input::R},
    {"c-up", N64Input::CUp},     {"c-down", N64Input::CDown},
    {"c-left", N64Input::CLeft}, {"c-right", N64Input::CRight},
    {"up", N64Input::Up},        {"down", N64Input::Down},
    {"left", N64Input::Left},    {"right", N64Input::Right},
};

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string trim(const std::string& value) {
    const auto begin = value.find_first_not_of(" \t\r");
    if (begin == std::string::npos) return {};
    const auto end = value.find_last_not_of(" \t\r");
    return value.substr(begin, end - begin + 1);
}

bool find_input(const std::string& name, N64Input& input) {
    const auto key = lower(name);
    for (const auto& entry : input_names) {
        if (key == entry.name) {
            input = entry.input;
            return true;
        }
    }
    return false;
}

bool parse_pad_source(const std::string& raw, PadSource& source) {
    auto name = lower(raw);
    if (!name.empty() && (name.back() == '+' || name.back() == '-')) {
        const bool positive = name.back() == '+';
        name.pop_back();
        const auto axis = SDL_GameControllerGetAxisFromString(name.c_str());
        if (axis == SDL_CONTROLLER_AXIS_INVALID) return false;
        source.kind = positive ? PadSource::Kind::AxisPositive : PadSource::Kind::AxisNegative;
        source.index = axis;
        return true;
    }
    const auto button = SDL_GameControllerGetButtonFromString(name.c_str());
    if (button != SDL_CONTROLLER_BUTTON_INVALID) {
        source.kind = PadSource::Kind::Button;
        source.index = button;
        return true;
    }
    // Triggers only move one way, so their sign is optional.
    const auto axis = SDL_GameControllerGetAxisFromString(name.c_str());
    if (axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        source.kind = PadSource::Kind::AxisPositive;
        source.index = axis;
        return true;
    }
    return false;
}

bool pad_source_down(const PadSource& source, const ControllerSample& sample) {
    switch (source.kind) {
        case PadSource::Kind::Button:
            return source.index >= 0 && source.index < 32 &&
                   (sample.raw_buttons & (1u << source.index)) != 0;
        case PadSource::Kind::AxisNegative:
            return source.index >= 0 && source.index < SDL_CONTROLLER_AXIS_MAX &&
                   sample.raw_axes[source.index] < -axis_threshold;
        case PadSource::Kind::AxisPositive:
            return source.index >= 0 && source.index < SDL_CONTROLLER_AXIS_MAX &&
                   sample.raw_axes[source.index] > axis_threshold;
    }
    return false;
}

std::unique_ptr<InputOverride> loaded_override;

} // namespace

std::uint16_t n64_button_mask(N64Input input) {
    switch (input) {
        case N64Input::A: return 0x8000;
        case N64Input::B: return 0x4000;
        case N64Input::Z: return 0x2000;
        case N64Input::Start: return 0x1000;
        case N64Input::Up: return 0x0800;
        case N64Input::Down: return 0x0400;
        case N64Input::Left: return 0x0200;
        case N64Input::Right: return 0x0100;
        case N64Input::L: return 0x0020;
        case N64Input::R: return 0x0010;
        case N64Input::CUp: return 0x0008;
        case N64Input::CDown: return 0x0004;
        case N64Input::CLeft: return 0x0002;
        case N64Input::CRight: return 0x0001;
        case N64Input::Count: break;
    }
    return 0;
}

InputOverride parse_input_override(const std::string& text, std::vector<std::string>& errors) {
    InputOverride result;
    enum class Section { None, Keyboard, Controller } section = Section::None;
    std::istringstream lines(text);
    std::string line;
    int number = 0;
    const auto error = [&](const std::string& message) {
        errors.push_back("line " + std::to_string(number) + ": " + message);
    };
    while (std::getline(lines, line)) {
        ++number;
        const auto comment = line.find_first_of("#;");
        if (comment != std::string::npos) line.erase(comment);
        line = trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            const auto name = lower(trim(line.substr(1, line.size() - 2)));
            if (name == "keyboard") {
                section = Section::Keyboard;
                result.has_keyboard = true;
            } else if (name == "controller") {
                section = Section::Controller;
                result.has_controller = true;
            } else {
                section = Section::None;
                error("unknown section [" + name + "]");
            }
            continue;
        }
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            error("expected 'Input = key, key'");
            continue;
        }
        if (section == Section::None) {
            error("mapping outside [keyboard] or [controller]");
            continue;
        }
        N64Input input{};
        const auto input_name = trim(line.substr(0, equals));
        if (!find_input(input_name, input)) {
            error("unknown N64 input '" + input_name + "'");
            continue;
        }
        const auto index = static_cast<std::size_t>(input);
        std::istringstream values(line.substr(equals + 1));
        std::string value;
        while (std::getline(values, value, ',')) {
            value = trim(value);
            if (value.empty() || lower(value) == "none") continue;
            if (section == Section::Keyboard) {
                const auto scancode = SDL_GetScancodeFromName(value.c_str());
                if (scancode == SDL_SCANCODE_UNKNOWN) {
                    error("unknown key '" + value + "'");
                } else {
                    result.keys[index].push_back(scancode);
                }
            } else {
                PadSource source;
                if (parse_pad_source(value, source)) {
                    result.pad[index].push_back(source);
                } else {
                    error("unknown controller input '" + value + "'");
                }
            }
        }
    }
    return result;
}

void initialize_input_override() {
    const auto data = application_data_directory();
    if (data.empty()) return;
    const auto path = data / "input.ini";
    std::ifstream file(path, std::ios::binary);
    if (!file) return;
    std::ostringstream text;
    text << file.rdbuf();
    std::vector<std::string> errors;
    auto mapping = std::make_unique<InputOverride>(parse_input_override(text.str(), errors));
    for (const auto& message : errors) {
        std::fprintf(stderr, "input.ini %s\n", message.c_str());
    }
    std::fprintf(stderr, "Input mapping: loaded input.ini (keyboard: %s, controller: %s)\n",
                 mapping->has_keyboard ? "custom" : "built-in",
                 mapping->has_controller ? "custom" : "built-in");
    if (mapping->has_keyboard || mapping->has_controller) {
        loaded_override = std::move(mapping);
    }
}

const InputOverride* active_input_override() { return loaded_override.get(); }

std::uint16_t keyboard_override_buttons(const InputOverride& mapping,
                                        const std::function<bool(SDL_Scancode)>& key_down) {
    std::uint16_t result = 0;
    for (std::size_t i = 0; i < n64_input_count; ++i) {
        for (const auto scancode : mapping.keys[i]) {
            if (key_down(scancode)) {
                result |= n64_button_mask(static_cast<N64Input>(i));
                break;
            }
        }
    }
    return result;
}

std::uint16_t controller_override_buttons(const InputOverride& mapping,
                                          const ControllerSample& sample) {
    std::uint16_t result = 0;
    for (std::size_t i = 0; i < n64_input_count; ++i) {
        for (const auto& source : mapping.pad[i]) {
            if (pad_source_down(source, sample)) {
                result |= n64_button_mask(static_cast<N64Input>(i));
                break;
            }
        }
    }
    return result;
}

bool keyboard_override_uses(const InputOverride& mapping, SDL_Scancode scancode) {
    for (const auto& keys : mapping.keys) {
        if (std::find(keys.begin(), keys.end(), scancode) != keys.end()) return true;
    }
    return false;
}

void log_input_event_names(const SDL_Event& event) {
    static const bool enabled = std::getenv("TETRISPHERE_INPUT_DEBUG") != nullptr;
    if (!enabled) return;
    if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
        std::fprintf(stdout, "input.ini [keyboard] name: %s\n",
                     SDL_GetScancodeName(event.key.keysym.scancode));
    } else if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        const char* name = SDL_GameControllerGetStringForButton(
            static_cast<SDL_GameControllerButton>(event.cbutton.button));
        std::fprintf(stdout, "input.ini [controller] name: %s\n", name ? name : "?");
    } else if (event.type == SDL_CONTROLLERAXISMOTION) {
        // Report each axis once per push past the threshold.
        static std::array<int, SDL_CONTROLLER_AXIS_MAX> last_direction{};
        const int axis = event.caxis.axis;
        if (axis < 0 || axis >= SDL_CONTROLLER_AXIS_MAX) return;
        const int direction = event.caxis.value > axis_threshold ? 1
                            : event.caxis.value < -axis_threshold ? -1 : 0;
        if (direction == last_direction[axis]) return;
        last_direction[axis] = direction;
        if (direction == 0) return;
        const char* name = SDL_GameControllerGetStringForAxis(
            static_cast<SDL_GameControllerAxis>(axis));
        const bool trigger = axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ||
                             axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
        std::fprintf(stdout, "input.ini [controller] name: %s%s\n", name ? name : "?",
                     trigger ? "" : (direction > 0 ? "+" : "-"));
    } else {
        return;
    }
    std::fflush(stdout);
}

} // namespace tetrisphere
