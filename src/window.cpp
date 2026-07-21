#include "window.hpp"

#include "controls.hpp"
#include "debug_menu.hpp"
#include "src/imgui_layer.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <cstdio>

namespace sml {
namespace {

bool place_window(SDL_Window* window, const WindowConfig& config) {
    if (window == nullptr)
        return false;
    if (!config.desktop_placement)
        return true;

    // Restore the requested desktop window after Gubsy loads its shared video
    // profile. Utility is an SDL creation hint used by tiling window managers
    // to keep this centered, resizable game window floating.
    (void)SDL_SetWindowFullscreen(window, false);
    (void)SDL_SetWindowSize(window, config.width, config.height);
    (void)SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    (void)SDL_SyncWindow(window);
    return true;
}

} // namespace

bool initialize_window(GubsyRuntime& runtime, GubsyFrame& frame,
                       const std::filesystem::path& data_root, const WindowConfig& window_config) {
    GubsyAppConfig config;
    config.enable_mods = false;
    config.project_root = SML_MODERN_SOURCE_DIR;
    config.data_root = data_root.string();
    config.engine_assets_root = SML_MODERN_GUBSY_ASSETS_DIR;
    config.window_title = "Native GB Super Mario Land Modern";
    config.window_width = window_config.width;
    config.window_height = window_config.height;
    config.render_width = window_config.width;
    config.render_height = window_config.height;
    config.utility_window = window_config.utility;
    config.resizable_window = true;
    config.apply_display_settings = window_config.apply_display_settings;

    // Gubsy owns SDL and the resizable render target; gameplay remains unaware
    // of either and receives only the current logical viewport dimensions.
    if (!init_gubsy_runtime(runtime, config) || !gubsy_init_sdl_renderer(runtime)) {
        std::fprintf(stderr, "could not initialize Gubsy/SDL: %s\n", SDL_GetError());
        cleanup_gubsy_runtime(runtime);
        return false;
    }
    frame = gubsy_get_frame(runtime);
    if (!place_window(frame.window, window_config) || frame.renderer == nullptr ||
        frame.render_target == nullptr) {
        std::fprintf(stderr, "Gubsy did not provide a complete game window\n");
        cleanup_gubsy_runtime(runtime);
        return false;
    }

    if (!register_controls(runtime, window_config.control_profile)) {
        std::fprintf(stderr, "could not initialize persistent controls\n");
        cleanup_gubsy_runtime(runtime);
        return false;
    }
    if (!init_imgui_layer(frame.window, frame.renderer)) {
        std::fprintf(stderr, "could not initialize the ImGui developer interface\n");
        cleanup_gubsy_runtime(runtime);
        return false;
    }
    ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    assign_unclaimed_gamepads(runtime);
    if (window_config.fullscreen)
        (void)SDL_SetWindowFullscreen(frame.window, true);
    return true;
}

bool window_active(SDL_Window* window) {
    if (window == nullptr)
        return false;
    const SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    return (flags & SDL_WINDOW_MINIMIZED) == 0 && (flags & SDL_WINDOW_INPUT_FOCUS) != 0;
}

WindowInput poll_window_events(GubsyRuntime& runtime, const GubsyFrame& frame, bool& active,
                               bool wait_for_event) {
    WindowInput input;
    input.active = active;
    const auto process = [&](SDL_Event& event) {
        // Gubsy owns SDL event fan-out and forwards each event to ImGui once.
        // Submitting it here as well duplicates mouse button transitions.
        gubsy_process_sdl_event(runtime, event);
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_MINIMIZED ||
            event.type == SDL_EVENT_WINDOW_HIDDEN) {
            active = false;
        } else if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
            active = true;
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            assign_unclaimed_gamepads(runtime);
            input.gamepad_changed = true;
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            input.gamepad_changed = true;
        }
        if (event.type == SDL_EVENT_QUIT)
            input.quit = true;
        if (!imgui_want_capture_mouse() && event.type == SDL_EVENT_MOUSE_MOTION &&
            (event.motion.state & SDL_BUTTON_MMASK) != 0) {
            input.pan_x += event.motion.xrel;
            input.pan_y += event.motion.yrel;
        }
        if (!imgui_want_capture_mouse() && event.type == SDL_EVENT_MOUSE_WHEEL) {
            input.zoom_steps += event.wheel.y > 0.0F ? 1 : event.wheel.y < 0.0F ? -1 : 0;
        }
        if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat)
            return;
        if (event.key.key == SDLK_F1) {
            input.toggle_deployed_tools = true;
        } else if (event.key.key == SDLK_F2) {
            input.toggle_tester_tools = true;
        } else if (event.key.key == SDLK_F3) {
            input.toggle_debug_overlays = true;
        } else if (event.key.key == SDLK_F11 && frame.window != nullptr) {
            const bool fullscreen = (SDL_GetWindowFlags(frame.window) & SDL_WINDOW_FULLSCREEN) != 0;
            (void)SDL_SetWindowFullscreen(frame.window, !fullscreen);
        } else if (!imgui_want_capture_keyboard() &&
                   (event.key.key == SDLK_EQUALS || event.key.key == SDLK_KP_PLUS)) {
            ++input.zoom_steps;
        } else if (!imgui_want_capture_keyboard() &&
                   (event.key.key == SDLK_MINUS || event.key.key == SDLK_KP_MINUS)) {
            --input.zoom_steps;
        }
    };

    SDL_Event event;
    if (wait_for_event && SDL_WaitEvent(&event))
        process(event);
    while (SDL_PollEvent(&event))
        process(event);
    input.active = active;
    return input;
}

void apply_window_request(SDL_Window* window, DisplayRequest request) {
    if (window == nullptr || request == DisplayRequest::none)
        return;
    if (request == DisplayRequest::toggle_fullscreen) {
        const bool fullscreen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
        (void)SDL_SetWindowFullscreen(window, !fullscreen);
        return;
    }

    (void)SDL_SetWindowFullscreen(window, false);
    if (request == DisplayRequest::window_960)
        (void)SDL_SetWindowSize(window, 960, 720);
    else if (request == DisplayRequest::window_1280)
        (void)SDL_SetWindowSize(window, 1280, 720);
    else if (request == DisplayRequest::window_1920)
        (void)SDL_SetWindowSize(window, 1920, 1080);
    (void)SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

void shutdown_window(GubsyRuntime& runtime) {
    shutdown_imgui_layer();
    cleanup_gubsy_runtime(runtime);
}

} // namespace sml
