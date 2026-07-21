#pragma once

#include "game/input.hpp"

#include <array>
#include <cstdint>

namespace sml {

struct GameState;

struct Superball {
    bool active{};
    std::uint8_t status{};
    std::uint8_t ttl{};
    int world_x{};
    int y{};
};

struct ProjectileState {
    std::array<Superball, 2> superballs{};
};

void clear_superballs(GameState& game);
void step_superballs(GameState& game, const StepInput& input);

} // namespace sml
