#include "frame.hpp"

#include "controls.hpp"
#include "controls_menu.hpp"
#include "src/imgui_layer.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>

#include <algorithm>

namespace sml {
namespace {

constexpr double steps_per_second = 59.7275;
constexpr double seconds_per_step = 1.0 / steps_per_second;
constexpr std::uint64_t nanoseconds_per_second = 1'000'000'000ULL;

} // namespace

void start_clock(FrameClock& clock) {
    clock.frame_started = SDL_GetTicksNS();
    clock.previous_time = clock.frame_started;
    clock.elapsed = 0.0;
}

void update_clock(FrameClock& clock) {
    clock.frame_started = SDL_GetTicksNS();
    clock.elapsed = std::clamp(
        static_cast<double>(clock.frame_started - clock.previous_time) / 1.0e9, 0.0, 0.25);
    clock.previous_time = clock.frame_started;
    clock.accumulator += clock.elapsed;
}

bool sample_host_input(GubsyRuntime& runtime, ControlsMenu& controls, FrameInput& input) {
    gubsy_update_device_state(runtime);
    if (host_action_down(runtime, HostAction::quit))
        return false;
    const Buttons buttons = read_buttons(runtime);
    const bool toggled = controls_chord_pressed(controls, buttons);
    if (toggled)
        toggle_controls(controls);
    if (toggled || controls.visible || imgui_want_capture_keyboard()) {
        clear_buttons(input.game);
        return true;
    }
    sample_buttons(input.game, buttons);
    return true;
}

bool step_due(FrameClock& clock) {
    if (clock.accumulator < seconds_per_step)
        return false;
    clock.accumulator -= seconds_per_step;
    return true;
}

float interpolation_alpha(const FrameClock& clock) {
    return static_cast<float>(std::clamp(clock.accumulator / seconds_per_step, 0.0, 1.0));
}

bool finish_frame(FrameClock& clock) {
    ++clock.rendered;
    if (clock.render_limit != 0 && clock.rendered >= clock.render_limit)
        return false;

    if (clock.render_rate_cap > 0) {
        const std::uint64_t target =
            nanoseconds_per_second / static_cast<std::uint64_t>(clock.render_rate_cap);
        const std::uint64_t elapsed = SDL_GetTicksNS() - clock.frame_started;
        if (elapsed < target)
            SDL_DelayPrecise(target - elapsed);
    }
    return true;
}

} // namespace sml
