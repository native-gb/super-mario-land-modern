#include "game/items_internal.hpp"

#include "game/state.hpp"

#include <array>

namespace sml::item_detail {
namespace {

constexpr std::uint8_t fragment_apex_marker = 127;

constexpr std::array<std::uint8_t, 27> fragment_curve{{
    4, 4, 3, 3, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 1, 1, 1, 1, 1,
    1, 1, 0, 1, 0, 1, 0, 0, fragment_apex_marker,
}};

void step_block_fragments(GameState& game) {
    for (BlockFragment& fragment : game.item_effects.block_fragments) {
        if (!fragment.active)
            continue;
        if (fragment.phase == BlockFragmentPhase::finished) {
            fragment.active = false;
            fragment.phase = BlockFragmentPhase::rising;
            fragment.trajectory_step = 0;
            fragment.position.x = -1;
            continue;
        }
        fragment.position.x += fragment.moving_left ? -1 : 1;
        if (fragment.trajectory_step >= fragment_curve.size()) {
            fragment.active = false;
            continue;
        }
        if (fragment.phase == BlockFragmentPhase::rising) {
            if (fragment_curve[fragment.trajectory_step] == fragment_apex_marker) {
                fragment.phase = BlockFragmentPhase::falling;
                --fragment.trajectory_step;
                fragment.position.y += fragment_curve[fragment.trajectory_step];
                --fragment.trajectory_step;
            } else {
                fragment.position.y -= fragment_curve[fragment.trajectory_step];
                ++fragment.trajectory_step;
            }
            continue;
        }
        fragment.position.y += fragment_curve[fragment.trajectory_step];
        if (fragment.trajectory_step == 0)
            fragment.phase = BlockFragmentPhase::finished;
        else
            --fragment.trajectory_step;
    }
}

void tick_block_bounce_before_player(GameState& game) {
    if (game.pending_block_break) {
        const TilePosition pending = *game.pending_block_break;
        (void)replace_terrain(game.world, pending.column, pending.row, TerrainReplacement::blank);
        game.pending_block_break.reset();
    }

    BlockBounce& bounce = game.block_bounce;
    if (!bounce.active)
        return;
    if (bounce.finishing) {
        (void)replace_terrain(game.world, bounce.tile.column, bounce.tile.row, bounce.restore);
        if (bounce.coin_award)
            add_coin(game);
        bounce = {};
        return;
    }
    ++bounce.age;
    if (bounce.age == 1) {
        (void)replace_terrain(game.world, bounce.tile.column, bounce.tile.row,
                              TerrainReplacement::blank);
    }
}

void tick_block_bounce_after_player(GameState& game) {
    BlockBounce& bounce = game.block_bounce;
    if (!bounce.active || bounce.finishing)
        return;
    if (game.player.grounded || game.player.position.y > bounce.player_start_y) {
        bounce.finishing = true;
        return;
    }
    if (game.player.position.y <= bounce.player_start_y - 4)
        game.player.jump = JumpPhase::falling;
}

} // namespace

void begin_block_break(GameState& game, TilePosition position, Vec2i anchor) {
    game.pending_block_break = position;
    spawn_block_fragments(game, anchor);
}

void begin_block_bounce(GameState& game, TilePosition position, TerrainReplacement restore,
                        bool coin_award) {
    game.block_bounce = {
        .active = true,
        .finishing = false,
        .tile = position,
        .age = 0,
        .player_start_y = game.player.position.y,
        .restore = restore,
        .coin_award = coin_award,
    };
}

} // namespace sml::item_detail

namespace sml {

void spawn_block_fragments(GameState& game, Vec2i anchor) {
    for (std::size_t index = 0; index < game.item_effects.block_fragments.size(); ++index) {
        const bool moving_left = (index & 1U) != 0;
        game.item_effects.block_fragments[index] = {
            .active = true,
            .phase = BlockFragmentPhase::rising,
            .trajectory_step = static_cast<std::uint8_t>(index < 2 ? 7 : 11),
            .position = {anchor.x - (moving_left ? 4 : 0), anchor.y},
            .moving_left = moving_left,
        };
    }
}

void reset_item_state(GameState& game) {
    game.block_bounce = {};
    game.item_effects = {};
    game.item_effects.block_fragments[1].moving_left = true;
    game.item_effects.block_fragments[3].moving_left = true;
    game.pending_block_break.reset();
    game.pending_coin_award = 0;
    game.pending_life_award = 0;
    game.multi_coin_timer = 0;

    const Vec2i speed = game.power_up.speed;
    const bool moving_right = game.power_up.moving_right;
    const bool moving_down = game.power_up.moving_down;
    const PowerUpFrame frame = game.power_up.frame;
    game.power_up = {};
    game.power_up.speed = speed;
    game.power_up.moving_right = moving_right;
    game.power_up.moving_down = moving_down;
    game.power_up.frame = frame;
    clear_superballs(game);
}

void step_pending_item_awards(GameState& game) {
    if (game.pending_coin_award != 0) {
        for (std::uint8_t coin = 0; coin < game.pending_coin_award; ++coin)
            add_coin(game);
        game.pending_coin_award = 0;
    }
    if (game.pending_life_award != 0) {
        add_lives(game, game.pending_life_award);
        game.pending_life_award = 0;
    }
}

void step_item_counters(GameState& game) {
    if (game.multi_coin_timer != 0)
        --game.multi_coin_timer;
}

void step_block_effects_before_player(GameState& game) {
    item_detail::tick_block_bounce_before_player(game);
    item_detail::step_block_fragments(game);
}

void step_block_effects_after_vertical(GameState& game) {
    item_detail::tick_block_bounce_after_player(game);
}

} // namespace sml
