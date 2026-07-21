#pragma once

#include "game/items.hpp"

namespace sml::item_detail {

void begin_block_break(GameState& game, TilePosition position, Vec2i anchor);
void begin_block_bounce(GameState& game, TilePosition position, TerrainReplacement restore,
                        bool coin_award);

} // namespace sml::item_detail
