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
    bool vsync{true};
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

// The host window owns the SDL/Gubsy state that must be created and destroyed
// together. Its fields stay visible so neighboring domains use no service
// locator or application context.
struct HostWindow {
    GubsyRuntime runtime;
    GubsyFrame frame;
    bool active{};
    bool vsync{};
};

bool initialize_window(HostWindow& window, const std::filesystem::path& data_root,
                       const WindowConfig& config);
WindowInput poll_window_events(HostWindow& window, bool wait_for_event = false);
void update_window(HostWindow& window, double elapsed);
bool draw_window(HostWindow& window);
void present_window(HostWindow& window);
void apply_window_settings(HostWindow& window, bool vsync, DisplayRequest request);
bool fullscreen(const HostWindow& window);
void shutdown_window(HostWindow& window);

// Browser lifecycle code owns these domains independently because RAF, IDBFS,
// and the canvas outlive individual native frame calls. The desktop overloads
// above compose the same primitives into one window-domain value.
bool initialize_window(GubsyRuntime& runtime, GubsyFrame& frame,
                       const std::filesystem::path& data_root, const WindowConfig& config);
bool window_active(SDL_Window* window);
WindowInput poll_window_events(GubsyRuntime& runtime, const GubsyFrame& frame, bool& active,
                               bool wait_for_event = false);
void apply_window_request(SDL_Window* window, DisplayRequest request);
void shutdown_window(GubsyRuntime& runtime);

} // namespace sml
