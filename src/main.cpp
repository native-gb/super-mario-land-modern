#include "audio/output.hpp"
#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/rom.hpp"
#include "controls.hpp"
#include "controls_menu.hpp"
#include "debug_commands.hpp"
#include "debug_menu.hpp"
#include "debug_overlay.hpp"
#include "frame.hpp"
#include "game/camera.hpp"
#include "game/replay.hpp"
#include "game/state.hpp"
#include "launch_options.hpp"
#include "settings.hpp"
#include "src/imgui_layer.hpp"
#include "storage/autosave.hpp"
#include "storage/campaign.hpp"
#include "video/frame.hpp"
#include "video/presentation.hpp"
#include "view_commands.hpp"
#include "window.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>

#include <cstdio>
#include <filesystem>
#include <string>

int main(int argc, char** argv) {
    // Parse desktop launch policy before touching persistent state or SDL.
    sml::LaunchOptions options;
    if (!sml::parse_launch_options(argc, argv, options)) {
        sml::print_launch_usage(argv[0]);
        return 2;
    }
    if (options.help) {
        sml::print_launch_usage(argv[0]);
        return 0;
    }

    // Load persistent choices before explicit command-line overrides. A
    // malformed source remains untouched so a bad migration cannot destroy it.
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
    sml::apply_launch_overrides(options, settings);

    sml::storage::CampaignProgress progress;
    std::string progress_error;
    const bool campaign_writable =
        sml::storage::load_campaign(campaign_path, progress, progress_error);
    if (!campaign_writable)
        std::fprintf(stderr, "could not load campaign progress: %s\n", progress_error.c_str());

    // Decode the exact supported cartridge into immutable typed content.
    sml::content::Rom rom;
    sml::content::Catalog content;
    std::string error;
    if (!sml::content::load_rom(options.rom, rom, error) ||
        !sml::content::extract_catalog(rom, content, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    std::printf("Loaded %s\n", sml::content::describe(rom).c_str());
    if (options.smoke)
        return 0;

    // Initialize deterministic gameplay from immutable content and monotonic
    // campaign progress.
    sml::GameState game;
    sml::start_game(game, sml::content::make_game_resources(content), settings.rules);
    game.session.top_score = progress.top_score;
    game.session.wins = progress.wins;
    game.session.expert_mode = progress.wins != 0;
    if (options.render_smoke && !sml::start_level(game, 0)) {
        std::fprintf(stderr, "decoded campaign does not contain level 1-1\n");
        return 1;
    }

    // Open the host window before constructing domains that consume its
    // renderer or device state.
    sml::HostWindow window;
    const sml::WindowConfig window_config{
        .width = options.width,
        .height = options.height,
        .fullscreen = settings.fullscreen,
        .apply_display_settings = !options.render_smoke,
        .vsync = settings.vsync,
        .control_profile = settings.control_profile,
    };
    if (!sml::initialize_window(window, data_root, window_config))
        return 1;

    // Own independent host, presentation, audio, input, replay, and developer
    // domains directly. No aggregate application object hides this graph.
    sml::FrameClock clock{
        .render_limit = options.render_smoke ? 3 : 0,
        .render_rate_cap = sml::video::effective_render_rate(settings.motion_interpolation,
                                                             settings.render_rate_limit),
    };
    sml::FrameInput input;
    sml::ControlsMenu controls;
    sml::Replay replay;
    sml::video::Presentation presentation;
    sml::DebugUi debug;
    sml::audio::Output audio;

    // Apply the optional tester layout and initialize host-controlled audio and
    // presentation timing.
    if (options.tools)
        sml::apply_tool_layout(debug, controls, sml::ToolLayout::tester);
    debug.overlays.triggers = options.tools;
    debug.overlays.territories = options.tools;
    debug.overlays.lifecycles = options.tools;
    if (!audio.initialize(content.audio))
        std::fprintf(stderr, "audio output unavailable: %s\n", SDL_GetError());
    audio.set_volume(settings.music_volume, settings.effects_volume);
    sml::start_clock(clock);

    // Persistence domains track their own last durable snapshot and suppress
    // repeated writes after a failure.
    sml::storage::SettingsAutosave settings_store{
        .path = settings_path,
        .saved = loaded_settings,
        .error = settings_error,
        .enabled = settings_writable && !options.render_smoke,
    };
    sml::storage::CampaignAutosave campaign_store{
        .path = campaign_path,
        .saved = progress,
        .error = progress_error,
        .enabled = campaign_writable && !options.render_smoke,
    };

    bool running = true;
    bool render_failed = false;
    while (running) {
        // Block while inactive when requested. Reset the clock around that wait
        // so focus restoration cannot manufacture a simulation burst.
        const bool suspend_inactive = !options.render_smoke && settings.suspend_when_inactive;
        const bool waited_for_activity = suspend_inactive && !window.active;
        const sml::WindowInput window_input = sml::poll_window_events(window, waited_for_activity);
        if (window_input.quit)
            break;
        if (suspend_inactive && !window_input.active) {
            sml::start_clock(clock);
            continue;
        }
        if (waited_for_activity)
            sml::start_clock(clock);

        // Dispatch host shortcuts before sampling gameplay input. Open tools
        // own keyboard and controller input for the entire presentation frame.
        sml::apply_tool_shortcuts(debug, controls, window_input);

        sml::update_clock(clock);
        imgui_new_frame();
        running = sml::sample_host_input(window.runtime, controls, input);
        sml::sync_controls_navigation(controls);
        if (!running)
            break;

        const bool tools_own_input = debug.visible || controls.visible;
        if (tools_own_input)
            sml::clear_buttons(input.game);

        sml::apply_view_commands(game, window_input, tools_own_input);

        // Apply tester commands at a deterministic boundary. Host-only caches
        // reset only when a command replaced the live game snapshot.
        const sml::DebugCommandResult debug_result =
            sml::apply_debug_commands(debug, replay, game, content.rom_sha1);
        if (debug_result.error != sml::DebugCommandError::none)
            gubsy_add_alert(window.runtime, sml::message(debug_result.error));
        if (debug_result.reset_host_state) {
            audio.reset();
            sml::clear_buttons(input.game);
            sml::video::reset_presentation(presentation);
        }

        // Advance deterministic gameplay at the cartridge cadence. Rendering
        // may run faster, but never changes the number or order of game steps.
        while (sml::step_due(clock)) {
            if (debug.paused && !debug.step)
                continue;

            const auto step_input = sml::next_step_input(replay, input.game);
            if (!step_input)
                continue;

            sml::append_replay_input(replay, *step_input);
            sml::video::capture_before_step(presentation, game);
            sml::step_game(game, *step_input);
            audio.step(game, game.frame_cadence, !options.render_smoke);
            debug.step = false;
        }

        // Compose one presentation snapshot and draw the game below tools.
        sml::update_window(window, clock.elapsed);
        sml::configure_camera(game.camera, game.rules, window.frame.render_width,
                              window.frame.render_height);
        const bool interpolate = !debug.paused && settings.motion_interpolation;
        const sml::video::PresentationConfig presentation_config{
            .interpolate = interpolate,
            .alpha = interpolate ? sml::interpolation_alpha(clock) : 1.0F,
            .backend = settings.renderer,
        };
        if (!sml::video::draw_presentation(presentation, window.frame.renderer,
                                           window.frame.render_target, game, content,
                                           presentation_config) ||
            !sml::draw_window(window)) {
            std::fprintf(stderr, "could not render host frame: %s\n", SDL_GetError());
            render_failed = true;
            running = false;
        } else {
            (void)sml::draw_debug_ui(debug, controls, game, settings, content, audio, replay,
                                     presentation.frame.layout, presentation.output.active_backend);
            sml::draw_controls(controls, window.runtime, settings, debug);
            if (debug.overlays_visible)
                sml::draw_debug_overlays(debug.overlays, game, presentation.frame.layout);

            clock.render_rate_cap = sml::video::effective_render_rate(settings.motion_interpolation,
                                                                      settings.render_rate_limit);
            sml::apply_window_settings(window, settings.vsync, debug.display_request);
            debug.display_request = sml::DisplayRequest::none;
            imgui_render_layer();
            sml::present_window(window);
        }

        // Persist independent host choices and monotonic campaign progress as
        // soon as they change. Malformed source files remain untouched.
        settings.rules = game.rules;
        settings.fullscreen = sml::fullscreen(window);
        sml::storage::autosave(settings_store, settings);

        sml::storage::autosave(campaign_store, game.session);

        running = running && sml::finish_frame(clock);
    }

    // Persist final host choices, then release resources in their visible
    // ownership order.
    settings.rules = game.rules;
    settings.fullscreen = sml::fullscreen(window);
    sml::video::shutdown_presentation(presentation);
    audio.shutdown();
    sml::shutdown_window(window);
    (void)sml::storage::save_final(settings_store, settings);
    return render_failed ? 1 : 0;
}
