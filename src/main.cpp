#include "audio/output.hpp"
#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/rom.hpp"
#include "controls_menu.hpp"
#include "debug_menu.hpp"
#include "frame.hpp"
#include "game/replay.hpp"
#include "game/state.hpp"
#include "settings.hpp"
#include "src/imgui_layer.hpp"
#include "storage/campaign.hpp"
#include "video/frame.hpp"
#include "video/output.hpp"
#include "window.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>

#include <charconv>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

struct CommandLine {
    std::filesystem::path rom = std::filesystem::path(SML_MODERN_SOURCE_DIR) / "roms" /
                                "Super Mario Land (World) (Rev A).gb";
    int width{1280};
    int height{720};
    float zoom{sml::default_expanded_zoom};
    sml::BehaviorPreset behavior{sml::BehaviorPreset::original};
    sml::WorldPolicy world{sml::WorldPolicy::original_streaming};
    sml::ViewLayout view{sml::ViewLayout::expanded_follow};
    bool fullscreen{};
    bool behavior_override{};
    bool world_override{};
    bool view_override{};
    bool zoom_override{};
    bool fullscreen_override{};
    bool smoke{};
    bool render_smoke{};
    bool tools{};
    bool help{};
};

template <typename Number> bool parse_number(std::string_view text, Number& value) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse(int argc, char** argv, CommandLine& command) {
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index] == nullptr ? "" : argv[index];
        const auto value = [&]() -> const char* {
            return index + 1 < argc ? argv[++index] : nullptr;
        };
        if (argument == "--rom") {
            const char* path = value();
            if (path == nullptr)
                return false;
            command.rom = path;
        } else if (argument == "--width") {
            const char* text = value();
            if (text == nullptr || !parse_number(std::string_view(text), command.width))
                return false;
        } else if (argument == "--height") {
            const char* text = value();
            if (text == nullptr || !parse_number(std::string_view(text), command.height))
                return false;
        } else if (argument == "--zoom") {
            const char* text = value();
            if (text == nullptr || !parse_number(std::string_view(text), command.zoom))
                return false;
            command.zoom_override = true;
        } else if (argument == "--enhanced") {
            command.behavior = sml::BehaviorPreset::enhanced;
            command.behavior_override = true;
        } else if (argument == "--original") {
            command.behavior = sml::BehaviorPreset::original;
            command.behavior_override = true;
        } else if (argument == "--expanded") {
            command.world = sml::WorldPolicy::expanded_persistent;
            command.view = sml::ViewLayout::expanded_follow;
            command.world_override = true;
            command.view_override = true;
        } else if (argument == "--streaming") {
            command.world = sml::WorldPolicy::original_streaming;
            command.world_override = true;
        } else if (argument == "--widescreen") {
            command.view = sml::ViewLayout::expanded_follow;
            command.view_override = true;
        } else if (argument == "--original-view") {
            command.view = sml::ViewLayout::original_frame;
            command.view_override = true;
        } else if (argument == "--fullscreen") {
            command.fullscreen = true;
            command.view = sml::ViewLayout::fullscreen;
            command.fullscreen_override = true;
            command.view_override = true;
        } else if (argument == "--windowed") {
            command.fullscreen = false;
            command.fullscreen_override = true;
        } else if (argument == "--smoke") {
            command.smoke = true;
        } else if (argument == "--render-smoke") {
            command.render_smoke = true;
        } else if (argument == "--tools") {
            command.tools = true;
        } else if (argument == "--help" || argument == "-h") {
            command.help = true;
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", argument.c_str());
            return false;
        }
    }
    return command.width >= 160 && command.width <= 8192 && command.height >= 144 &&
           command.height <= 8192 && sml::valid_zoom(command.zoom);
}

void usage(const char* executable) {
    std::printf("Usage: %s [--rom path] [--enhanced] [--expanded|--widescreen] "
                "[--original|--streaming|--original-view] [--fullscreen|--windowed] "
                "[--zoom amount] [--width pixels] [--height pixels] "
                "[--tools] [--smoke|--render-smoke]\n",
                executable);
}

} // namespace

