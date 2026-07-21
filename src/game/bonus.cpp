#include "game/bonus.hpp"

#include "game/state.hpp"

#include <array>

namespace sml {
namespace {

constexpr std::array<int, 4> floor_y{{56, 80, 104, 128}};
constexpr std::uint8_t award_hold_ticks = 64;
constexpr std::uint8_t flower_animation_ticks = 24;
constexpr int life_icon_start_y = 56;
constexpr int player_start_x = 16;
constexpr int ladder_x = 84;
constexpr int prize_column_x = 128;

void begin_award(GameState& game) {
    BonusState& bonus = game.bonus;
    const BonusPrize prize = bonus.prizes[bonus.player_floor];
    bonus.selected_prize = prize;
    for (std::size_t floor = 0; floor < bonus.prizes.size(); ++floor) {
        if (floor != bonus.player_floor)
            bonus.prizes[floor] = BonusPrize::blank;
    }
    if (prize == BonusPrize::flower) {
        if (game.player.form == PlayerForm::fire &&
            game.rules.enhancements.duplicate_bonus_flower_reward) {
            // The cartridge's duplicate flower is an empty result. Enhanced
            // play converts it to the same single-life animation as a 1-UP.
            bonus.award_stage = BonusAwardStage::lives;
            bonus.lives_remaining = 1;
        } else {
            bonus.award_stage = game.player.form == PlayerForm::fire ? BonusAwardStage::hold
                                                                     : BonusAwardStage::flower;
        }
    } else {
        bonus.award_stage = BonusAwardStage::lives;
        bonus.lives_remaining = bonus_lives(prize);
    }
    game.events.items.push_back({.type = EventType::bonus_prize_awarded, .bonus_prize = prize});
}

void step_life_award(GameState& game) {
    BonusState& bonus = game.bonus;
    if (bonus.animation_timer != 0)
        --bonus.animation_timer;
    if (bonus.animation_timer != 0)
        return;
    bonus.animation_timer = 4;

    if (bonus.life_animation_stage == 0) {
        bonus.life_icon_y = life_icon_start_y;
        bonus.life_icon_visible = true;
        bonus.life_animation_stage = 1;
        bonus.life_animation_step = 1;
        return;
    }
    if (bonus.life_animation_stage == 1) {
        --bonus.life_icon_y;
        ++bonus.life_animation_step;
        if (bonus.life_animation_step == 6) {
            add_lives(game, 1);
            bonus.life_animation_stage = 2;
            bonus.life_animation_step = 1;
        }
        return;
    }
    if (bonus.life_animation_stage == 2) {
        ++bonus.life_icon_y;
        ++bonus.life_animation_step;
        if (bonus.life_animation_step == 5)
            bonus.life_animation_stage = 3;
        return;
    }

    ++bonus.life_icon_y;
    bonus.life_animation_stage = 0;
    bonus.life_animation_step = 0;
    if (bonus.lives_remaining != 0)
        --bonus.lives_remaining;
    if (bonus.lives_remaining == 0)
        bonus.award_stage = BonusAwardStage::hold;
}

void step_award(GameState& game) {
    BonusState& bonus = game.bonus;
    if (bonus.award_stage == BonusAwardStage::hold) {
        if (bonus.end_timer != 0)
            --bonus.end_timer;
        if (bonus.end_timer == 0)
            bonus.stage = BonusStage::exit;
        return;
    }
    if (bonus.award_stage == BonusAwardStage::flower) {
        if (bonus.animation_timer != 0)
            --bonus.animation_timer;
        if (bonus.animation_timer != 0)
            return;
        bonus.animation_timer = 3;
        ++bonus.flower_animation_step;
        if (bonus.flower_animation_step == flower_animation_ticks) {
            bonus.award_stage = BonusAwardStage::hold;
            game.player.form = PlayerForm::fire;
        }
        return;
    }
    if (bonus.award_stage == BonusAwardStage::lives)
        step_life_award(game);
}

} // namespace

void begin_bonus(GameState& game) {
    const std::uint8_t rotation = game.bonus.prize_rotation;
    const std::uint8_t start_floor = game.bonus.start_floor;
    const bool setup_override = game.bonus.setup_override;
    game.bonus = {
        .stage = BonusStage::setup,
        .prizes = {},
        .prize_rotation = rotation,
        .start_floor = start_floor,
        .setup_override = setup_override,
        .player_x = 0,
        .player_y = 0,
        .player_floor = 0,
        .ladder_status = 0,
        .selected_ladder = 0,
        .frame_counter = 0,
        .selected_prize = BonusPrize::none,
        .award_stage = BonusAwardStage::none,
        .lives_remaining = 0,
        .flower_animation_step = 0,
        .end_timer = award_hold_ticks,
        .animation_timer = award_hold_ticks,
        .life_animation_stage = 0,
        .life_animation_step = 0,
        .life_icon_y = life_icon_start_y,
        .life_icon_visible = false,
    };
}

void step_bonus(GameState& game, const StepInput& input) {
    BonusState& bonus = game.bonus;
    switch (bonus.stage) {
    case BonusStage::none: begin_bonus(game); return;
    case BonusStage::setup:
        // State $12 retains the outgoing view for one frame. State $13 then
        // preserves Mario's screen coordinate while clearing both scrolls.
        game.player.position.x -= static_cast<int>(game.camera.stream_x);
        game.camera.stream_x = 0.0F;
        game.camera.x = 0.0F;
        bonus.stage = BonusStage::draw;
        game.events.items.push_back({EventType::bonus_started});
        return;
    case BonusStage::draw:
        if (!bonus.setup_override)
            bonus.prize_rotation = static_cast<std::uint8_t>(game.frame_cadence & 3U);
        bonus.prizes = game.resources.bonus_prize_rotations[bonus.prize_rotation & 3U];
        bonus.stage = BonusStage::player_setup;
        return;
    case BonusStage::player_setup:
        if (!bonus.setup_override)
            bonus.start_floor = static_cast<std::uint8_t>((game.frame_cadence + 1U) & 3U);
        bonus.setup_override = false;
        bonus.player_floor = bonus.start_floor;
        bonus.player_x = player_start_x;
        bonus.player_y = floor_y[bonus.player_floor];
        bonus.stage = BonusStage::waiting;
        return;
    case BonusStage::waiting:
        if ((bonus.ladder_status & 1U) != 0 && input.held.jump) {
            bonus.selected_ladder = static_cast<std::uint8_t>((bonus.ladder_status - 1U) / 2U);
            bonus.ladder_status = 0;
            bonus.frame_counter = 0;
            bonus.stage = BonusStage::walking;
            return;
        }
        ++bonus.frame_counter;
        if (bonus.frame_counter != 3)
            return;
        bonus.frame_counter = 0;
        if ((bonus.ladder_status & 1U) != 0) {
            bonus.player_floor =
                bonus.player_floor == 3 ? 0 : static_cast<std::uint8_t>(bonus.player_floor + 1U);
            bonus.player_y = floor_y[bonus.player_floor];
        }
        ++bonus.ladder_status;
        if (bonus.ladder_status >= 7)
            bonus.ladder_status = 1;
        bonus.stage = BonusStage::ladder;
        return;
    case BonusStage::ladder: bonus.stage = BonusStage::waiting; return;
    case BonusStage::walking:
        ++bonus.player_x;
        if (bonus.player_x >= prize_column_x) {
            bonus.player_x = prize_column_x;
            bonus.stage = BonusStage::award;
            return;
        }
        if (bonus.player_x != ladder_x)
            return;
        if (bonus.player_floor == bonus.selected_ladder)
            bonus.stage = BonusStage::descending;
        else if (bonus.player_floor == bonus.selected_ladder + 1U)
            bonus.stage = BonusStage::ascending;
        return;
    case BonusStage::descending:
        ++bonus.player_y;
        if (bonus.player_y == floor_y[bonus.player_floor + 1U]) {
            ++bonus.player_floor;
            bonus.stage = BonusStage::walking;
        }
        return;
    case BonusStage::ascending:
        --bonus.player_y;
        if (bonus.player_y == floor_y[bonus.player_floor - 1U]) {
            --bonus.player_floor;
            bonus.stage = BonusStage::walking;
        }
        return;
    case BonusStage::award:
        if (bonus.award_stage == BonusAwardStage::none)
            begin_award(game);
        else
            step_award(game);
        return;
    case BonusStage::exit:
        // The bonus route gets one level-selection dispatch and one loading
        // dispatch, rather than the ordinary four-frame completion delay.
        bonus.stage = BonusStage::none;
        game.completion.stage = CompletionStage::next_level;
        game.completion.timer = 0;
        game.completion.bonus_transition = true;
        game.events.items.push_back({EventType::bonus_completed});
        return;
    }
}

} // namespace sml
