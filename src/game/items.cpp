#include "game/items.hpp"

#include "game/actors.hpp"
#include "game/powerups.hpp"
#include "game/state.hpp"

#include <array>

namespace sml {
namespace {

constexpr std::uint8_t blank_tile = 0x2C;
constexpr std::uint8_t used_block_tile = 0x7F;
constexpr std::uint8_t breakable_block_tile = 0x80;
constexpr std::uint8_t question_block_tile = 0x81;
constexpr std::uint8_t reusable_block_tile = 0x82;
constexpr std::uint8_t multi_coin_content = 0xC0;
constexpr std::uint8_t empty_content = 0xF0;
constexpr std::array<std::uint8_t, 27> fragment_curve{{
    4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0x7F,
}};

void begin_block_break(GameState& game, TilePosition position, Vec2i anchor) {
    game.pending_block_break = TileMutation{position.column, position.row, blank_tile};
    spawn_block_fragments(game, anchor);
}

void step_block_fragments(GameState& game) {
    for (BlockFragment& fragment : game.item_effects.block_fragments) {
        if (!fragment.active)
            continue;
        if (fragment.status == 2 && fragment.curve == 0xFF) {
            fragment.active = false;
            fragment.status = 0;
            fragment.curve = 0;
            fragment.position.x = 0xFF;
            continue;
        }
        fragment.position.x += fragment.moving_left ? -1 : 1;
        if (fragment.curve >= fragment_curve.size()) {
            fragment.active = false;
            continue;
        }
        if (fragment.status == 1) {
            if (fragment_curve[fragment.curve] == 0x7F) {
                fragment.status = 2;
                --fragment.curve;
                fragment.position.y += fragment_curve[fragment.curve];
                --fragment.curve;
            } else {
                fragment.position.y -= fragment_curve[fragment.curve];
                ++fragment.curve;
            }
            continue;
        }
        fragment.position.y += fragment_curve[fragment.curve];
        --fragment.curve;
    }
}

void begin_block_bounce(GameState& game, TilePosition position, std::uint8_t restore_tile,
                        bool coin_award) {
    game.block_bounce = {
        .active = true,
        .finishing = false,
        .tile = {position.column, position.row, blank_tile},
        .age = 0,
        .player_start_y = game.player.position.y,
        .restore_tile = restore_tile,
        .coin_award = coin_award,
    };
}

void tick_block_bounce_before_player(GameState& game) {
    if (game.pending_block_break) {
        const TileMutation pending = *game.pending_block_break;
        (void)set_tile(game.world, pending.column, pending.row, pending.tile);
        game.pending_block_break.reset();
    }
    BlockBounce& bounce = game.block_bounce;
    if (!bounce.active)
        return;
    if (bounce.finishing) {
        (void)set_tile(game.world, bounce.tile.column, bounce.tile.row, bounce.restore_tile);
        if (bounce.coin_award)
            add_coin(game);
        bounce = {};
        return;
    }
    ++bounce.age;
    if (bounce.age == 1)
        (void)set_tile(game.world, bounce.tile.column, bounce.tile.row, blank_tile);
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

void queue_coin(GameState& game, TilePosition position) {
    if (game.pending_coin_award != 0 ||
        tile_at(game.world, position.column, position.row) != 0xF4) {
        return;
    }
    (void)set_tile(game.world, position.column, position.row, blank_tile);
    game.pending_coin_award = 1;
}

void release_block_content(GameState& game, const BlockState& block) {
    if (block.authored.content == empty_content)
        return;
    std::uint8_t actor = block.authored.content;
    if (actor == 0x28 && game.player.form != PlayerForm::small)
        actor = 0x2D;
    game.events.items.push_back({EventType::block_content_released, {}, actor});
    if (actor == 0x07) {
        spawn_block_actor(game, actor,
                          {static_cast<int>(block.authored.column * tile_size),
                           static_cast<int>(block.authored.row * tile_size) + 15});
        return;
    }
    spawn_power_up(game, block);
}

void bump_block(GameState& game, TilePosition position) {
    if (game.block_bounce.active)
        return;
    const std::uint8_t tile = tile_at(game.world, position.column, position.row);
    BlockState* block = block_at(game.world, position.column, position.row);
    if (block != nullptr)
        ++block->hits;
    game.events.items.push_back({EventType::block_hit, {}, tile});
    hit_actors_above_block(game);

    // A question block without live authored contents is the ROM's ordinary
    // one-coin case. Its award occurs when the temporary collision object
    // restores the used tile, not on the initial head contact.
    if (tile == question_block_tile && (block == nullptr || block->consumed)) {
        begin_block_bounce(game, position, used_block_tile, true);
        spawn_score_floaty(
            game, 0xC0,
            {static_cast<int>(position.column * tile_size), game.player.position.y - 10});
        return;
    }

    const bool has_content = block != nullptr && !block->consumed && block->authored.content != 0;
    const bool plain_breakable = (tile == breakable_block_tile && !has_content) ||
                                 (tile == reusable_block_tile &&
                                  (!has_content || block->authored.content != multi_coin_content));
    if (plain_breakable) {
        if (game.player.form != PlayerForm::small) {
            if (block != nullptr)
                block->consumed = true;
            begin_block_break(game, position,
                              {game.player.position.x + 18, game.player.position.y + 9});
            add_score(game, 50);
            game.events.items.push_back({EventType::block_broken});
        } else {
            begin_block_bounce(game, position, reusable_block_tile, false);
        }
        return;
    }
    if (block == nullptr || block->consumed)
        return;

    if (block->authored.content == multi_coin_content) {
        game.pending_coin_award = 1;
        spawn_score_floaty(
            game, 0xC0,
            {static_cast<int>(position.column * tile_size), game.player.position.y - 10});
        if (!block->activated) {
            block->activated = true;
            game.multi_coin_timer = 0xFE;
        }
        const bool reusable = game.multi_coin_timer != 0;
        begin_block_bounce(game, position, reusable ? reusable_block_tile : used_block_tile, false);
        if (!reusable)
            block->consumed = true;
        return;
    }

    block->consumed = true;
    release_block_content(game, *block);
    begin_block_bounce(game, position, used_block_tile, false);
}

} // namespace

void spawn_block_fragments(GameState& game, Vec2i anchor) {
    for (std::size_t index = 0; index < game.item_effects.block_fragments.size(); ++index) {
        const bool moving_left = (index & 1U) != 0;
        game.item_effects.block_fragments[index] = {
            .active = true,
            .status = 1,
            .curve = static_cast<std::uint8_t>(index < 2 ? 7 : 11),
            // Transient simulation positions stay in world space. The
            // renderer applies the selected camera for blocks and actors.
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
    const std::uint8_t speed = game.power_up.speed;
    const std::uint8_t orientation = game.power_up.orientation;
    const std::uint8_t sprite = game.power_up.sprite;
    game.power_up = {};
    game.power_up.speed = speed;
    game.power_up.orientation = orientation;
    game.power_up.sprite = sprite;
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
    tick_block_bounce_before_player(game);
    step_block_fragments(game);
}

void step_block_effects_after_vertical(GameState& game) {
    tick_block_bounce_after_player(game);
}

void apply_player_head_block(GameState& game, const PlayerContacts& contacts) {
    if (!contacts.head_block)
        return;
    bump_block(game, *contacts.head_block);
    if (!game.block_bounce.active)
        game.player.jump = JumpPhase::falling;
}

void apply_player_coin_contacts(GameState& game, const PlayerContacts& contacts) {
    for (std::size_t index = 0; index < contacts.coin_count; ++index)
        queue_coin(game, contacts.coins[index]);
}

void break_block_with_projectile(GameState& game, TilePosition position, Vec2i projectile_anchor) {
    const std::uint8_t tile = tile_at(game.world, position.column, position.row);
    if (tile != breakable_block_tile && tile != reusable_block_tile)
        return;

    BlockState* block = block_at(game.world, position.column, position.row);
    if (tile == breakable_block_tile && block != nullptr && !block->consumed) {
        block->consumed = true;
        release_block_content(game, *block);
    }
    begin_block_break(game, position, projectile_anchor);
    add_score(game, 50);
    game.events.items.push_back({EventType::block_broken});
}

} // namespace sml
