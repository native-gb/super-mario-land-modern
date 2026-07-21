#include "controls.hpp"
#include "game/state.hpp"

#include <SDL3/SDL.h>
#include <gubsy/input/binds_profile.hpp>
#include <gubsy/runtime.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

struct VirtualGamepad {
    SDL_JoystickID id{};
    SDL_Joystick* joystick{};

    VirtualGamepad() {
        SDL_VirtualJoystickDesc description{};
        SDL_INIT_INTERFACE(&description);
        description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        description.naxes = SDL_GAMEPAD_AXIS_COUNT;
        description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        description.name = "SML Modern virtual gamepad";
        id = SDL_AttachVirtualJoystick(&description);
        require(id != 0, SDL_GetError());
        joystick = SDL_OpenJoystick(id);
        require(joystick != nullptr, SDL_GetError());
        require(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_MIN_SINT16),
                SDL_GetError());
        require(
            SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_MIN_SINT16),
            SDL_GetError());
        SDL_UpdateJoysticks();
    }

    VirtualGamepad(const VirtualGamepad&) = delete;
    VirtualGamepad& operator=(const VirtualGamepad&) = delete;

    ~VirtualGamepad() {
        if (joystick != nullptr)
            SDL_CloseJoystick(joystick);
        if (id != 0)
            (void)SDL_DetachVirtualJoystick(id);
    }

    void set(SDL_GamepadButton button, bool pressed) {
        require(SDL_SetJoystickVirtualButton(joystick, button, pressed), SDL_GetError());
        SDL_UpdateJoysticks();
    }

    void set(SDL_GamepadAxis axis, Sint16 value) {
        require(SDL_SetJoystickVirtualAxis(joystick, axis, value), SDL_GetError());
        SDL_UpdateJoysticks();
    }

    void release_triggers() {
        set(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_MIN_SINT16);
        set(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_MIN_SINT16);
    }

    void detach() {
        SDL_CloseJoystick(joystick);
        joystick = nullptr;
        require(SDL_DetachVirtualJoystick(id), SDL_GetError());
        id = 0;
    }
};

void pump(GubsyRuntime& runtime) {
    SDL_Event event;
    while (SDL_PollEvent(&event))
        gubsy_process_sdl_event(runtime, event);
    gubsy_update_device_state(runtime);
}

void clear_gamepads(GubsyRuntime& runtime) {
    const auto devices = gubsy_get_lobby_state(runtime).local_players[0].devices;
    for (GubsyLobbyDeviceAssignment device : devices) {
        if (device.type == InputSourceType::Gamepad)
            gubsy_toggle_lobby_player_device(runtime, 0, device);
    }
}

bool assigned(GubsyRuntime& runtime, int id) {
    const GubsyLobbyPlayer& player = gubsy_get_lobby_state(runtime).local_players[0];
    return std::ranges::any_of(player.devices, [id](GubsyLobbyDeviceAssignment device) {
        return device.type == InputSourceType::Gamepad && device.device_id == id;
    });
}

void expect_only(sml::Buttons buttons, sml::HostAction action) {
    const sml::Buttons expected{
        .left = action == sml::HostAction::left,
        .right = action == sml::HostAction::right,
        .up = action == sml::HostAction::up,
        .down = action == sml::HostAction::down,
        .jump = action == sml::HostAction::jump,
        .run = action == sml::HostAction::run,
        .powerball = action == sml::HostAction::powerball,
        .start = action == sml::HostAction::start,
        .select = action == sml::HostAction::select,
    };
    if (buttons != expected) {
        std::fprintf(stderr, "observed=%d%d%d%d%d%d%d%d%d expected action=%d\n", buttons.left,
                     buttons.right, buttons.up, buttons.down, buttons.jump, buttons.run,
                     buttons.powerball, buttons.start, buttons.select, static_cast<int>(action));
    }
    require(buttons.left == (action == sml::HostAction::left), "left mismatch");
    require(buttons.right == (action == sml::HostAction::right), "right mismatch");
    require(buttons.up == (action == sml::HostAction::up), "up mismatch");
    require(buttons.down == (action == sml::HostAction::down), "down mismatch");
    require(buttons.jump == (action == sml::HostAction::jump), "A mismatch");
    require(buttons.run == (action == sml::HostAction::run), "B mismatch");
    require(buttons.powerball == (action == sml::HostAction::powerball), "powerball mismatch");
    require(buttons.start == (action == sml::HostAction::start), "start mismatch");
    require(buttons.select == (action == sml::HostAction::select), "select mismatch");
}

