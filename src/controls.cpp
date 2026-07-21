#include "controls.hpp"

#include <SDL3/SDL.h>
#include <gubsy/input/binds_profile.hpp>
#include <gubsy/runtime.hpp>

#include <algorithm>
#include <vector>

namespace sml {
namespace {

constexpr int primary_profile = 5301;
constexpr int alternate_profile = 5302;
constexpr float trigger_threshold = 0.25F;

void bind(BindsProfile& profile, GubsyButton button, HostAction action) {
    bind_button(profile, button, static_cast<int>(action));
}

void bind(BindsProfile& profile, Gubsy1DAnalog axis, AnalogAction action) {
    bind_1d_analog(profile, axis, static_cast<int>(action));
}

void bind_gamepad(BindsProfile& profile) {
    bind(profile, GubsyButton::GP_DPAD_LEFT, HostAction::left);
    bind(profile, GubsyButton::GP_DPAD_RIGHT, HostAction::right);
    bind(profile, GubsyButton::GP_DPAD_UP, HostAction::up);
    bind(profile, GubsyButton::GP_DPAD_DOWN, HostAction::down);
    bind(profile, GubsyButton::GP_A, HostAction::jump);
    bind(profile, GubsyButton::GP_B, HostAction::run);
    bind(profile, GubsyButton::GP_B, HostAction::powerball);
    bind(profile, GubsyButton::GP_START, HostAction::start);
    bind(profile, GubsyButton::GP_BACK, HostAction::select);
    bind(profile, GubsyButton::GP_GUIDE, HostAction::quit);
    bind(profile, Gubsy1DAnalog::GP_LEFT_TRIGGER, AnalogAction::run);
    bind(profile, Gubsy1DAnalog::GP_RIGHT_TRIGGER, AnalogAction::powerball);
}

bool has_binding(const BindsProfile& profile, GubsyButton button, HostAction action) {
    return std::ranges::any_of(profile.button_binds(), [button, action](const auto& binding) {
        return binding.device_button == static_cast<int>(button) &&
               binding.action == static_cast<int>(action);
    });
}

bool has_axis(const BindsProfile& profile, AnalogAction action) {
    return std::ranges::any_of(profile.axis_1d_binds(), [action](const auto& binding) {
        return binding.axis_1d == static_cast<int>(action);
    });
}

bool has_action(const BindsProfile& profile, HostAction action) {
    return std::ranges::any_of(profile.button_binds(), [action](const auto& binding) {
        return binding.action == static_cast<int>(action);
    });
}

BindsProfile default_profile(int slot) {
    BindsProfile profile;
    profile.id = slot == 0 ? primary_profile : alternate_profile;
    profile.name = slot == 0 ? "SMLModernPrimaryV1" : "SMLModernAlternateV1";

    if (slot == 0) {
        // Arrow keys and Z/X preserve the conventional emulator placement;
        // WASD, Space, and Shift are parallel defaults in the same profile.
        bind(profile, GubsyButton::KB_LEFT, HostAction::left);
        bind(profile, GubsyButton::KB_A, HostAction::left);
        bind(profile, GubsyButton::KB_RIGHT, HostAction::right);
        bind(profile, GubsyButton::KB_D, HostAction::right);
        bind(profile, GubsyButton::KB_UP, HostAction::up);
        bind(profile, GubsyButton::KB_W, HostAction::up);
        bind(profile, GubsyButton::KB_DOWN, HostAction::down);
        bind(profile, GubsyButton::KB_S, HostAction::down);
        bind(profile, GubsyButton::KB_Z, HostAction::jump);
        bind(profile, GubsyButton::KB_SPACE, HostAction::jump);
        bind(profile, GubsyButton::KB_X, HostAction::run);
        bind(profile, GubsyButton::KB_X, HostAction::powerball);
        bind(profile, GubsyButton::KB_L, HostAction::run);
        bind(profile, GubsyButton::KB_L, HostAction::powerball);
        bind(profile, GubsyButton::KB_LSHIFT, HostAction::run);
        bind(profile, GubsyButton::KB_LSHIFT, HostAction::powerball);
        bind(profile, GubsyButton::KB_ENTER, HostAction::start);
        bind(profile, GubsyButton::KB_BACKSPACE, HostAction::select);
        bind(profile, GubsyButton::KB_ESCAPE, HostAction::quit);
    } else {
        // The alternate slot is independently editable and begins with a
        // compact right-hand keyboard layout. Gamepad semantics stay stable.
        bind(profile, GubsyButton::KB_J, HostAction::left);
        bind(profile, GubsyButton::KB_L, HostAction::right);
        bind(profile, GubsyButton::KB_I, HostAction::up);
        bind(profile, GubsyButton::KB_K, HostAction::down);
        bind(profile, GubsyButton::KB_U, HostAction::jump);
        bind(profile, GubsyButton::KB_O, HostAction::run);
        bind(profile, GubsyButton::KB_O, HostAction::powerball);
        bind(profile, GubsyButton::KB_P, HostAction::start);
        bind(profile, GubsyButton::KB_Y, HostAction::select);
        bind(profile, GubsyButton::KB_ESCAPE, HostAction::quit);
    }
    bind_gamepad(profile);
    return profile;
}

int profile_id(int slot) {
    return slot == 0 ? primary_profile : alternate_profile;
}

bool install_or_migrate_profile(GubsyRuntime& runtime, int slot) {
    const BindsProfile defaults = default_profile(slot);
    const BindsProfile* installed = gubsy_find_binds_profile(runtime, defaults.id);
    if (installed == nullptr)
        return gubsy_replace_binds_profile(runtime, defaults);
    BindsProfile migrated = *installed;
    bool changed = false;

    // New defaults are additive so every unrelated persisted edit survives.
    if (slot == 0 && !has_binding(migrated, GubsyButton::KB_L, HostAction::run)) {
        bind(migrated, GubsyButton::KB_L, HostAction::run);
        changed = true;
    }
    const bool legacy_combined_fire = !has_action(migrated, HostAction::powerball) &&
                                      !has_axis(migrated, AnalogAction::powerball);
    if (legacy_combined_fire) {
        // Every old B/run button also fired a Superball. Preserve those
        // physical choices while making the two commands independently editable.
        const std::vector<ginput::ButtonBind> old_buttons = migrated.button_binds();
        for (const ginput::ButtonBind& binding : old_buttons) {
            if (binding.action == static_cast<int>(HostAction::run))
                bind_button(migrated, binding.device_button,
                            static_cast<int>(HostAction::powerball));
        }
        for (std::size_t index = migrated.axis_1d_binds().size(); index > 0; --index) {
            const ginput::Axis1DBind& binding = migrated.axis_1d_binds()[index - 1];
            if (binding.device_axis == static_cast<int>(Gubsy1DAnalog::GP_RIGHT_TRIGGER) &&
                binding.axis_1d == static_cast<int>(AnalogAction::run)) {
                (void)remove_bind_at(migrated, BindsActionType::Analog1D,
                                     static_cast<int>(index - 1));
            }
        }
        bind(migrated, Gubsy1DAnalog::GP_LEFT_TRIGGER, AnalogAction::run);
        bind(migrated, Gubsy1DAnalog::GP_RIGHT_TRIGGER, AnalogAction::powerball);
        changed = true;
    }
    return !changed || gubsy_replace_binds_profile(runtime, migrated);
}

bool gamepad_assigned(const GubsyLobbyState& lobby, int device_id) {
    for (const GubsyLobbyPlayer& player : lobby.local_players) {
        const bool found =
            std::ranges::any_of(player.devices, [device_id](GubsyLobbyDeviceAssignment device) {
                return device.type == InputSourceType::Gamepad && device.device_id == device_id;
            });
        if (found)
            return true;
    }
    return false;
}

} // namespace

bool register_controls(GubsyRuntime& runtime, int profile) {
    BindsSchema schema;
    (void)schema.add_action(static_cast<int>(HostAction::left), "Left", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::right), "Right", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::up), "Up", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::down), "Down", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::jump), "A / Jump", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::run), "B / Run", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::start), "Start", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::select), "Select", "Game Boy");
    (void)schema.add_action(static_cast<int>(HostAction::quit), "Quit", "Application");
    (void)schema.add_action(static_cast<int>(HostAction::powerball), "Powerball / Fire",
                            "Game Boy");
    (void)schema.add_axis_1d(static_cast<int>(AnalogAction::run), "B / Run", "Game Boy");
    (void)schema.add_axis_1d(static_cast<int>(AnalogAction::powerball), "Powerball / Fire",
                             "Game Boy");
    gubsy_register_binds_schema(runtime, schema);

    // Both user-editable slots persist in Gubsy's binds profile store. Missing
    // slots receive defaults; migrations preserve every unrelated user bind.
    for (int slot = 0; slot < control_profile_count; ++slot) {
        if (!install_or_migrate_profile(runtime, slot)) {
            return false;
        }
    }
    return select_control_profile(runtime, profile);
}

