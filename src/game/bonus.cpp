#include "game/bonus.hpp"

#include "game/state.hpp"

#include <array>

namespace sml {
namespace {

constexpr std::array<int, 4> floor_y{{0x38, 0x50, 0x68, 0x80}};
constexpr std::uint8_t flower_prize = 0xE5;

void begin_award(GameState& game) {
    BonusState& bonus = game.bonus;
    const std::uint8_t prize = bonus.prizes[bonus.player_floor];
    for (std::size_t floor = 0; floor < bonus.prizes.size(); ++floor) {
        if (floor != bonus.player_floor)
            bonus.prizes[floor] = 0x2C;
    }
    if (prize == flower_prize) {
        if (game.player.form == PlayerForm::fire &&
            game.rules.enhancements.duplicate_bonus_flower_reward) {
            // The cartridge's duplicate flower is an empty result. Enhanced
            // play converts it to the same single-life animation as a 1-UP.
            bonus.prize_state = 2;
        } else {
            bonus.prize_state = game.player.form == PlayerForm::fire ? 1 : 0x10;
        }
    } else {
        bonus.prize_state = static_cast<std::uint8_t>(prize + 1U);
    }
    game.events.items.push_back({EventType::bonus_prize_awarded, {}, static_cast<int>(prize)});
}

void step_life_award(GameState& game) {
    BonusState& bonus = game.bonus;
    if (bonus.animation_timer != 0)
        --bonus.animation_timer;
    if (bonus.animation_timer != 0)
        return;
    bonus.animation_timer = 4;

    if (bonus.life_animation_stage == 0) {
        bonus.life_icon_y = 0x38;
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
    --bonus.prize_state;
}

void step_award(GameState& game) {
    BonusState& bonus = game.bonus;
    if (bonus.prize_state == 1) {
        if (bonus.end_timer != 0)
            --bonus.end_timer;
        if (bonus.end_timer == 0)
            bonus.stage = BonusStage::exit;
        return;
    }
    if (bonus.prize_state >= 0x10) {
        if (bonus.animation_timer != 0)
            --bonus.animation_timer;
        if (bonus.animation_timer != 0)
            return;
        bonus.animation_timer = 3;
        ++bonus.prize_state;
        if (bonus.prize_state == 0x28) {
            bonus.prize_state = 1;
            game.player.form = PlayerForm::fire;
        }
        return;
    }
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
        .prize_state = 0,
        .end_timer = 0x40,
        .animation_timer = 0x40,
        .life_animation_stage = 0,
        .life_animation_step = 0,
        .life_icon_y = 0x38,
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
        bonus.player_x = 0x10;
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
        if (bonus.player_x >= 0x80) {
            bonus.player_x = 0x80;
            bonus.stage = BonusStage::award;
            return;
        }
        if (bonus.player_x != 0x54)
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
        if (bonus.prize_state == 0)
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
