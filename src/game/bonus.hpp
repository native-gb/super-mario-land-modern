#pragma once

#include "game/bonus_prize.hpp"
#include "game/input.hpp"

#include <array>
#include <cstdint>

namespace sml {

struct GameState;

enum class BonusStage : std::uint8_t {
    none,
    setup,
    draw,
    player_setup,
    waiting,
    ladder,
    walking,
    descending,
    ascending,
    award,
    exit,
};

enum class BonusAwardStage : std::uint8_t { none, lives, flower, hold };

struct BonusState {
    BonusStage stage{BonusStage::none};
    std::array<BonusPrize, 4> prizes{};
    std::uint8_t prize_rotation{};
    std::uint8_t start_floor{};
    bool setup_override{};
    int player_x{};
    int player_y{};
    std::uint8_t player_floor{};
    std::uint8_t ladder_status{};
    std::uint8_t selected_ladder{};
    std::uint8_t frame_counter{};
    BonusPrize selected_prize{BonusPrize::none};
    BonusAwardStage award_stage{BonusAwardStage::none};
    std::uint8_t lives_remaining{};
    std::uint8_t flower_animation_step{};
    std::uint8_t end_timer{64};
    std::uint8_t animation_timer{64};
    std::uint8_t life_animation_stage{};
    std::uint8_t life_animation_step{};
    int life_icon_y{56};
    bool life_icon_visible{};
};

void begin_bonus(GameState& game);
void step_bonus(GameState& game, const StepInput& input);

} // namespace sml
