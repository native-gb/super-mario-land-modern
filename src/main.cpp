#include "audio/output.hpp"
#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/rom.hpp"
#include "controls_menu.hpp"
#include "debug_menu.hpp"
#include "frame.hpp"
#include "game/replay.hpp"
#include "game/state.hpp"
#include "launch_options.hpp"
#include "settings.hpp"
#include "storage/campaign.hpp"
#include "video/interpolation.hpp"
#include "video/output.hpp"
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
    GubsyRuntime runtime;
    GubsyFrame host_frame;
    const sml::WindowConfig window_config{
        .width = options.width,
        .height = options.height,
        .fullscreen = settings.fullscreen,
        .apply_display_settings = !options.render_smoke,
        .control_profile = settings.control_profile,
    };
    if (!sml::initialize_window(runtime, host_frame, data_root, window_config))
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
    sml::video::MotionHistory motion;
    sml::DebugUi debug;
    sml::audio::Output audio;
    sml::video::Output output;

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
    bool applied_vsync = settings.vsync;
    (void)SDL_SetRenderVSync(host_frame.renderer, applied_vsync ? 1 : 0);
    sml::start_clock(clock);

    // Track persisted snapshots independently from live settings and campaign
    // state so failed writes do not retry every presentation frame.
    sml::settings::Settings saved_settings = loaded_settings;
    sml::storage::CampaignProgress saved_progress = progress;
    bool settings_autosave_failed = false;
    bool campaign_autosave_failed = false;

    bool running = true;
    bool host_active = sml::window_active(host_frame.window);
    bool render_failed = false;
    while (running) {
        // 1. Update host time, dispatch window/debug requests, and sample input.
        const sml::HostFrameStatus frame_status =
            sml::begin_host_frame(runtime, host_frame, options.render_smoke, host_active, clock,
                                  settings, controls, debug, input, game);
        if (frame_status == sml::HostFrameStatus::quit)
            break;
        if (frame_status == sml::HostFrameStatus::suspended)
            continue;
        sml::apply_debug_requests(runtime, debug, replay, game, content, audio, input, motion);

        // 2. Advance zero or more fixed deterministic Super Mario Land steps.
        sml::advance_game_frame(clock, debug, replay, game, input, motion, audio,
                                !options.render_smoke);

        // 3. Compose and present current state once at the host frame rate.
        if (!sml::render_host_frame(runtime, host_frame, clock, game, content, settings, output,
                                    motion, controls, debug, replay, audio, applied_vsync)) {
            render_failed = true;
            running = false;
        }

        // Persist independent host choices and monotonic campaign progress as
        // soon as they change. Malformed source files remain untouched.
        settings.rules = game.rules;
        settings.fullscreen = host_frame.window != nullptr &&
                              (SDL_GetWindowFlags(host_frame.window) & SDL_WINDOW_FULLSCREEN) != 0;
        if (!options.render_smoke && settings_writable && !settings_autosave_failed &&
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
        if (!options.render_smoke && campaign_writable && !campaign_autosave_failed &&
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

    // Persist final host choices, then release resources in their visible
    // ownership order.
    settings.rules = game.rules;
    settings.fullscreen = host_frame.window != nullptr &&
                          (SDL_GetWindowFlags(host_frame.window) & SDL_WINDOW_FULLSCREEN) != 0;
    sml::video::shutdown_output(output);
    audio.shutdown();
    sml::shutdown_window(runtime);
    if (settings_writable && !options.render_smoke &&
        !sml::settings::save(settings_path, settings, settings_error)) {
        std::fprintf(stderr, "could not save settings: %s\n", settings_error.c_str());
    }
    return render_failed ? 1 : 0;
}