int control_profile_id(int profile) {
    return profile >= 0 && profile < control_profile_count ? profile_id(profile) : -1;
}

bool select_control_profile(GubsyRuntime& runtime, int profile) {
    if (profile < 0 || profile >= control_profile_count)
        return false;
    return gubsy_set_lobby_player_binds_profile(runtime, 0, profile_id(profile));
}

bool reset_controls(GubsyRuntime& runtime, int profile) {
    if (profile < 0 || profile >= control_profile_count)
        return false;
    return gubsy_replace_binds_profile(runtime, default_profile(profile));
}

void assign_unclaimed_gamepads(GubsyRuntime& runtime) {
    int count = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
    if (gamepads == nullptr)
        return;
    for (int index = 0; index < count; ++index) {
        const int device = static_cast<int>(gamepads[index]);
        if (gamepad_assigned(gubsy_get_lobby_state(runtime), device))
            continue;
        gubsy_toggle_lobby_player_device(runtime, 0, {InputSourceType::Gamepad, device});
    }
    SDL_free(gamepads);
}

bool host_action_down(GubsyRuntime& runtime, HostAction action) {
    return gubsy_lobby_player_action_down(runtime, 0, static_cast<int>(action));
}

bool analog_action_down(GubsyRuntime& runtime, AnalogAction action) {
    return gubsy_lobby_player_axis_1d_down(runtime, 0, static_cast<int>(action), trigger_threshold);
}

Buttons read_buttons(GubsyRuntime& runtime) {
    return {
        .left = host_action_down(runtime, HostAction::left),
        .right = host_action_down(runtime, HostAction::right),
        .up = host_action_down(runtime, HostAction::up),
        .down = host_action_down(runtime, HostAction::down),
        .jump = host_action_down(runtime, HostAction::jump),
        .run = host_action_down(runtime, HostAction::run) ||
               analog_action_down(runtime, AnalogAction::run),
        .powerball = host_action_down(runtime, HostAction::powerball) ||
                     analog_action_down(runtime, AnalogAction::powerball),
        .start = host_action_down(runtime, HostAction::start),
        .select = host_action_down(runtime, HostAction::select),
    };
}

} // namespace sml
