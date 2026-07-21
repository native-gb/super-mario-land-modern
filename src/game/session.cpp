#include "game/session.hpp"

#include "game/state.hpp"

#include <algorithm>

namespace sml {

void add_score(GameState& game, std::uint32_t amount) {
    if (game.title.demo.active)
        return;

    const std::uint32_t before = game.session.score;
    game.session.score = before + std::min(999'999U - before, amount);
    game.session.top_score = std::max(game.session.top_score, game.session.score);
    if (game.session.score != before) {
        game.events.items.push_back(
            {EventType::score_changed, {}, static_cast<int>(game.session.score - before)});
    }
}

void add_lives(GameState& game, unsigned amount) {
    if (game.title.demo.active)
        return;

    const unsigned before = game.session.lives;
    const unsigned after = std::min(99U, before + amount);
    game.session.lives = static_cast<std::uint8_t>(after);
    if (after != before)
        game.events.items.push_back({EventType::life_changed, {}, static_cast<int>(after)});
}

void add_coin(GameState& game) {
    if (game.title.demo.active)
        return;

    add_score(game, 100);
    ++game.session.coins;
    game.events.items.push_back(
        {EventType::coin_collected, {}, static_cast<int>(game.session.coins)});
    if (game.session.coins < 100)
        return;

    game.session.coins = 0;
    add_lives(game, 1);
}

bool lose_life(GameState& game) {
    if (game.title.demo.active || game.rules.infinite_lives)
        return false;
    if (game.session.lives == 0)
        return true;

    --game.session.lives;
    game.events.items.push_back(
        {EventType::life_changed, {}, static_cast<int>(game.session.lives)});
    return false;
}

void step_timer(GameState& game) {
    if (game.phase != GamePhase::playing)
        return;
    if (game.session.timer_start_delay != 0) {
        --game.session.timer_start_delay;
        return;
    }

    if (game.session.timer_divider != 0)
        --game.session.timer_divider;
    if (game.session.timer_divider != 0)
        return;

    game.session.timer_divider = 40;
    if (game.session.time == 0)
        return;

    --game.session.time;
    if (game.session.time == 100)
        game.session.timer_warning = TimerWarning::under_100;
    else if (game.session.time == 50)
        game.session.timer_warning = TimerWarning::under_50;
    else if (game.session.time == 0)
        game.session.timer_warning = TimerWarning::expired;
    else
        return;

    game.events.items.push_back(
        {game.session.time == 0 ? EventType::time_up : EventType::timer_warning,
         {},
         game.session.time});
}

} // namespace sml
