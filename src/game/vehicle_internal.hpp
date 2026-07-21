#pragma once

#include "game/state.hpp"

#include <cstdint>
#include <optional>

namespace sml::vehicle_detail {

inline constexpr int vehicle_top = 48;
inline constexpr int vehicle_bottom = 148;
inline constexpr int vehicle_left = 16;
inline constexpr int vehicle_right = 160;
inline constexpr int projectile_end = 169;

enum class ProbeResult { passable, collected_coin, blocked, complete };

int stream_x(const GameState& game);
int player_screen_x(const GameState& game);
bool expanded_vehicle_arena(const GameState& game);
int visible_stage_left(const GameState& game);
int visible_stage_right(const GameState& game);
int projectile_right_bound(const GameState& game);
std::optional<TilePosition> tile_position(const GameState& game, int x, int y);
void advance_autoscroll(GameState& game, bool& completion_due);
void move_vehicle(GameState& game, const StepInput& input, bool& completion_due);
void step_projectiles(GameState& game);
void fire_projectile(GameState& game, const StepInput& input);

} // namespace sml::vehicle_detail
