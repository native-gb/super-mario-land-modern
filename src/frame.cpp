#include "frame.hpp"

#include "audio/output.hpp"
#include "content/catalog.hpp"
#include "controls.hpp"
#include "controls_menu.hpp"
#include "debug_menu.hpp"
#include "game/camera.hpp"
#include "game/replay.hpp"
#include "game/state.hpp"
#include "settings.hpp"
#include "src/imgui_layer.hpp"
#include "video/frame.hpp"
#include "video/interpolation.hpp"
#include "video/output.hpp"
#include "window.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>

#include <algorithm>
#include <cstdio>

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

HostFrameStatus begin_host_frame(GubsyRuntime& runtime, const GubsyFrame& frame,
                                 bool automated, bool& host_active, FrameClock& clock,
                                 const settings::Settings& settings, ControlsMenu& controls,
                                 DebugUi& debug, FrameInput& input, GameState& game) {
    // An inactive desktop window may block for events. Automated render checks
    // and background simulation continue through the ordinary bounded path.
    const bool suspend_inactive = !automated && settings.suspend_when_inactive;
    const bool waited_for_activity = suspend_inactive && !host_active;
    const WindowInput window_input =
        poll_window_events(runtime, frame, host_active, waited_for_activity);

    // Dispatch window-level tool and controller requests before deciding who
    // owns this frame's gameplay input.
    if (window_input.toggle_deployed_tools)
        toggle_tool_layout(debug, controls, ToolLayout::deployed);
    if (window_input.toggle_tester_tools)
        toggle_tool_layout(debug, controls, ToolLayout::tester);
    if (window_input.toggle_debug_overlays)
        debug.overlays_visible = !debug.overlays_visible;
    if (window_input.gamepad_changed)
        refresh_controls_navigation(controls);
    sync_controls_navigation(controls);
    if (window_input.quit)
        return HostFrameStatus::quit;

    // Reset elapsed time around a blocking wait so focus restoration cannot
    // manufacture a burst of deterministic simulation steps.
    if (suspend_inactive && !window_input.active) {
        start_clock(clock);
        return HostFrameStatus::suspended;
    }
    if (waited_for_activity)
        start_clock(clock);

    // Sample time and semantic controls once for the host frame. Open tools
    // consume gameplay buttons but never stop fixed-step rendering.
    update_clock(clock);
    imgui_new_frame();
    if (!sample_host_input(runtime, controls, input))
        return HostFrameStatus::quit;
    sync_controls_navigation(controls);
    const bool tools_own_input = debug.visible || controls.visible;
    if (tools_own_input)
        clear_buttons(input.game);

    // Mouse-wheel zoom and free-camera pan are presentation commands. ImGui
    // ownership prevents either command from leaking through a tool window.
    if (!tools_own_input && window_input.zoom_steps != 0 &&
        game.rules.view != ViewLayout::original_frame) {
        const float step = game.rules.view == ViewLayout::free_debug ? 0.25F : 1.0F;
        const float zoom = game.rules.zoom + static_cast<float>(window_input.zoom_steps) * step;
        if (valid_zoom(zoom))
            game.rules.zoom = zoom;
    }
    if (!tools_own_input && game.rules.view == ViewLayout::free_debug &&
        (window_input.pan_x != 0.0F || window_input.pan_y != 0.0F)) {
        pan_camera(game.camera, -window_input.pan_x / game.camera.zoom,
                   -window_input.pan_y / game.camera.zoom, world_width(game.world));
    }
    return HostFrameStatus::ready;
}

void apply_debug_requests(GubsyRuntime& runtime, DebugUi& debug, Replay& replay,
                          GameState& game, const content::Catalog& content,
                          audio::Output& audio, FrameInput& input,
                          video::MotionHistory& motion) {
    // Replay commands operate only on snapshots with the same ROM and rules.
    const ReplayIdentity replay_identity{
        .rom_sha1 = content.rom_sha1,
        .rules = game.rules,
    };
    if (debug.replay_request == ReplayRequest::record) {
        begin_recording(replay, game, replay_identity);
    } else if (debug.replay_request == ReplayRequest::stop) {
        stop_replay(replay);
    } else if (debug.replay_request == ReplayRequest::play) {
        if (!rewind_replay(replay, game, replay_identity)) {
            gubsy_add_alert(runtime, "Replay identity does not match current ROM/rules");
        } else {
            motion.valid = false;
        }
    } else if (debug.replay_request == ReplayRequest::clear) {
        clear_replay(replay);
    }
    debug.replay_request = ReplayRequest::none;

    // State setup is one atomic debug command. A pipe request is valid only
    // after its selected campaign state has loaded successfully.
    if (!debug.setup_requested)
        return;
    const bool setup_applied = apply_state_setup(game, debug.setup);
    const bool pipe_applied =
        !debug.pipe_route_requested ||
        (setup_applied && begin_pipe_route(game, static_cast<std::size_t>(debug.pipe_route)));
    if (setup_applied && pipe_applied) {
        clear_replay(replay);
        audio.reset();
        clear_buttons(input.game);
        debug.paused = false;
        motion.valid = false;
    } else {
        gubsy_add_alert(runtime, debug.pipe_route_requested
                                     ? "Pipe route is not valid for this level"
                                     : "State setup is not valid for this campaign");
    }
    debug.setup_requested = false;
    debug.pipe_route_requested = false;
}

