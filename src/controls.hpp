#pragma once

#include "game/input.hpp"

class GubsyRuntime;

namespace sml {

enum class HostAction : int {
    left = 1,
    right = 2,
    up = 3,
    down = 4,
    jump = 5,
    run = 6,
    start = 7,
    select = 8,
    quit = 9,
    powerball = 10,
};

enum class AnalogAction : int {
    run = 1,
    powerball = 2,
};

inline constexpr int control_profile_count = 2;

bool register_controls(GubsyRuntime& runtime, int profile);
int control_profile_id(int profile);
bool select_control_profile(GubsyRuntime& runtime, int profile);
bool reset_controls(GubsyRuntime& runtime, int profile);
void assign_unclaimed_gamepads(GubsyRuntime& runtime);
bool host_action_down(GubsyRuntime& runtime, HostAction action);
Buttons read_buttons(GubsyRuntime& runtime);

} // namespace sml
