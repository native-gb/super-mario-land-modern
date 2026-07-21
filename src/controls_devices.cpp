#include "controls_menu_internal.hpp"

#include "controls.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>
#include <imgui.h>

#include <algorithm>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace sml::controls_detail {

bool assigned_to_player_one(const GubsyLobbyState& lobby, int device_id) {
    if (lobby.local_players.empty())
        return false;
    return std::ranges::any_of(
        lobby.local_players.front().devices, [device_id](GubsyLobbyDeviceAssignment device) {
            return device.type == InputSourceType::Gamepad && device.device_id == device_id;
        });
}

int draw_browser_gamepads() {
#ifdef __EMSCRIPTEN__
    if (emscripten_sample_gamepad_data() != EMSCRIPTEN_RESULT_SUCCESS) {
        ImGui::Text("Browser Gamepad API: unavailable");
        return -1;
    }

    int connected = 0;
    const int slots = emscripten_get_num_gamepads();
    for (int index = 0; index < slots; ++index) {
        EmscriptenGamepadEvent gamepad{};
        if (emscripten_get_gamepad_status(index, &gamepad) != EMSCRIPTEN_RESULT_SUCCESS ||
            !gamepad.connected) {
            continue;
        }
        ++connected;
        ImGui::BulletText("Browser %d: %s", gamepad.index, gamepad.id);
        ImGui::Indent();
        ImGui::TextDisabled("mapping %s, %d buttons, %d axes",
                            gamepad.mapping[0] ? gamepad.mapping : "none", gamepad.numButtons,
                            gamepad.numAxes);
        ImGui::Unindent();
    }
    ImGui::Text("Browser Gamepad API: %d connected", connected);
    return connected;
#else
    return -1;
#endif
}

void draw_input_diagnostics(GubsyRuntime& runtime) {
    ImGui::SeparatorText("Detection diagnostics");
    const int browser_count = draw_browser_gamepads();

    int joystick_count = 0;
    SDL_JoystickID* joysticks = SDL_GetJoysticks(&joystick_count);
    int mapped_count = 0;
    for (int index = 0; index < joystick_count; ++index) {
        const SDL_JoystickID id = joysticks[index];
        const bool mapped = SDL_IsGamepad(id);
        mapped_count += mapped ? 1 : 0;
        const char* name = SDL_GetJoystickNameForID(id);
        ImGui::BulletText("SDL %u: %s%s", id, name && *name ? name : "Unknown joystick",
                          mapped ? "" : " (not mapped as a gamepad)");
    }
    SDL_free(joysticks);

    const int opened_count = static_cast<int>(gubsy_get_gamepads(runtime).size());
    ImGui::Text("SDL joysticks: %d | mapped gamepads: %d | Gubsy opened: %d", joystick_count,
                mapped_count, opened_count);

    if (browser_count > 0 && joystick_count == 0) {
        ImGui::TextColored(ImVec4(1.0F, 0.75F, 0.25F, 1.0F),
                           "Browser sees the controller, but SDL has not discovered it. Rescan.");
    } else if (joystick_count > 0 && mapped_count == 0) {
        ImGui::TextColored(ImVec4(1.0F, 0.45F, 0.3F, 1.0F),
                           "SDL sees a joystick, but has no standard gamepad mapping for it.");
    } else if (mapped_count > opened_count) {
        ImGui::TextColored(ImVec4(1.0F, 0.45F, 0.3F, 1.0F),
                           "SDL recognizes a gamepad that Gubsy could not open.");
    }
}

void draw_controllers(GubsyRuntime& runtime, std::string& status) {
    if (ImGui::Button("Rescan controllers")) {
        gubsy_refresh_gamepads(runtime);
        assign_unclaimed_gamepads(runtime);
        status = gubsy_get_gamepads(runtime).empty() ? "No controllers detected"
                                                     : "Controller scan complete";
    }

#ifdef __EMSCRIPTEN__
    ImGui::TextWrapped("Chrome may hide a connected controller until you press a button on it. "
                       "Press a controller button, then choose Rescan controllers.");
#else
    ImGui::TextWrapped("Connected controllers are detected automatically. Rescan if a device was "
                       "connected before the game opened but does not appear here.");
#endif

    draw_input_diagnostics(runtime);

    const std::vector<GubsyGamepad> gamepads = gubsy_get_gamepads(runtime);
    if (gamepads.empty()) {
        ImGui::Separator();
        ImGui::TextDisabled("No controllers detected.");
        return;
    }

    for (const GubsyGamepad& gamepad : gamepads) {
        ImGui::PushID(gamepad.device_id);
        ImGui::SeparatorText(gamepad.name.c_str());
        ImGui::TextDisabled("SDL device %d", gamepad.device_id);
        if (assigned_to_player_one(gubsy_get_lobby_state(runtime), gamepad.device_id)) {
            ImGui::TextUnformatted("Assigned to Mario");
        } else if (ImGui::Button("Assign to Mario")) {
            assign_unclaimed_gamepads(runtime);
            status = assigned_to_player_one(gubsy_get_lobby_state(runtime), gamepad.device_id)
                         ? "Controller assigned to Mario"
                         : "Could not assign controller";
        }
        ImGui::PopID();
    }
}

} // namespace sml::controls_detail
