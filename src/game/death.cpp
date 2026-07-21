#include "game/death.hpp"

#include "game/state.hpp"

#include <array>

namespace sml {
namespace {

constexpr std::array<int, 38> death_curve{{
    -2, -2, -2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0, -1, 0,
    0,  -1, 0,  0,  0,  1,  0,  0,  1,  0,  1,  1,  1,  1,  1,  1,  1, 1,  1,
}};
constexpr int death_floor = 180;
constexpr std::uint16_t restart_delay_ticks = 144;
constexpr std::uint16_t time_up_hold_ticks = 160;

} // namespace

void begin_player_death(GameState& game, DeathCause cause) {
    if (game.phase != GamePhase::playing)
        return;

    game.player.form = PlayerForm::small;
    game.player.body = PlayerBody::small;
    game.player.power_transition = PowerTransition::none;
    game.player.power_transition_ticks = 0;
    game.player.invulnerability = 0;
    game.player.invincibility_song_ticks = 0;
    game.player.invincibility_song_active = false;
    game.player.coyote_ticks = 0;
    clear_superballs(game);
    game.player.visible = cause == DeathCause::pit;
    game.death = {
        .cause = cause,
        .stage = cause == DeathCause::pit ? DeathStage::restart_delay : DeathStage::pre_death,
        .curve = 0,
        .sprite_y = game.player.position.y + 22 - (cause == DeathCause::pit ? 6 : 0),
        .timer = static_cast<std::uint16_t>(cause == DeathCause::pit ? restart_delay_ticks : 0),
        .music_ticks = static_cast<std::uint16_t>(
            cause == DeathCause::pit ? (game.death_music_started ? 79 : 78) : 0),
    };
    if (cause != DeathCause::pit)
        game.death_music_started = true;

    game.phase = GamePhase::player_dying;
    game.events.items.push_back({EventType::player_died, {}, static_cast<int>(cause)});
}

void step_death(GameState& game) {
    DeathState& death = game.death;
    if (death.stage == DeathStage::pre_death) {
        death.music_ticks = 78;
        death.stage = DeathStage::falling;
        return;
    }

    if (death.music_ticks != 0)
        --death.music_ticks;
    if (death.stage == DeathStage::falling) {
        const int delta = death.curve < death_curve.size() ? death_curve[death.curve++] : 2;
        death.sprite_y += delta;
        if (death.sprite_y >= death_floor) {
            death.sprite_y = death_floor;
            death.stage = death.cause == DeathCause::time_up ? DeathStage::time_up
                                                             : DeathStage::restart_delay;
            death.timer = death.cause == DeathCause::time_up ? 0 : restart_delay_ticks;
        }
        return;
    }

    if (death.stage == DeathStage::time_up) {
        if (death.timer == 0) {
            death.timer = time_up_hold_ticks;
            return;
        }
        --death.timer;
        if (death.timer == 0)
            death.stage = DeathStage::restart_delay;
        return;
    }

    if (death.stage != DeathStage::restart_delay)
        return;
    if (death.timer != 0)
        --death.timer;
    if (death.timer != 0)
        return;

    if (game.rules.world == WorldPolicy::original_streaming)
        reset_entities(game.entities, game.rules.world, game.world.checkpoint_x);
    game.power_up = {};
    death = {};
    game.level_start = {
        .delay = 2,
        .pending_life_loss = true,
        .from_death = true,
        .timer_start_delay = 0,
    };
    game.phase = GamePhase::level_start;
}

} // namespace sml
