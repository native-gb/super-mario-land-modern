#include "game/flow.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"
#include "game/title.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace sml {
namespace {

constexpr std::array<int, 38> death_curve{{
    -2, -2, -2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0, -1, 0,
    0,  -1, 0,  0,  0,  1,  0,  0,  1,  0,  1,  1,  1,  1,  1,  1,  1, 1,  1,
}};

bool foot_touches(const GameState& game, std::uint8_t tile) {
    if (game.player.jump == JumpPhase::rising)
        return false;
    const int y = game.player.position.y + 17;
    return tile_at_pixel(game.world, {game.player.position.x + 6, y}) == tile ||
           tile_at_pixel(game.world, {game.player.position.x + 10, y}) == tile;
}

void reset_level_start_pose(GameState& game) {
    const PlayerForm form = game.player.form;
    game.player = {};
    game.player.form = form;
    game.player.position.x = static_cast<int>(game.camera.stream_x) + 34;
    game.player.position.y = 112;
    game.player.animation = form == PlayerForm::small ? 0 : 0x10;
    game.player.animation_counter = 0;
    game.player.grounded = false;
    if (game.vehicle.mode == VehicleMode::marine_pop) {
        game.player.position.y = 112;
        game.player.animation = 0x0A;
    } else if (game.vehicle.mode == VehicleMode::sky_pop) {
        game.player.position.y = 112;
        game.player.animation = 0x0C;
    }
}

void begin_loaded_level(GameState& game) {
    const int checkpoint = game.world.checkpoint_x;
    game.camera.stream_x = static_cast<float>(checkpoint);
    game.camera.x = game.camera.stream_x;
    game.camera.y = 0.0F;
    game.player.position.x = checkpoint + 34;
    center_camera_on_player(game.camera, game.rules, game.player.position, world_width(game.world));
    game.session.time = 400;
    game.session.timer_divider = 40;
    game.session.timer_start_delay = game.level_start.timer_start_delay;
    game.session.timer_warning = TimerWarning::none;
    game.phase = GamePhase::playing;
    game.events.items.push_back({EventType::level_started, {}, game.session.level});
}

void guard_respawn_overlaps(GameState& game) {
    const int player_left = game.player.position.x + 13;
    const int player_right = game.player.position.x + 18;
    const int player_top = game.player.position.y + 22;
    const int player_bottom = game.player.position.y + 28;
    for (std::size_t index = 0; index < game.entities.authored_count; ++index) {
        Entity& entity = game.entities.entities[index];
        if ((entity.dimensions & 0x80U) != 0 ||
            entity.authored_actor >= game.resources.actors.size())
            continue;
        const ActorResource& actor = game.resources.actors[entity.authored_actor];
        if (actor.id != entity.authored_actor || actor.hit_replacements[2] == 0)
            continue;
        const int actor_left = entity.authored_position.x + 8;
        const int actor_right =
            actor_left + std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
        const int actor_height = std::max(8, static_cast<int>(entity.dimensions & 0x0FU) * 8);
        const int actor_top = entity.authored_position.y + 24 - actor_height;
        const int actor_bottom = entity.authored_position.y + 24;
        entity.respawn_guarded = player_right >= actor_left && player_left < actor_right &&
                                 player_bottom >= actor_top && player_top < actor_bottom;
    }
}

void restart_from_checkpoint(GameState& game) {
    const int checkpoint = game.world.checkpoint_x;
    const std::uint8_t level = game.session.level;
    const bool expert = game.session.expert_mode;
    const int old_time = game.session.time;
    const std::uint8_t old_timer_divider = game.session.timer_divider;
    const TimerWarning old_timer_warning = game.session.timer_warning;
    if (!load_level(game, level, expert)) {
        game.phase = GamePhase::game_over;
        game.events.items.push_back({EventType::game_over});
        return;
    }
    game.world.checkpoint_x = checkpoint;
    game.player.position.x = checkpoint + 34;
    game.camera.stream_x = static_cast<float>(checkpoint);
    game.camera.x = game.camera.stream_x;
    game.session.time = old_time;
    game.session.timer_divider = old_timer_divider;
    game.session.timer_start_delay = 0;
    game.session.timer_warning = old_timer_warning;
    reset_entities(game.entities, game.rules.world, checkpoint);
    if (game.rules.world == WorldPolicy::expanded_persistent)
        guard_respawn_overlaps(game);
}

} // namespace

