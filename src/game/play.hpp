#pragma once

#include "game/input.hpp"

namespace sml {

struct GameState;

void step_playing(GameState& game, const StepInput& input);

} // namespace sml
