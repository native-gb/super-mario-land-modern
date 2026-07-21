#pragma once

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

void begin_player_death(GameState& game, DeathCause cause);
void step_death(GameState& game);

} // namespace sml