void begin_player_death(GameState& game, DeathCause cause) {
    if (game.phase != GamePhase::playing)
        return;
    game.player.form = PlayerForm::small;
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
        .timer = static_cast<std::uint16_t>(cause == DeathCause::pit ? 0x90 : 0),
        .music_ticks = static_cast<std::uint16_t>(
            cause == DeathCause::pit ? (game.death_music_started ? 79 : 78) : 0),
    };
    if (cause != DeathCause::pit)
        game.death_music_started = true;
    game.phase = GamePhase::player_dying;
    game.events.items.push_back({EventType::player_died, {}, static_cast<int>(cause)});
}

void begin_level_completion(GameState& game) {
    if (game.phase != GamePhase::playing)
        return;

    // Only the stable powered state survives a goal. Growth, shrink, and hurt
    // states collapse to small Mario before the completion dispatcher freezes
    // ordinary player updates.
    if (game.player.power_transition != PowerTransition::none) {
        game.player.form = PlayerForm::small;
        game.player.power_transition = PowerTransition::none;
        game.player.power_transition_ticks = 0;
        game.player.crouched = false;
    }
    game.player.visible = true;
    if ((game.player.animation & 0x0FU) < 0x0AU) {
        game.player.animation = game.player.form == PlayerForm::small
                                    ? 0
                                    : static_cast<std::uint8_t>(game.player.animation & 0xF0U);
    }
    game.completion = {
        .stage = CompletionStage::gate,
        .timer = 0xF0,
    };
    game.phase = GamePhase::level_complete;
    game.events.items.push_back({EventType::level_completed, {}, game.session.level});
}

bool player_touches_boss_switch(const GameState& game) {
    return foot_touches(game, 0xE1);
}

void resolve_terrain_flow(GameState& game, const StepInput& input, bool pit_death_due,
                          int pit_sprite_y, bool boss_switch_due) {
    if (game.phase != GamePhase::playing)
        return;

    const int checkpoint = checkpoint_for(game.world, game.player.position.x);
    if (checkpoint != game.world.checkpoint_x) {
        game.world.checkpoint_x = checkpoint;
        game.events.items.push_back({EventType::checkpoint_changed, {}, checkpoint});
    }

    const bool protected_player = game.player.invulnerability != 0 ||
                                  game.player.power_transition == PowerTransition::shrinking ||
                                  game.player.power_transition == PowerTransition::hurt;
    if (foot_touches(game, 0xED) && !protected_player) {
        if (game.player.form == PlayerForm::small) {
            begin_player_death(game, DeathCause::hazard);
        } else {
            game.player.power_transition = PowerTransition::shrinking;
            game.player.power_transition_ticks = 0x50;
            game.player.crouched = false;
            game.player.animation = static_cast<std::uint8_t>(game.player.animation & 0xF0U);
            clear_superballs(game);
            game.events.items.push_back({EventType::player_damaged});
        }
        return;
    }
    if (boss_switch_due) {
        begin_level_completion(game);
        return;
    }
    if (pit_death_due) {
        begin_player_death(game, DeathCause::pit);
        game.death.sprite_y = pit_sprite_y;
        return;
    }

    if (game.world.location != WorldLocation::overworld || !input.held.right)
        return;
    for (const AuthoredGoal& goal : game.world.goals) {
        if (goal.kind == GoalKind::level_boundary &&
            game.player.position.x + 16 >= goal.position.x) {
            begin_level_completion(game);
            return;
        }
    }
}

