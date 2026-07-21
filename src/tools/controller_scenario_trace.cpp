#include "tools/scenario_trace.hpp"

#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/rom.hpp"
#include "controls.hpp"

#include <SDL3/SDL.h>
#include <gubsy/runtime.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

struct ButtonBinding {
    SDL_GamepadButton button{};
    bool sml::Buttons::*held{};
};

constexpr std::array<ButtonBinding, 8> bindings{{
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, &sml::Buttons::left},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, &sml::Buttons::right},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, &sml::Buttons::up},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, &sml::Buttons::down},
    {SDL_GAMEPAD_BUTTON_SOUTH, &sml::Buttons::jump},
    {SDL_GAMEPAD_BUTTON_EAST, &sml::Buttons::run},
    {SDL_GAMEPAD_BUTTON_START, &sml::Buttons::start},
    {SDL_GAMEPAD_BUTTON_BACK, &sml::Buttons::select},
}};

void pump(GubsyRuntime& runtime) {
    SDL_Event event;
    while (SDL_PollEvent(&event))
        gubsy_process_sdl_event(runtime, event);
    gubsy_update_device_state(runtime);
}

void clear_gamepads(GubsyRuntime& runtime) {
    const auto devices = gubsy_get_lobby_state(runtime).local_players[0].devices;
    for (const GubsyLobbyDeviceAssignment device : devices) {
        if (device.type == InputSourceType::Gamepad)
            gubsy_toggle_lobby_player_device(runtime, 0, device);
    }
}

// This owns only the SDL/Gubsy input resources needed to prove that scenario
// schedules survive the real controller binding path before reaching GameState.
class ControllerInput {
  public:
    ~ControllerInput() {
        if (joystick_ != nullptr)
            SDL_CloseJoystick(joystick_);
        if (id_ != 0)
            (void)SDL_DetachVirtualJoystick(id_);
        if (runtime_ready_)
            cleanup_gubsy_runtime(runtime_);
        if (sdl_ready_)
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS);
    }

    ControllerInput(const ControllerInput&) = delete;
    ControllerInput& operator=(const ControllerInput&) = delete;

    ControllerInput() = default;

    bool initialize(const std::filesystem::path& data_root, std::string& error) {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) {
            error = SDL_GetError();
            return false;
        }
        sdl_ready_ = true;

        GubsyAppConfig config;
        config.enable_mods = false;
        config.project_root = std::filesystem::current_path().string();
        config.data_root = data_root.string();
        if (!init_gubsy_runtime(runtime_, config)) {
            error = "could not initialize Gubsy controller runtime";
            return false;
        }
        runtime_ready_ = true;
        if (!sml::register_controls(runtime_, 0)) {
            error = "could not register controller bindings";
            return false;
        }
        clear_gamepads(runtime_);

        SDL_VirtualJoystickDesc description{};
        SDL_INIT_INTERFACE(&description);
        description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        description.naxes = SDL_GAMEPAD_AXIS_COUNT;
        description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        description.name = "SML Modern scenario controller";
        id_ = SDL_AttachVirtualJoystick(&description);
        if (id_ == 0) {
            error = SDL_GetError();
            return false;
        }
        joystick_ = SDL_OpenJoystick(id_);
        if (joystick_ == nullptr) {
            error = SDL_GetError();
            return false;
        }
        if (!SDL_SetJoystickVirtualAxis(joystick_, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_MIN_SINT16) ||
            !SDL_SetJoystickVirtualAxis(joystick_, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                        SDL_MIN_SINT16)) {
            error = SDL_GetError();
            return false;
        }
        SDL_UpdateJoysticks();
        pump(runtime_);
        sml::assign_unclaimed_gamepads(runtime_);
        const auto devices = gubsy_get_lobby_state(runtime_).local_players[0].devices;
        for (const GubsyLobbyDeviceAssignment device : devices) {
            if (device.type == InputSourceType::Gamepad &&
                device.device_id != static_cast<int>(id_))
                gubsy_toggle_lobby_player_device(runtime_, 0, device);
        }
        return true;
    }

    bool sample(const sml::Buttons& requested, sml::Buttons& observed, std::string& error) {
        for (const ButtonBinding& binding : bindings) {
            if (!SDL_SetJoystickVirtualButton(joystick_, binding.button,
                                              requested.*(binding.held))) {
                error = SDL_GetError();
                return false;
            }
        }
        SDL_UpdateJoysticks();
        pump(runtime_);
        observed = sml::read_buttons(runtime_);
        if (observed != requested) {
            error = "virtual controller bindings changed the scheduled Game Boy buttons";
            return false;
        }
        return true;
    }

  private:
    GubsyRuntime runtime_;
    SDL_JoystickID id_{};
    SDL_Joystick* joystick_{};
    bool runtime_ready_{};
    bool sdl_ready_{};
};

} // namespace

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) {
        std::fprintf(stderr, "usage: %s ROM INPUT.csv FRAMES OUTPUT.jsonl [SETUP.json]\n",
                     argc > 0 ? argv[0] : "sml-modern-controller-scenario-trace");
        return 2;
    }
    std::uint64_t frames{};
    try {
        frames = std::stoull(argv[3]);
    } catch (const std::exception&) {
        std::fprintf(stderr, "FRAMES must be a positive integer\n");
        return 2;
    }
    if (frames == 0) {
        std::fprintf(stderr, "FRAMES must be a positive integer\n");
        return 2;
    }

    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::vector<sml::scenario::InputEvent> events;
    sml::scenario::Setup setup;
    std::string error;
    const bool has_setup = argc == 6;
    if (!sml::content::load_rom(argv[1], rom, error) ||
        !sml::content::extract_catalog(rom, catalog, error) ||
        !sml::scenario::load_inputs(argv[2], events, error) ||
        (has_setup && !sml::scenario::load_setup(argv[5], setup, error))) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }

    const std::filesystem::path output_path = argv[4];
    ControllerInput controller;
    if (!controller.initialize(output_path.parent_path() / "controller-data", error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    sml::GameState game;
    sml::start_game(game, sml::content::make_game_resources(catalog),
                    sml::scenario::scenario_rules());
    sml::scenario::configure_scenario_camera(game);
    sml::audio::Director audio;
    sml::audio::attach_director(audio, catalog.audio);
    std::ofstream output(output_path);
    if (!output) {
        std::fprintf(stderr, "could not create controller trace output\n");
        return 1;
    }

    std::size_t next_event{};
    sml::scenario::ObservationMemory observation_memory;
    sml::Buttons requested;
    sml::Buttons held;
    sml::Buttons previous;
    bool setup_applied = false;
    for (std::uint64_t tick = 0; tick < frames; ++tick) {
        while (next_event < events.size() && events[next_event].tick <= tick)
            requested = events[next_event++].buttons;
        if (!controller.sample(requested, held, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        if (has_setup && !setup_applied && tick == setup.apply_tick) {
            if (!sml::scenario::apply_setup(setup, game, audio, error)) {
                std::fprintf(stderr, "%s\n", error.c_str());
                return 1;
            }
            setup_applied = true;
        }
        const sml::StepInput input{.held = held, .pressed = sml::newly_pressed(held, previous)};
        sml::step_game(game, input);
        sml::audio::direct_audio(audio, game);
        sml::audio::advance_director(audio, game.frame_cadence);
        output << sml::scenario::observation_json(game, audio, tick + 1, input, observation_memory)
               << '\n';
        previous = held;
    }
    if (has_setup && !setup_applied) {
        std::fprintf(stderr, "modern setup apply_tick is outside the trace\n");
        return 1;
    }
    return output ? 0 : 1;
}