void advance_game_frame(FrameClock& clock, DebugUi& debug, Replay& replay, GameState& game,
                        FrameInput& input, video::MotionHistory& motion, audio::Output& audio,
                        bool play_audio) {
    // Consume as many cartridge-rate steps as the bounded host accumulator
    // requires. Presentation frequency never changes deterministic game time.
    while (step_due(clock)) {
        if (debug.paused && !debug.step)
            continue;

        StepInput step_input;
        if (replay.playing) {
            const std::optional<StepInput> recorded = next_replay_input(replay);
            if (!recorded)
                continue;
            step_input = *recorded;
        } else {
            step_input = consume_buttons(input.game);
        }

        append_replay_input(replay, step_input);
        video::capture_motion(motion, game);
        step_game(game, step_input);
        audio.step(game, game.frame_cadence, play_audio);
        debug.step = false;
    }
}

bool render_host_frame(GubsyRuntime& runtime, GubsyFrame& frame, FrameClock& clock,
                       GameState& game, const content::Catalog& content,
                       settings::Settings& settings, video::Output& output,
                       video::MotionHistory& motion, ControlsMenu& controls, DebugUi& debug,
                       Replay& replay, audio::Output& audio, bool& applied_vsync) {
    // Resolve the current host target and compose one render-only snapshot.
    gubsy_update_runtime(runtime, static_cast<float>(clock.elapsed));
    frame = gubsy_get_frame(runtime);
    configure_camera(game.camera, game.rules, frame.render_width, frame.render_height);
    const bool interpolate = !debug.paused && settings.motion_interpolation;
    const float render_alpha = interpolate ? interpolation_alpha(clock) : 1.0F;
    const video::MotionHistory no_motion;
    const video::MotionHistory& render_motion = interpolate ? motion : no_motion;
    const video::RenderFrame render =
        video::compose_frame(game, content, render_motion, render_alpha);

    // Draw the game before ImGui so tools and semantic overlays remain visible
    // above either the GPU-atlas or CPU-raster backend.
    if (!video::draw_output(output, frame.renderer, frame.render_target, render, content,
                            settings.renderer) ||
        !gubsy_draw_frame_to_window(runtime)) {
        std::fprintf(stderr, "could not render host frame: %s\n", SDL_GetError());
        return false;
    }
    (void)draw_debug_ui(debug, controls, game, settings, content, audio, replay, render.layout,
                        output.active_backend);
    draw_controls(controls, runtime, settings, debug);
    if (debug.overlays_visible)
        draw_debug_overlays(debug.overlays, game, render.layout);

    // Apply host choices after drawing this frame, then present it at the
    // selected interpolation rate without changing simulation cadence.
    if (settings.vsync != applied_vsync) {
        applied_vsync = settings.vsync;
        (void)SDL_SetRenderVSync(frame.renderer, applied_vsync ? 1 : 0);
    }
    clock.render_rate_cap =
        video::effective_render_rate(settings.motion_interpolation, settings.render_rate_limit);
    apply_window_request(frame.window, debug.display_request);
    debug.display_request = DisplayRequest::none;
    imgui_render_layer();
    gubsy_present_frame(runtime);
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

void pace(const FrameClock& clock) {
    if (clock.render_rate_cap <= 0)
        return;
    const std::uint64_t target =
        nanoseconds_per_second / static_cast<std::uint64_t>(clock.render_rate_cap);
    const std::uint64_t elapsed = SDL_GetTicksNS() - clock.frame_started;
    if (elapsed < target)
        SDL_DelayPrecise(target - elapsed);
}

} // namespace sml
