#pragma once

#include "game/world.hpp"

#include <cstdint>

namespace sml {

struct GameState;

struct PowerUp {
    bool active{};
    std::uint8_t content{};
    std::uint8_t actor{0xFF};
    std::uint8_t age{};
    std::uint8_t speed{};
    std::uint8_t orientation{};
    std::uint8_t sprite{};
    std::uint8_t flags{};
    std::uint8_t script{};
    std::uint8_t duration{};
    std::uint8_t subcounter{};
    int world_x{};
    int y{};
};

void spawn_power_up(GameState& game, const BlockState& block);
void step_power_up_counter(GameState& game);
void collect_player_power_up(GameState& game);
void step_power_up_actor(GameState& game);
void step_player_power_transition(GameState& game);
void step_player_invincibility(GameState& game);
void step_power_up_after_actors(GameState& game);

} // namespace sml
