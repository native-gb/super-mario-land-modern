#pragma once

#include <cstdint>

namespace sml {

struct GameState;

struct LevelStartState {
    std::uint8_t delay{};
    bool pending_life_loss{};
    bool from_death{};
    std::uint8_t timer_start_delay{12};
};

void step_level_start(GameState& game);

} // namespace sml