void verify_button(GubsyRuntime& runtime, VirtualGamepad& gamepad, SDL_GamepadButton button,
                   sml::HostAction action) {
    gamepad.set(button, true);
    pump(runtime);
    expect_only(sml::read_buttons(runtime), action);
    gamepad.set(button, false);
    pump(runtime);
    require(sml::read_buttons(runtime) == sml::Buttons{}, "released button stayed active");
}

void verify_trigger(GubsyRuntime& runtime, VirtualGamepad& gamepad, SDL_GamepadAxis axis,
                    sml::HostAction action) {
    gamepad.set(axis, SDL_MAX_SINT16);
    pump(runtime);
    expect_only(sml::read_buttons(runtime), action);
    gamepad.set(axis, SDL_MIN_SINT16);
    pump(runtime);
    require(sml::read_buttons(runtime) == sml::Buttons{}, "released trigger stayed active");
}

void verify_game_b(GubsyRuntime& runtime, VirtualGamepad& gamepad) {
    gamepad.set(SDL_GAMEPAD_BUTTON_EAST, true);
    pump(runtime);
    sml::Buttons expected;
    expected.run = true;
    expected.powerball = true;
    require(sml::read_buttons(runtime) == expected, "Game Boy B commands did not stay paired");
    gamepad.set(SDL_GAMEPAD_BUTTON_EAST, false);
    pump(runtime);
    require(sml::read_buttons(runtime) == sml::Buttons{}, "released B stayed active");
}

void controller_press(GubsyRuntime& runtime, VirtualGamepad& gamepad, sml::GameState& game,
                      SDL_GamepadButton button) {
    gamepad.set(button, true);
    pump(runtime);
    const sml::Buttons pressed = sml::read_buttons(runtime);
    sml::step_game(game, {.held = pressed, .pressed = pressed});
    gamepad.set(button, false);
    pump(runtime);
}

sml::GameResources tiny_campaign() {
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(40);
    return {
        .levels = {std::move(level)},
        .actors = {},
        .demos = {},
    };
}

bool profile_has_every_action(const BindsProfile& profile) {
    for (int action = static_cast<int>(sml::HostAction::left);
         action <= static_cast<int>(sml::HostAction::powerball); ++action) {
        if (!std::ranges::any_of(profile.button_binds(), [action](const ginput::ButtonBind& bind) {
                return bind.action == action;
            })) {
            return false;
        }
    }
    return true;
}

bool profile_has_binding(const BindsProfile& profile, GubsyButton button, sml::HostAction action) {
    return std::ranges::any_of(profile.button_binds(), [button, action](const auto& bind) {
        return bind.device_button == static_cast<int>(button) &&
               bind.action == static_cast<int>(action);
    });
}

bool profile_has_binding(const BindsProfile& profile, Gubsy1DAnalog axis,
                         sml::AnalogAction action) {
    return std::ranges::any_of(profile.axis_1d_binds(), [axis, action](const auto& bind) {
        return bind.device_axis == static_cast<int>(axis) &&
               bind.axis_1d == static_cast<int>(action);
    });
}

} // namespace

