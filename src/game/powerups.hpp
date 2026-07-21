#pragma once

#include "game/actor_kind.hpp"
#include "game/resources.hpp"
#include "game/world.hpp"

#include <cstdint>

namespace sml {

struct GameState;

enum class PowerUpFrame : std::uint8_t {
    none,
    mushroom,
    heart,
    star,
    flower_one,
    flower_two,
};

struct PowerUp {
    bool active{};
    ActorKind source{ActorKind::mushroom_emerging};
    ActorKind kind{ActorKind::mushroom_emerging};
    std::uint8_t age{};
    Vec2i speed;
    bool moving_right{};
    bool moving_down{};
    PowerUpFrame frame{PowerUpFrame::none};
    ActorMovementRules movement;
    std::uint8_t command_offset{};
    std::uint8_t duration{};
    std::uint8_t motion_phase{};
    std::uint8_t motion_interval{};
    Vec2i position;
};

void spawn_power_up(GameState& game, const BlockState& block);
void step_power_up_counter(GameState& game);
void collect_player_power_up(GameState& game);
void step_power_up_actor(GameState& game);
void step_player_power_transition(GameState& game);
void step_player_invincibility(GameState& game);
void step_power_up_after_actors(GameState& game);

} // namespace sml
