#pragma once

#include "game/input.hpp"

#include <cstdint>

class GubsyRuntime;

namespace sml {

struct ControlsMenu;

struct FrameClock {
    std::uint64_t previous_time{};
    std::uint64_t frame_started{};
    double elapsed{};
    double accumulator{};
    int rendered{};
    int render_limit{};
    int render_rate_cap{60};
};

struct FrameInput {
    ButtonBuffer game;
};

void start_clock(FrameClock& clock);
void update_clock(FrameClock& clock);
bool sample_host_input(GubsyRuntime& runtime, ControlsMenu& controls, FrameInput& input);
bool step_due(FrameClock& clock);
float interpolation_alpha(const FrameClock& clock);
bool finish_frame(FrameClock& clock);

} // namespace sml
