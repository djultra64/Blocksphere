#pragma once
#include "tetrisphere/controls_bridge.h"
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tetrisphere::achievements {
struct Entry {
    unsigned id, points;
    std::string title, description;
    bool unlocked;
};
struct Panel {
    bool active = false, editing = false, remember = false, connected = false, busy = false;
    int focus = 0;
    unsigned password_length = 0;
    std::string username, status;
    std::vector<Entry> entries;
};
void initialize(std::span<const std::uint8_t> rom, std::uint8_t* ram);
void frame(std::uint64_t retrace);
void shutdown();
Panel snapshot();
bool editing();
void open();
void close();
bool command(ControlsCommand action);
void type(std::string_view input);
void erase();
std::string notification();
}
