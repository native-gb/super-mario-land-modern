#pragma once

#include "audio/director.hpp"

namespace sml::audio::director_detail {

inline constexpr double game_steps_per_second = 59.7275;

void choose_music(Director& director, std::uint8_t music);
std::uint8_t restored_level_music(const GameState& game);
void request(Director& director, EffectKind kind, std::uint8_t id = 0);
void route_music_event(Director& director, const GameState& game, const GameEvent& event);
void route_ending_music(Director& director, EndingStage stage);
double driver_rate(const GameState& game);

} // namespace sml::audio::director_detail
