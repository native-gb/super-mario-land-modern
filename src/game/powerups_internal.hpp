#pragma once

#include "game/actor_kind.hpp"

#include <cstdint>

namespace sml {

struct GameState;

namespace powerup_detail {

inline constexpr ActorKind mushroom_emerging = ActorKind::mushroom_emerging;
inline constexpr ActorKind mushroom = ActorKind::mushroom;
inline constexpr ActorKind heart_emerging = ActorKind::heart_emerging;
inline constexpr ActorKind heart = ActorKind::heart;
inline constexpr ActorKind star_emerging = ActorKind::star_emerging;
inline constexpr ActorKind flower_growing = ActorKind::flower_growing;
inline constexpr ActorKind flower = ActorKind::flower;
inline constexpr ActorKind star = ActorKind::star;
inline constexpr std::uint16_t invincibility_song_ticks = 957;

void tick_power_up(GameState& game);
void collect_power_up(GameState& game);
void retire_original_power_up(GameState& game);
void tick_player_power_transition(GameState& game);
void tick_player_invincibility(GameState& game);

} // namespace powerup_detail
} // namespace sml