void step_level_start(GameState& game) {
    LevelStartState& start = game.level_start;
    if (start.delay == 0) {
        begin_loaded_level(game);
        return;
    }

    if (start.delay == 2) {
        if (start.pending_life_loss) {
            if (lose_life(game)) {
                start = {};
                begin_game_over(game);
                return;
            }

            const float old_stream_x = game.camera.stream_x;
            const float old_camera_x = game.camera.x;
            const float old_camera_y = game.camera.y;
            const LevelStartState scheduled{
                .delay = start.delay,
                .pending_life_loss = false,
                .from_death = true,
                .timer_start_delay = 0,
            };
            restart_from_checkpoint(game);
            game.level_start = scheduled;
            game.phase = GamePhase::level_start;
            game.camera.stream_x = old_stream_x;
            game.camera.x = old_camera_x;
            game.camera.y = old_camera_y;
        }

        // State $02 exposes the old scroll for two observations while Mario
        // is reset to the fixed 34-pixel screen inset. The checkpoint camera
        // becomes active only when ordinary gameplay resumes.
        reset_level_start_pose(game);
    }
    --game.level_start.delay;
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
        if (death.sprite_y >= 0xB4) {
            death.sprite_y = 0xB4;
            death.stage = death.cause == DeathCause::time_up ? DeathStage::time_up
                                                             : DeathStage::restart_delay;
            death.timer = death.cause == DeathCause::time_up ? 0 : 0x90;
        }
        return;
    }
    if (death.stage == DeathStage::time_up) {
        if (death.timer == 0) {
            death.timer = 0xA0;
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

void begin_game_over(GameState& game) {
    game.session.continue_level = game.session.level;
    const unsigned earned = game.session.score / 100'000U;
    game.session.continues = static_cast<std::uint8_t>(
        std::min<unsigned>(9U, static_cast<unsigned>(game.session.continues) + earned));
    game.game_over = {
        .window_y = 0x8F,
        .hold_timer = 0x100,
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
    if (game.game_over.window_y > 0x40) {
        --game.game_over.window_y;
        return;
    }
    if (game.game_over.hold_timer != 0)
        --game.game_over.hold_timer;
    if (game.game_over.hold_timer == 0)
        game.game_over.timer_expired = true;
}

void step_completion(GameState& game, const StepInput& input) {
    CompletionState& completion = game.completion;
    switch (completion.stage) {
    case CompletionStage::none: return;
    case CompletionStage::gate:
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;
        if (game.vehicle.final_boss_defeated && game.session.level == 11) {
            begin_final_ending(game);
            return;
        }
        completion.stage = CompletionStage::score_countdown;
        completion.timer = 0x40;
        game.session.timer_warning = TimerWarning::none;
        if ((game.session.level % 3U) == 2U)
            explode_all_actors(game);
        return;
    case CompletionStage::score_countdown:
        if ((game.session.level % 3U) == 2U)
            step_actors_after_contacts(game, false);
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;
        if (game.session.time != 0) {
            const int conversion =
                game.rules.enhancements.fast_score_conversion ? std::min(game.session.time, 10) : 1;
            game.session.time -= conversion;
            add_score(game, static_cast<std::uint32_t>(conversion * 10));
            completion.timer = game.rules.enhancements.fast_score_conversion ? 0 : 1;
            return;
        }
        completion.stage = CompletionStage::delay;
        completion.timer = 0x26;
        return;
    case CompletionStage::delay: {
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;

        // Ordinary upper and bottom exits enter the bonus game. Middle exits
        // transition directly; world boss stages enter their ending route.
        if ((game.session.level % 3U) == 2U) {
            begin_boss_ending(game);
            return;
        }
        const int original_y = game.player.position.y + 22;
        completion.stage = original_y < 0x60 || original_y >= 0xA0 ? CompletionStage::bonus
                                                                   : CompletionStage::next_level;
        completion.timer = 0;
        if (completion.stage == CompletionStage::bonus)
            begin_bonus(game);
        return;
    }
    case CompletionStage::bonus: step_bonus(game, input); return;
    case CompletionStage::next_level: {
        if (completion.timer == 0) {
            const std::uint8_t next_level = static_cast<std::uint8_t>(game.session.level + 1U);
            const bool available =
                std::ranges::any_of(game.resources.levels, [next_level](const auto& level) {
                    return level.index == next_level;
                });
            if (!available)
                return;
            game.session.level = next_level;
            completion.timer = 1;
            return;
        }
        if (!completion.bonus_transition && ++completion.timer < 5)
            return;
        const Player old_player = game.player;
        const float old_stream_x = game.camera.stream_x;
        const float old_camera_x = game.camera.x;
        const float old_camera_y = game.camera.y;
        const PlayerForm form = game.player.form;
        if (!load_level(game, game.session.level, game.session.expert_mode)) {
            ++game.session.wins;
            game.session.expert_mode = true;
            game.phase = GamePhase::ending;
            return;
        }
        game.player = old_player;
        game.player.form = form;
        game.camera.stream_x = old_stream_x;
        game.camera.x = old_camera_x;
        game.camera.y = old_camera_y;
        game.session.time = 0;
        game.level_start = {
            .delay = 2,
            .timer_start_delay = 0,
        };
        game.phase = GamePhase::level_start;
        return;
    }
    case CompletionStage::ending: return;
    }
}

} // namespace sml
