#include "controls_menu.hpp"

#include "controls.hpp"
#include "controls_menu_internal.hpp"
#include "debug_layout.hpp"
#include "debug_menu.hpp"
#include "settings.hpp"

#include <backends/imgui_impl_sdl3.h>
#include <gubsy/runtime.hpp>
#include <imgui.h>

namespace sml {

void open_controls(ControlsMenu& menu) {
    menu.visible = true;
    menu.focus_requested = true;
}

void toggle_controls(ControlsMenu& menu) {
    menu.visible = !menu.visible;
    menu.focus_requested = menu.visible;
}

bool controls_chord_pressed(ControlsMenu& menu, const Buttons& buttons) {
    const bool down = buttons.start && buttons.select;
    const bool pressed = down && !menu.chord_was_down;
    menu.chord_was_down = down;
    return pressed;
}

void sync_controls_navigation(ControlsMenu& menu) {
    if (menu.navigation_enabled == menu.visible || ImGui::GetCurrentContext() == nullptr) {
        return;
    }
    menu.navigation_enabled = menu.visible;
    if (menu.visible) {
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

        // Gubsy normally keeps controllers out of its developer UI. Refresh
        // ImGui's polled pad list when this player-facing menu opens, including
        // pads attached while it was closed.
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    } else {
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    }
}

void refresh_controls_navigation(ControlsMenu& menu) {
    if (menu.visible)
        menu.navigation_enabled = false;
}

void draw_controls(ControlsMenu& menu, GubsyRuntime& runtime, settings::Settings& settings,
                   const DebugUi& debug) {
    if (!menu.visible)
        return;
    if (menu.focus_requested) {
        ImGui::SetNextWindowFocus();
        menu.focus_requested = false;
    }
    if (!place_controls_window(debug))
        ImGui::SetNextWindowSize(ImVec2(520.0F, 640.0F), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Controls", &menu.visible)) {
        ImGui::TextDisabled("Start+Select closes. D-pad and A navigate by controller.");
        if (!menu.status.empty())
            ImGui::TextDisabled("%s", menu.status.c_str());
        int active = settings.control_profile;
        if (ImGui::RadioButton("Primary", active == 0))
            active = 0;
        ImGui::SameLine();
        if (ImGui::RadioButton("Alternate", active == 1))
            active = 1;
        if (active != settings.control_profile) {
            if (select_control_profile(runtime, active)) {
                settings.control_profile = active;
                menu.status = "Active profile changed";
            } else {
                menu.status = "Could not change active profile";
            }
        }
        if (ImGui::BeginTabBar("Profiles")) {
            if (ImGui::BeginTabItem("Controllers")) {
                controls_detail::draw_controllers(runtime, menu.status);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Primary bindings")) {
                controls_detail::draw_profile(menu, runtime, 0);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Alternate bindings")) {
                controls_detail::draw_profile(menu, runtime, 1);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}

} // namespace sml
