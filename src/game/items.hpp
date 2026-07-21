#pragma once

#include "game/player.hpp"

#include <array>
#include <cstdint>

namespace sml {

struct GameState;

struct BlockBounce {
    bool active{};
    bool finishing{};
    TileMutation tile;
    std::uint8_t age{};
    int player_start_y{};
    std::uint8_t restore_tile{0x7F};
    bool coin_award{};
};

struct BlockFragment {
    bool active{};
    std::uint8_t status{};
    std::uint8_t curve{};
    Vec2i position;
    bool moving_left{};
};

struct ItemEffects {
    std::array<BlockFragment, 4> block_fragments{};
};

void reset_item_state(GameState& game);
void spawn_block_fragments(GameState& game, Vec2i anchor);
void step_pending_item_awards(GameState& game);
void step_item_counters(GameState& game);
void step_block_effects_before_player(GameState& game);
void step_block_effects_after_vertical(GameState& game);
void apply_player_head_block(GameState& game, const PlayerContacts& contacts);
void apply_player_coin_contacts(GameState& game, const PlayerContacts& contacts);
void break_block_with_projectile(GameState& game, TilePosition position, Vec2i projectile_anchor);

} // namespace sml
