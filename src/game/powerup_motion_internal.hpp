#pragma once

#include "game/powerups.hpp"
#include "game/powerups_internal.hpp"

namespace sml::powerup_detail {

bool item_solid_at(const GameState& game, int x, int y);
void set_motion(PowerUp& item, Vec2i speed, std::uint8_t phase, std::uint8_t interval);
void set_cadence(PowerUp& item, std::uint8_t phase, std::uint8_t interval);
void tick_star(GameState& game);
void tick_flower(GameState& game);
void tick_walking_item(GameState& game);
void tick_emerging_item(GameState& game);

} // namespace sml::powerup_detail
