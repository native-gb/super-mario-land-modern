#pragma once

#include "game/input.hpp"

#include <cstddef>
#include <cstdint>

namespace sml {

struct GameState;

struct DemoPlayback {
    bool active{};
    std::uint8_t selection{2};
    std::uint8_t timer{};
    std::uint8_t timer_divider{15};
    std::size_t input_index{};
    std::uint8_t input_timer{};
    Buttons held;
    bool expert_before{};
};

struct TitleState {
    std::uint8_t selected_level{};
    std::uint8_t attract_timer{};
    std::uint8_t attract_divider{16};
    std::uint8_t setup_delay{};
    bool continue_selected{};
    DemoPlayback demo;
};

void prepare_title(GameState& game);
void prepare_title_after_game_over(GameState& game);
void step_title(GameState& game, const StepInput& input);
bool dispatch_demo_input(GameState& game, const StepInput& host_input, StepInput& dispatched);

} // namespace sml
