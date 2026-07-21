#pragma once

#include <filesystem>

#include <gubsy/runtime.hpp>

namespace sml {

enum class DisplayRequest;

struct WindowConfig {
    int width{1280};
    int height{720};
    bool fullscreen{};
    bool utility{true};
    bool desktop_placement{true};
    bool apply_display_settings{true};
    int control_profile{};
};

struct WindowInput {
    bool quit{};
    bool active{true};
    bool toggle_deployed_tools{};
    bool toggle_tester_tools{};
    bool toggle_debug_overlays{};
    bool gamepad_changed{};
    int zoom_steps{};
    float pan_x{};
    float pan_y{};
};

bool initialize_window(GubsyRuntime& runtime, GubsyFrame& frame,
                       const std::filesystem::path& data_root, const WindowConfig& config);
bool window_active(SDL_Window* window);
WindowInput poll_window_events(GubsyRuntime& runtime, const GubsyFrame& frame, bool& active,
                               bool wait_for_event = false);
void apply_window_request(SDL_Window* window, DisplayRequest request);
void shutdown_window(GubsyRuntime& runtime);

} // namespace sml