int main() {
    GubsyRuntime runtime;
    bool runtime_ready = false;
    bool sdl_ready = false;
    const std::filesystem::path data_root =
        std::filesystem::temp_directory_path() / "sml-modern-input-test";
    try {
        std::error_code ignored;
        std::filesystem::remove_all(data_root, ignored);
        require(SDL_InitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS),
                "could not initialize SDL gamepad input");
        sdl_ready = true;
        GubsyAppConfig config;
        config.enable_mods = false;
        config.project_root = std::filesystem::current_path().string();
        config.data_root = data_root.string();
        require(init_gubsy_runtime(runtime, config), "could not initialize Gubsy");
        runtime_ready = true;
        require(sml::register_controls(runtime, 0), "could not register controls");
        for (int profile = 0; profile < sml::control_profile_count; ++profile) {
            const BindsProfile* binds =
                gubsy_find_binds_profile(runtime, sml::control_profile_id(profile));
            require(binds != nullptr && profile_has_every_action(*binds),
                    "action profile is incomplete");
        }
        const BindsProfile* primary = gubsy_find_binds_profile(runtime, sml::control_profile_id(0));
        require(primary != nullptr &&
                    profile_has_binding(*primary, GubsyButton::KB_L, sml::HostAction::run) &&
                    profile_has_binding(*primary, GubsyButton::KB_L, sml::HostAction::powerball) &&
                    profile_has_binding(*primary, Gubsy1DAnalog::GP_LEFT_TRIGGER,
                                        sml::AnalogAction::run) &&
                    profile_has_binding(*primary, Gubsy1DAnalog::GP_RIGHT_TRIGGER,
                                        sml::AnalogAction::powerball),
                "run defaults were incomplete");

        // Existing V1 profiles gain the new keyboard and trigger defaults.
        BindsProfile old_primary = *primary;
        remove_binds_for_action(old_primary, BindsActionType::Button,
                                static_cast<int>(sml::HostAction::run));
        bind_button(old_primary, GubsyButton::KB_X, static_cast<int>(sml::HostAction::run));
        bind_button(old_primary, GubsyButton::KB_LSHIFT, static_cast<int>(sml::HostAction::run));
        bind_button(old_primary, GubsyButton::GP_B, static_cast<int>(sml::HostAction::run));
        remove_binds_for_action(old_primary, BindsActionType::Button,
                                static_cast<int>(sml::HostAction::powerball));
        remove_binds_for_action(old_primary, BindsActionType::Analog1D,
                                static_cast<int>(sml::AnalogAction::run));
        remove_binds_for_action(old_primary, BindsActionType::Analog1D,
                                static_cast<int>(sml::AnalogAction::powerball));
        bind_1d_analog(old_primary, Gubsy1DAnalog::GP_RIGHT_TRIGGER,
                       static_cast<int>(sml::AnalogAction::run));
        require(gubsy_replace_binds_profile(runtime, old_primary),
                "could not create old primary profile");
        require(sml::register_controls(runtime, 0), "could not migrate primary controls");
        primary = gubsy_find_binds_profile(runtime, sml::control_profile_id(0));
        require(primary != nullptr &&
                    profile_has_binding(*primary, GubsyButton::KB_X, sml::HostAction::run) &&
                    profile_has_binding(*primary, GubsyButton::KB_L, sml::HostAction::run) &&
                    profile_has_binding(*primary, GubsyButton::KB_X, sml::HostAction::powerball) &&
                    profile_has_binding(*primary, Gubsy1DAnalog::GP_LEFT_TRIGGER,
                                        sml::AnalogAction::run) &&
                    profile_has_binding(*primary, Gubsy1DAnalog::GP_RIGHT_TRIGGER,
                                        sml::AnalogAction::powerball) &&
                    !profile_has_binding(*primary, Gubsy1DAnalog::GP_RIGHT_TRIGGER,
                                         sml::AnalogAction::run),
                "run migration replaced existing controls");
        clear_gamepads(runtime);

        VirtualGamepad gamepad;
        pump(runtime);
        sml::assign_unclaimed_gamepads(runtime);
        gamepad.release_triggers();
        pump(runtime);
        require(assigned(runtime, static_cast<int>(gamepad.id)),
                "hot-plugged gamepad was not assigned");

        // The browser exposes some controllers only after its first physical
        // button press. The Controls-tab rescan must retain and reclaim every
        // pad once SDL can see it.
        gubsy_refresh_gamepads(runtime);
        sml::assign_unclaimed_gamepads(runtime);
        require(assigned(runtime, static_cast<int>(gamepad.id)),
                "controller rescan lost the player assignment");

        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT, sml::HostAction::left);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, sml::HostAction::right);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP, sml::HostAction::up);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN, sml::HostAction::down);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_SOUTH, sml::HostAction::jump);
        verify_game_b(runtime, gamepad);
        verify_trigger(runtime, gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, sml::HostAction::run);
        verify_trigger(runtime, gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                       sml::HostAction::powerball);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_START, sml::HostAction::start);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_BACK, sml::HostAction::select);

        // Each profile is independently selected, editable, saved, and reset.
        const BindsProfile* source = gubsy_find_binds_profile(runtime, sml::control_profile_id(0));
        require(source != nullptr, "primary profile disappeared");
        BindsProfile edited = *source;
        remove_binds_for_action(edited, BindsActionType::Button,
                                static_cast<int>(sml::HostAction::jump));
        bind_button(edited, GubsyButton::GP_MISC1, static_cast<int>(sml::HostAction::jump));
        require(gubsy_replace_binds_profile(runtime, edited), "could not persist edited binding");
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_MISC1, sml::HostAction::jump);

        // Recreate the entire input runtime from the same data root. The
        // edited slot must come back from disk rather than from the old pool.
        cleanup_gubsy_runtime(runtime);
        runtime_ready = false;
        require(init_gubsy_runtime(runtime, config),
                "could not recreate Gubsy for persistence check");
        runtime_ready = true;
        require(sml::register_controls(runtime, 0), "could not reload persisted controls");
        clear_gamepads(runtime);
        pump(runtime);
        sml::assign_unclaimed_gamepads(runtime);
        gamepad.release_triggers();
        pump(runtime);
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_MISC1, sml::HostAction::jump);
        require(sml::select_control_profile(runtime, 1), "could not select alternate profile");
        verify_button(runtime, gamepad, SDL_GAMEPAD_BUTTON_SOUTH, sml::HostAction::jump);
        require(sml::select_control_profile(runtime, 0) && sml::reset_controls(runtime, 0),
                "could not restore primary profile");

        // The physical Start binding reaches the title flow without keyboard
        // assistance and installs the selected first level.
        sml::GameState game;
        sml::start_game(game, tiny_campaign());
        require(game.phase == sml::GamePhase::title, "title did not start");
        controller_press(runtime, gamepad, game, SDL_GAMEPAD_BUTTON_START);
        require(game.phase == sml::GamePhase::level_start,
                "controller could not start the campaign");

        const int detached = static_cast<int>(gamepad.id);
        gamepad.detach();
        pump(runtime);
        require(!assigned(runtime, detached), "detached gamepad remained assigned");
        {
            VirtualGamepad replacement;
            pump(runtime);
            sml::assign_unclaimed_gamepads(runtime);
            replacement.release_triggers();
            pump(runtime);
            require(assigned(runtime, static_cast<int>(replacement.id)),
                    "replacement gamepad was not assigned");
            verify_game_b(runtime, replacement);
        }
        pump(runtime);

        cleanup_gubsy_runtime(runtime);
        runtime_ready = false;
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS);
        sdl_ready = false;
        std::filesystem::remove_all(data_root, ignored);
        std::puts("[input] profiles, rebinding, hot-plug, and controller flow passed");
        return 0;
    } catch (const std::exception& exception) {
        if (runtime_ready)
            cleanup_gubsy_runtime(runtime);
        if (sdl_ready)
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS);
        std::error_code ignored;
        std::filesystem::remove_all(data_root, ignored);
        std::fprintf(stderr, "[input] %s\n", exception.what());
        return 1;
    }
}
