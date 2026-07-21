#include "game/items.hpp"

#include "game/actors.hpp"
#include "game/items_internal.hpp"
#include "game/powerups.hpp"
#include "game/state.hpp"

namespace sml {
namespace {

constexpr std::uint8_t multi_coin_window_ticks = 254;

void queue_coin(GameState& game, TilePosition position) {
    if (game.pending_coin_award != 0 ||
        terrain_at(game.world, position.column, position.row) != TerrainRole::coin) {
        return;
    }
    (void)replace_terrain(game.world, position.column, position.row, TerrainReplacement::blank);
    game.pending_coin_award = 1;
}

void release_block_content(GameState& game, const BlockState& block) {
    if (block.authored.content.kind != BlockContentKind::actor)
        return;

    ActorKind actor = block.authored.content.actor;
    if (actor == ActorKind::mushroom_emerging && game.player.form != PlayerForm::small)
        actor = ActorKind::flower_growing;
    game.events.items.push_back(actor_event(EventType::block_content_released, {}, actor));

    if (actor == ActorKind::platform_source) {
        spawn_block_actor(game, actor,
                          {static_cast<int>(block.authored.column * tile_size),
                           static_cast<int>(block.authored.row * tile_size) + 15});
        return;
    }
    spawn_power_up(game, block);
}

void break_plain_block(GameState& game, TilePosition position, BlockState* block) {
    if (game.player.form != PlayerForm::small) {
        if (block != nullptr)
            block->consumed = true;
        item_detail::begin_block_break(game, position,
                                       {game.player.position.x + 18, game.player.position.y + 9});
        add_score(game, 50);
        game.events.items.push_back({EventType::block_broken});
        return;
    }
    item_detail::begin_block_bounce(game, position, TerrainReplacement::reusable_block, false);
}

void bump_block(GameState& game, TilePosition position) {
    if (game.block_bounce.active)
        return;

    const TerrainRole terrain = terrain_at(game.world, position.column, position.row);
    BlockState* block = block_at(game.world, position.column, position.row);
    if (block != nullptr)
        ++block->hits;
    game.events.items.push_back({EventType::block_hit});
    hit_actors_above_block(game);

    // A question block without live authored contents is the ordinary
    // one-coin case. The award occurs when the bounce restores the used tile.
    if (terrain == TerrainRole::question_block && (block == nullptr || block->consumed)) {
        item_detail::begin_block_bounce(game, position, TerrainReplacement::used_block, true);
        spawn_score_floaty(
            game, ScoreKind::coin,
            {static_cast<int>(position.column * tile_size), game.player.position.y - 10});
        return;
    }

    const bool has_content = block != nullptr && !block->consumed &&
                             block->authored.content.kind != BlockContentKind::none;
    const bool plain_breakable =
        (terrain == TerrainRole::breakable_block && !has_content) ||
        (terrain == TerrainRole::reusable_block &&
         (!has_content || block->authored.content.kind != BlockContentKind::multi_coin));
    if (plain_breakable) {
        break_plain_block(game, position, block);
        return;
    }
    if (block == nullptr || block->consumed)
        return;

    if (block->authored.content.kind == BlockContentKind::multi_coin) {
        game.pending_coin_award = 1;
        spawn_score_floaty(
            game, ScoreKind::coin,
            {static_cast<int>(position.column * tile_size), game.player.position.y - 10});
        if (!block->activated) {
            block->activated = true;
            game.multi_coin_timer = multi_coin_window_ticks;
        }
        const bool reusable = game.multi_coin_timer != 0;
        item_detail::begin_block_bounce(
            game, position,
            reusable ? TerrainReplacement::reusable_block : TerrainReplacement::used_block, false);
        if (!reusable)
            block->consumed = true;
        return;
    }

    block->consumed = true;
    release_block_content(game, *block);
    item_detail::begin_block_bounce(game, position, TerrainReplacement::used_block, false);
}

} // namespace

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

void break_block_with_projectile(GameState& game, TilePosition position, Vec2i anchor) {
    const TerrainRole terrain = terrain_at(game.world, position.column, position.row);
    if (terrain != TerrainRole::breakable_block && terrain != TerrainRole::reusable_block)
        return;

    BlockState* block = block_at(game.world, position.column, position.row);
    if (terrain == TerrainRole::breakable_block && block != nullptr && !block->consumed) {
        block->consumed = true;
        release_block_content(game, *block);
    }
    item_detail::begin_block_break(game, position, anchor);
    add_score(game, 50);
    game.events.items.push_back({EventType::block_broken});
}

} // namespace sml
