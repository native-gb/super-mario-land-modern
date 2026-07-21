#pragma once

#include "game/input.hpp"

#include <cstdint>

namespace sml {

struct GameState;

enum class CompletionStage : std::uint8_t {
    none,
    gate,
    score_countdown,
    delay,
    next_level,
    bonus,
    ending,
};

struct CompletionState {
    CompletionStage stage{CompletionStage::none};
    std::uint16_t timer{};
    bool bonus_transition{};
};

void begin_level_completion(GameState& game);
bool player_touches_boss_switch(const GameState& game);
void step_completion(GameState& game, const StepInput& input);

} // namespace sml