int main(int argc, char** argv) {
    // Parse host options before initializing any external subsystem.
    CommandLine command;
    if (!parse(argc, argv, command)) {
        usage(argv[0]);
        return 2;
    }
    if (command.help) {
        usage(argv[0]);
        return 0;
    }

    // Load persistent choices before command-line overrides. A malformed file
    // remains untouched so a bad migration cannot silently destroy it.
    const std::filesystem::path data_root =
        std::filesystem::path(SML_MODERN_SOURCE_DIR) / "data" / "runtime";
    const std::filesystem::path settings_path = data_root / "settings.cfg";
    const std::filesystem::path campaign_path = data_root / "campaign.cfg";
    sml::settings::Settings settings = sml::settings::original_settings();
    std::string settings_error;
    const bool settings_writable = sml::settings::load(settings_path, settings, settings_error);
    if (!settings_writable)
        std::fprintf(stderr, "could not load settings: %s\n", settings_error.c_str());
    const sml::settings::Settings loaded_settings = settings;

    sml::storage::CampaignProgress progress;
    std::string progress_error;
    const bool campaign_writable =
        sml::storage::load_campaign(campaign_path, progress, progress_error);
    if (!campaign_writable)
        std::fprintf(stderr, "could not load campaign progress: %s\n", progress_error.c_str());
    if (command.behavior_override)
        sml::settings::apply_behavior(settings, command.behavior);
    if (command.world_override)
        settings.rules.world = command.world;
    if (command.view_override)
        settings.rules.view = command.view;
    if (command.zoom_override)
        settings.rules.zoom = command.zoom;
    if (command.fullscreen_override)
        settings.fullscreen = command.fullscreen;

    // Decode the exact supported cartridge into immutable typed content.
    sml::content::Rom rom;
    sml::content::Catalog content;
    std::string error;
    if (!sml::content::load_rom(command.rom, rom, error) ||
        !sml::content::extract_catalog(rom, content, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    std::printf("Loaded %s\n", sml::content::describe(rom).c_str());
    if (command.smoke)
        return 0;

    // Own each domain directly. Behavior, population policy, and view layout
    // remain independent even though --expanded selects a convenient pair.
    sml::GameState game;
    sml::start_game(game, sml::content::make_game_resources(content), settings.rules);
    game.session.top_score = progress.top_score;
    game.session.wins = progress.wins;
    game.session.expert_mode = progress.wins != 0;
    if (command.render_smoke && !sml::start_level(game, 0)) {
        std::fprintf(stderr, "decoded campaign does not contain level 1-1\n");
        return 1;
    }

    GubsyRuntime runtime;
    GubsyFrame host_frame;
    const sml::WindowConfig window_config{
        .width = command.width,
        .height = command.height,
        .fullscreen = settings.fullscreen,
        .apply_display_settings = !command.render_smoke,
        .control_profile = settings.control_profile,
    };
    if (!sml::initialize_window(runtime, host_frame, data_root, window_config)) {
        return 1;
    }

    sml::FrameClock clock{
        .render_limit = command.render_smoke ? 3 : 0,
        .render_rate_cap = sml::video::effective_render_rate(settings.motion_interpolation,
                                                             settings.render_rate_limit),
    };
    sml::FrameInput input;
    sml::ControlsMenu controls;
    sml::Replay replay;
    sml::video::MotionHistory motion;
    sml::DebugUi debug;
    if (command.tools)
        sml::apply_tool_layout(debug, controls, sml::ToolLayout::tester);
    debug.overlays.triggers = command.tools;
    debug.overlays.territories = command.tools;
    debug.overlays.lifecycles = command.tools;
    sml::audio::Output audio;
    sml::video::Output output;
    if (!audio.initialize(content.audio))
        std::fprintf(stderr, "audio output unavailable: %s\n", SDL_GetError());
    audio.set_volume(settings.music_volume, settings.effects_volume);
    bool applied_vsync = settings.vsync;
    (void)SDL_SetRenderVSync(host_frame.renderer, applied_vsync ? 1 : 0);
    sml::start_clock(clock);
    bool running = true;
    bool host_active = sml::window_active(host_frame.window);
    bool render_failed = false;
    bool settings_autosave_failed = false;
    bool campaign_autosave_failed = false;
    sml::settings::Settings saved_settings = loaded_settings;
    sml::storage::CampaignProgress saved_progress = progress;
    while (running) {
        // 1. Optional inactive suspension blocks without polling or spinning.
        // Continuing in the background still uses the ordinary bounded rate.
        const bool suspend_inactive = !command.render_smoke && settings.suspend_when_inactive;
        const bool waited_for_activity = suspend_inactive && !host_active;
        const sml::WindowInput window_input =
            sml::poll_window_events(runtime, host_frame, host_active, waited_for_activity);
        if (window_input.toggle_deployed_tools)
            sml::toggle_tool_layout(debug, controls, sml::ToolLayout::deployed);
        if (window_input.toggle_tester_tools)
            sml::toggle_tool_layout(debug, controls, sml::ToolLayout::tester);
        if (window_input.toggle_debug_overlays)
            debug.overlays_visible = !debug.overlays_visible;
        if (window_input.gamepad_changed)
            sml::refresh_controls_navigation(controls);
        sml::sync_controls_navigation(controls);
        if (window_input.quit)
            break;
        if (suspend_inactive && !window_input.active) {
            sml::start_clock(clock);
            continue;
        }
        if (waited_for_activity)
            sml::start_clock(clock);
        sml::update_clock(clock);
        imgui_new_frame();
        running = sml::sample_host_input(runtime, controls, input);
        sml::sync_controls_navigation(controls);
        if (!running)
            break;
        const bool tools_own_input = debug.visible || controls.visible;
        if (tools_own_input)
            sml::clear_buttons(input.game);
        if (!tools_own_input && window_input.zoom_steps != 0 &&
            game.rules.view != sml::ViewLayout::original_frame) {
            const float step = game.rules.view == sml::ViewLayout::free_debug ? 0.25F : 1.0F;
            const float zoom = game.rules.zoom + static_cast<float>(window_input.zoom_steps) * step;
            if (sml::valid_zoom(zoom))
                game.rules.zoom = zoom;
        }
        if (!tools_own_input && game.rules.view == sml::ViewLayout::free_debug &&
            (window_input.pan_x != 0.0F || window_input.pan_y != 0.0F)) {
            sml::pan_camera(game.camera, -window_input.pan_x / game.camera.zoom,
                            -window_input.pan_y / game.camera.zoom, sml::world_width(game.world));
        }

        // Replay requests restore only matching ROM/rules identities.
        const sml::ReplayIdentity replay_identity{
            .rom_sha1 = content.rom_sha1,
            .rules = game.rules,
        };
        if (debug.replay_request == sml::ReplayRequest::record) {
            sml::begin_recording(replay, game, replay_identity);
        } else if (debug.replay_request == sml::ReplayRequest::stop) {
            sml::stop_replay(replay);
        } else if (debug.replay_request == sml::ReplayRequest::play) {
            if (!sml::rewind_replay(replay, game, replay_identity)) {
                gubsy_add_alert(runtime, "Replay identity does not match current ROM/rules");
            } else {
                motion.valid = false;
            }
        } else if (debug.replay_request == sml::ReplayRequest::clear) {
            sml::clear_replay(replay);
        }
        debug.replay_request = sml::ReplayRequest::none;
        if (debug.setup_requested) {
            const bool setup_applied = sml::apply_state_setup(game, debug.setup);
            const bool pipe_applied =
                !debug.pipe_route_requested ||
                (setup_applied &&
                 sml::begin_pipe_route(game, static_cast<std::size_t>(debug.pipe_route)));
            if (setup_applied && pipe_applied) {
                sml::clear_replay(replay);
                audio.reset();
                sml::clear_buttons(input.game);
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

        // 2. Advance zero or more fixed deterministic Super Mario Land steps.
        while (sml::step_due(clock)) {
            if (debug.paused && !debug.step)
                continue;
            sml::StepInput step_input;
            if (replay.playing) {
                const std::optional<sml::StepInput> recorded = sml::next_replay_input(replay);
                if (!recorded)
                    continue;
                step_input = *recorded;
            } else {
                step_input = sml::consume_buttons(input.game);
            }
            sml::append_replay_input(replay, step_input);
            sml::video::capture_motion(motion, game);
            sml::step_game(game, step_input);
            audio.step(game, game.frame_cadence, !command.render_smoke);
            debug.step = false;
        }

        // 3. Render current state once, present it, and pace the host frame.
        gubsy_update_runtime(runtime, static_cast<float>(clock.elapsed));
        host_frame = gubsy_get_frame(runtime);
        sml::configure_camera(game.camera, game.rules, host_frame.render_width,
                              host_frame.render_height);
        const bool interpolate = !debug.paused && settings.motion_interpolation;
        const float render_alpha = interpolate ? sml::interpolation_alpha(clock) : 1.0F;
        const sml::video::MotionHistory no_motion;
        const sml::video::MotionHistory& render_motion = interpolate ? motion : no_motion;
        const sml::video::RenderFrame render =
            sml::video::compose_frame(game, content, render_motion, render_alpha);
        if (!sml::video::draw_output(output, host_frame.renderer, host_frame.render_target, render,
                                     content, settings.renderer) ||
            !gubsy_draw_frame_to_window(runtime)) {
            std::fprintf(stderr, "could not render host frame: %s\n", SDL_GetError());
            render_failed = true;
            running = false;
        } else {
            (void)sml::draw_debug_ui(debug, controls, game, settings, content, audio, replay,
                                     render.layout, output.active_backend);
            sml::draw_controls(controls, runtime, settings, debug);
            if (debug.overlays_visible)
                sml::draw_debug_overlays(debug.overlays, game, render.layout);
            if (settings.vsync != applied_vsync) {
                applied_vsync = settings.vsync;
                (void)SDL_SetRenderVSync(host_frame.renderer, applied_vsync ? 1 : 0);
            }
            clock.render_rate_cap = sml::video::effective_render_rate(settings.motion_interpolation,
                                                                      settings.render_rate_limit);
            sml::apply_window_request(host_frame.window, debug.display_request);
            debug.display_request = sml::DisplayRequest::none;
            imgui_render_layer();
            gubsy_present_frame(runtime);
        }

        // Persist independent host choices and monotonic campaign progress as
        // soon as they change. Malformed source files remain untouched.
        settings.rules = game.rules;
        settings.fullscreen = host_frame.window != nullptr &&
                              (SDL_GetWindowFlags(host_frame.window) & SDL_WINDOW_FULLSCREEN) != 0;
        if (!command.render_smoke && settings_writable && !settings_autosave_failed &&
            settings != saved_settings) {
            if (sml::settings::save(settings_path, settings, settings_error)) {
                saved_settings = settings;
            } else {
                settings_autosave_failed = true;
                std::fprintf(stderr, "could not autosave settings: %s\n", settings_error.c_str());
            }
        }
        sml::storage::CampaignProgress current_progress{
            .top_score = game.session.top_score,
            .wins = game.session.wins,
        };
        if (!command.render_smoke && campaign_writable && !campaign_autosave_failed &&
            current_progress != saved_progress) {
            if (sml::storage::merge_and_save_campaign(campaign_path, current_progress,
                                                      progress_error)) {
                saved_progress = current_progress;
                game.session.top_score = current_progress.top_score;
                game.session.wins = current_progress.wins;
            } else {
                campaign_autosave_failed = true;
                std::fprintf(stderr, "could not autosave campaign progress: %s\n",
                             progress_error.c_str());
            }
        }
        ++clock.rendered;
        if (clock.render_limit != 0 && clock.rendered >= clock.render_limit)
            running = false;
        sml::pace(clock);
    }

    // Destruction order remains explicit at the direct ownership site.
    settings.rules = game.rules;
    settings.fullscreen = host_frame.window != nullptr &&
                          (SDL_GetWindowFlags(host_frame.window) & SDL_WINDOW_FULLSCREEN) != 0;
    sml::video::shutdown_output(output);
    audio.shutdown();
    sml::shutdown_window(runtime);
    if (settings_writable && !command.render_smoke &&
        !sml::settings::save(settings_path, settings, settings_error)) {
        std::fprintf(stderr, "could not save settings: %s\n", settings_error.c_str());
    }
    return render_failed ? 1 : 0;
}
