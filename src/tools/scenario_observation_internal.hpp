#pragma once

#include "tools/scenario_trace.hpp"

#include <nlohmann/json.hpp>

namespace sml::scenario::observation_detail {

using Json = nlohmann::json;

const char* phase_name(GamePhase phase);
const char* completion_name(CompletionStage stage);
const char* death_name(const GameState& game);
const char* timer_name(TimerWarning warning);
const char* pipe_name(PipeTransition transition);
const char* vehicle_name(VehicleMode mode);
const char* bonus_name(BonusStage stage);
const char* ending_name(EndingStage stage);

std::uint8_t button_bits(const Buttons& buttons);
std::uint8_t player_power_state(const Player& player);
std::uint8_t direction_value(DirectionState direction);

int observed_camera(const GameState& game);
int observed_player_screen_x(const GameState& game);
int observed_scroll(const GameState& game, int camera);

Json enemy_slots(const GameState& game);
Json actor_observation(const GameState& game, ObservationMemory& memory);
std::uint8_t last_event_value(const GameState& game, EventType type);

} // namespace sml::scenario::observation_detail
