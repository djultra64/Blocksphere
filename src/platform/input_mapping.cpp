#include "tetrisphere/linux_platform.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <optional>
#include <string>

namespace tetrisphere {
namespace {

// One atomic snapshot prevents guest input and prompts from observing a partial remap.
std::atomic<unsigned> active_bindings{0xE4};
std::atomic<MagicControl> active_magic{MagicControl::West};
std::atomic<ControllerFamily> unrecognized_family{ControllerFamily::Xbox};

std::string normalized(const char* value) {
    std::string result = value == nullptr ? "" : value;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

} // namespace

ControllerFamily detect_controller_family(const char* raw_name) {
    const auto name = normalized(raw_name);
    if (name.find("nintendo") != std::string::npos ||
        name.find("switch") != std::string::npos ||
        name.find("joy-con") != std::string::npos) {
        return ControllerFamily::NintendoSwitch;
    }
    if (name.find("playstation") != std::string::npos ||
        name.find("dualsense") != std::string::npos ||
        name.find("dualshock") != std::string::npos ||
        name.find("sony") != std::string::npos) {
        return ControllerFamily::PlayStation;
    }
    if (name.empty()) return ControllerFamily::Keyboard;
    if (name.find("xbox") != std::string::npos ||
        name.find("xinput") != std::string::npos ||
        name.find("microsoft") != std::string::npos) {
        return ControllerFamily::Xbox;
    }
    return unrecognized_family.load();
}

void set_unrecognized_controller_family(ControllerFamily family) {
    if (family == ControllerFamily::Keyboard) family = ControllerFamily::Xbox;
    unrecognized_family.store(family);
}

std::optional<ControllerFamily> launcher_pad_family(const char* value) {
    const auto pad = normalized(value);
    if (pad == "xbox") return ControllerFamily::Xbox;
    if (pad == "playstation") return ControllerFamily::PlayStation;
    return std::nullopt;
}

ControllerFamily select_controller_family(const char* detected_name,
                                          const char* manual_override) {
    const auto selected = normalized(manual_override);
    if (selected == "keyboard") return ControllerFamily::Keyboard;
    if (selected == "xbox") return ControllerFamily::Xbox;
    if (selected == "playstation") return ControllerFamily::PlayStation;
    if (selected == "nintendo" || selected == "nintendo-switch" ||
        selected == "switch") {
        return ControllerFamily::NintendoSwitch;
    }
    return detect_controller_family(detected_name);
}

const char* controller_family_name(ControllerFamily family) {
    switch (family) {
        case ControllerFamily::Keyboard: return "keyboard";
        case ControllerFamily::Xbox: return "xbox";
        case ControllerFamily::PlayStation: return "playstation";
        case ControllerFamily::NintendoSwitch: return "nintendo-switch";
    }
    return "unknown";
}

PhysicalButton default_physical_button(LogicalAction action) {
    switch (action) {
        case LogicalAction::Confirm: return PhysicalButton::South;
        case LogicalAction::Cancel: return PhysicalButton::East;
        case LogicalAction::FaceLeft: return PhysicalButton::West;
        case LogicalAction::FaceUp: return PhysicalButton::North;
    }
    return PhysicalButton::South;
}

PhysicalButton physical_button_for(const ControllerBindings& bindings,
                                   LogicalAction action) {
    switch (action) {
        case LogicalAction::Confirm: return bindings.confirm;
        case LogicalAction::Cancel: return bindings.cancel;
        case LogicalAction::FaceLeft: return bindings.face_left;
        case LogicalAction::FaceUp: return bindings.face_up;
    }
    return bindings.confirm;
}

void set_controller_bindings(const ControllerBindings& bindings) {
    active_bindings.store(static_cast<unsigned>(bindings.confirm) |
                          (static_cast<unsigned>(bindings.cancel) << 2) |
                          (static_cast<unsigned>(bindings.face_left) << 4) |
                          (static_cast<unsigned>(bindings.face_up) << 6));
}

ControllerBindings controller_bindings() {
    const auto bits = active_bindings.load();
    return {static_cast<PhysicalButton>(bits & 3),
            static_cast<PhysicalButton>((bits >> 2) & 3),
            static_cast<PhysicalButton>((bits >> 4) & 3),
            static_cast<PhysicalButton>((bits >> 6) & 3)};
}

void set_magic_control(MagicControl control) { active_magic.store(control); }

MagicControl magic_control() { return active_magic.load(); }

const char* magic_control_label(ControllerFamily family, MagicControl control) {
    constexpr const char* keyboard[] = {"K", "L", "J", "S", "Z", "X", "A", "I"};
    constexpr const char* xbox[] = {"LT", "RT", "LB", "RB", "A", "B", "X", "Y"};
    constexpr const char* playstation[] = {
        "L2", "R2", "L1", "R1", "Cross", "Circle", "Square", "Triangle"};
    constexpr const char* nintendo[] = {"ZL", "ZR", "L", "R", "B", "A", "Y", "X"};
    const auto index = static_cast<unsigned>(control);
    if (index >= 8) return "?";
    switch (family) {
        case ControllerFamily::Keyboard: return keyboard[index];
        case ControllerFamily::Xbox: return xbox[index];
        case ControllerFamily::PlayStation: return playstation[index];
        case ControllerFamily::NintendoSwitch: return nintendo[index];
    }
    return "?";
}

const char* physical_button_label(ControllerFamily family, PhysicalButton button) {
    constexpr const char* keyboard[] = {"Z", "X", "A", "I"};
    constexpr const char* xbox[] = {"A", "B", "X", "Y"};
    constexpr const char* playstation[] = {"Cross", "Circle", "Square", "Triangle"};
    constexpr const char* nintendo[] = {"B", "A", "Y", "X"};
    const auto index = static_cast<unsigned>(button);
    switch (family) {
        case ControllerFamily::Keyboard: return keyboard[index];
        case ControllerFamily::Xbox: return xbox[index];
        case ControllerFamily::PlayStation: return playstation[index];
        case ControllerFamily::NintendoSwitch: return nintendo[index];
    }
    return "?";
}

const char* logical_action_label(ControllerFamily family,
                                 const ControllerBindings& bindings,
                                 LogicalAction action) {
    return physical_button_label(family, physical_button_for(bindings, action));
}

} // namespace tetrisphere
