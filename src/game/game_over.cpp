#include "game/game_over.hpp"

#include "game/state.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr int game_over_window_start_y = 143;
constexpr int game_over_window_target_y = 64;
constexpr std::uint16_t game_over_hold_ticks = 256;

} // namespace

void begin_game_over(GameState& game) {
    game.session.continue_level = game.session.level;
    const unsigned earned = game.session.score / 100'000U;
    game.session.continues = static_cast<std::uint8_t>(
        std::min<unsigned>(9U, static_cast<unsigned>(game.session.continues) + earned));
    game.game_over = {
        .window_y = game_over_window_start_y,
        .hold_timer = game_over_hold_ticks,
        .timer_expired = false,
        .music_pending = !game.death_music_started,
        .music_ticks = static_cast<std::uint16_t>(game.death_music_started ? 314 : 0),
    };
    game.phase = GamePhase::game_over;
    game.events.items.push_back({EventType::game_over});
}

void step_game_over(GameState& game) {
    if (game.game_over.music_ticks != 0)
        --game.game_over.music_ticks;
    if (game.game_over.music_pending) {
        game.game_over.music_pending = false;
        game.game_over.music_ticks = 313;
    }
    if (game.game_over.timer_expired) {
        game.game_over = {};
        prepare_title_after_game_over(game);
        return;
    }
    if (game.game_over.window_y > game_over_window_target_y) {
        --game.game_over.window_y;
        return;
    }
    if (game.game_over.hold_timer != 0)
        --game.game_over.hold_timer;
    if (game.game_over.hold_timer == 0)
        game.game_over.timer_expired = true;
}

} // namespace sml
