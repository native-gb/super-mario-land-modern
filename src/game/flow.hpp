#pragma once

#include "game/input.hpp"

#include <cstddef>
#include <cstdint>

namespace sml {

struct GameState;

enum class DeathCause : std::uint8_t { contact, hazard, pit, time_up };
enum class DeathStage : std::uint8_t { none, pre_death, falling, time_up, restart_delay };

struct DeathState {
    DeathCause cause{DeathCause::contact};
    DeathStage stage{DeathStage::none};
    std::size_t curve{};
    int sprite_y{};
    std::uint16_t timer{};
    std::uint16_t music_ticks{};
};

enum class CompletionStage : std::uint8_t {
    none,
    gate,
    score_countdown,
    delay,
    next_level,
    bonus,
    ending,
};

struct CompletionState {
    CompletionStage stage{CompletionStage::none};
    std::uint16_t timer{};
    bool bonus_transition{};
};

struct GameOverState {
    int window_y{};
    std::uint16_t hold_timer{};
    bool timer_expired{};
    bool music_pending{};
    std::uint16_t music_ticks{};
};

void begin_player_death(GameState& game, DeathCause cause);
void begin_level_completion(GameState& game);
bool player_touches_boss_switch(const GameState& game);
void resolve_terrain_flow(GameState& game, const StepInput& input, bool pit_death_due,
                          int pit_sprite_y, bool boss_switch_due);
void step_level_start(GameState& game);
void step_death(GameState& game);
void step_completion(GameState& game, const StepInput& input);
void begin_game_over(GameState& game);
void step_game_over(GameState& game);

} // namespace sml
