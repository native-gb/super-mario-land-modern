#pragma once

#include <cstdint>

namespace sml {

struct GameState;

struct GameOverState {
    int window_y{};
    std::uint16_t hold_timer{};
    bool timer_expired{};
    bool music_pending{};
    std::uint16_t music_ticks{};
};

void begin_game_over(GameState& game);
void step_game_over(GameState& game);

} // namespace sml
