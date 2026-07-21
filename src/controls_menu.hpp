#pragma once

#include "game/input.hpp"

#include <string>

class GubsyRuntime;

namespace sml::settings {
struct Settings;
}

namespace sml {

struct DebugUi;

struct ControlsMenu {
    bool visible{};
    bool chord_was_down{};
    bool focus_requested{};
    bool navigation_enabled{};
    std::string status;
};

void open_controls(ControlsMenu& menu);
void toggle_controls(ControlsMenu& menu);
bool controls_chord_pressed(ControlsMenu& menu, const Buttons& buttons);
void sync_controls_navigation(ControlsMenu& menu);
void refresh_controls_navigation(ControlsMenu& menu);
void draw_controls(ControlsMenu& menu, GubsyRuntime& runtime, settings::Settings& settings,
                   const DebugUi& debug);

} // namespace sml
