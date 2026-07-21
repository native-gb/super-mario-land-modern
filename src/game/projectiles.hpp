#pragma once

#include "game/input.hpp"
#include "game/world.hpp"

#include <array>
#include <cstdint>

namespace sml {

struct GameState;

struct Superball {
    bool active{};
    bool moving_right{};
    bool moving_up{};
    std::uint8_t ttl{};
    Vec2i position;
};

struct ProjectileState {
    std::array<Superball, 2> superballs{};
};

void clear_superballs(GameState& game);
void step_superballs(GameState& game, const StepInput& input);

} // namespace sml
