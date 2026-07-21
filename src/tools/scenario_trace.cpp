#include "tools/scenario_trace.hpp"

#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/rom.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) {
        std::fprintf(stderr, "usage: %s ROM INPUT.csv FRAMES OUTPUT.jsonl [SETUP.json]\n",
                     argc > 0 ? argv[0] : "sml-modern-scenario-trace");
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

    sml::GameState game;
    sml::start_game(game, sml::content::make_game_resources(catalog),
                    sml::scenario::scenario_rules());
    sml::scenario::configure_scenario_camera(game);
    sml::audio::Director audio;
    sml::audio::attach_director(audio, catalog.audio);
    std::ofstream output(argv[4]);
    if (!output) {
        std::fprintf(stderr, "could not create modern trace output\n");
        return 1;
    }

    std::size_t next_event{};
    sml::scenario::ObservationMemory observation_memory;
    sml::Buttons held;
    sml::Buttons previous;
    bool setup_applied = false;
    for (std::uint64_t tick = 0; tick < frames; ++tick) {
        while (next_event < events.size() && events[next_event].tick <= tick)
            held = events[next_event++].buttons;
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
