#pragma once

#include "game/ending.hpp"

namespace sml {

struct GameState;

namespace ending_detail {

// Ending choreography uses the cartridge's wrapping 8-bit scene coordinate,
// while gameplay remains in unrestricted world coordinates.
constexpr int wrap_scene_coordinate(int value) {
    return value & 255;
}

bool timer_elapsed(std::uint16_t& timer);
void set_stage(GameState& game, EndingStage stage, std::uint16_t timer = 0);
bool reveal_message(GameState& game, std::size_t character_count);
void walk_player_right(GameState& game);
void step_final_ending(GameState& game, const StepInput& input);

} // namespace ending_detail
} // namespace sml
