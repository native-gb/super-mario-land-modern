#include "game/level_start.hpp"

#include "game/state.hpp"

#include <algorithm>

namespace sml {
namespace {

void reset_level_start_pose(GameState& game) {
    const PlayerForm form = game.player.form;
    game.player = {};
    game.player.form = form;
    game.player.body = form == PlayerForm::small ? PlayerBody::small : PlayerBody::large;
    game.player.position.x = static_cast<int>(game.camera.stream_x) + 34;
    game.player.position.y = 112;
    game.player.animation_counter = 0;
    game.player.grounded = false;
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
        const std::size_t actor_index = sml::actor_index(entity.authored_actor);
        if (entity.bounds.supports_player || actor_index >= game.resources.actors.size()) {
            continue;
        }

        const ActorResource& actor = game.resources.actors[actor_index];
        const HitResponse touch = actor.hit_responses[static_cast<std::size_t>(ActorHit::touch)];
        if (actor.kind != entity.authored_actor || touch.kind == HitResponseKind::none)
            continue;

        const int actor_left = entity.authored_position.x + 8;
        const int actor_right = actor_left + entity.bounds.width;
        const int actor_height = entity.bounds.height;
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

        // The old scroll remains observable for two frames while Mario is
        // reset to the fixed inset. Gameplay adopts the checkpoint camera.
        reset_level_start_pose(game);
    }
    --game.level_start.delay;
}

} // namespace sml
