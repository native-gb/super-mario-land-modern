#pragma once

#include <cstdint>

namespace sml {

struct GameState;

enum class TimerWarning : std::uint8_t { none, under_100, under_50, expired, timeout };

struct Session {
    // Campaign progress.
    std::uint8_t level{};
    std::uint8_t lives{2};
    std::uint8_t coins{};
    std::uint8_t wins{};
    std::uint8_t continues{};
    std::uint8_t continue_level{};
    bool expert_mode{};

    // Score and level clock.
    std::uint32_t score{};
    std::uint32_t top_score{};
    int time{400};
    std::uint8_t timer_divider{40};
    std::uint8_t timer_start_delay{12};
    TimerWarning timer_warning{TimerWarning::none};
};

void add_score(GameState& game, std::uint32_t amount);
void add_lives(GameState& game, unsigned amount);
void add_coin(GameState& game);
bool lose_life(GameState& game);
void step_timer(GameState& game);

} // namespace sml
