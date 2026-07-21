#include "game/play.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr int pit_death_top = 180;
constexpr int pit_death_bottom = 192;
constexpr std::uint8_t damage_transition_ticks = 80;

struct PlayingFrame {
    ActorContacts actor_contacts;
    PlayerContacts player_contacts;
    Vec2i player_before_camera_motion;
    int player_anchor_before_vertical{};
    bool pit_death_due{};
    bool boss_switch_due{};
    bool pipe_entry_started{};
};

bool foot_touches(const GameState& game, TerrainRole terrain) {
    if (game.player.jump == JumpPhase::rising)
        return false;

    const int y = game.player.position.y + 17;
    return terrain_at_pixel(game.world, {game.player.position.x + 6, y}) == terrain ||
           terrain_at_pixel(game.world, {game.player.position.x + 10, y}) == terrain;
}

void begin_frame_systems(GameState& game, PlayingFrame& frame) {
    step_score_floaties(game);
    apply_pending_actor_award(game);
    step_pending_item_awards(game);
    step_item_counters(game);
    step_power_up_counter(game);
    collect_player_power_up(game);

    // Actor contact observes the frame-opening player anchor. A lethal result
    // is committed after the rest of the ordinary gameplay tick advances.
    if (game.world.location == WorldLocation::overworld) {
        activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                          game.player.position.x, static_cast<int>(game.camera.stream_x),
                          game.resources.actors, game.events);
        if (!game.resources.actors.empty())
            frame.actor_contacts = resolve_actor_contacts(game, true);
    }

    // Pit detection also samples the opening anchor. Crossing the boundary
    // during this tick remains visible until the next dispatcher pass.
    frame.player_anchor_before_vertical = game.player.position.y + 22;
    frame.pit_death_due = frame.player_anchor_before_vertical >= pit_death_top &&
                          frame.player_anchor_before_vertical < pit_death_bottom;
    frame.player_before_camera_motion = game.player.position;
}

void step_player_and_actors(GameState& game, const StepInput& input, PlayingFrame& frame) {
    step_block_effects_before_player(game);

    const JumpPhase jump_before = game.player.jump;
    advance_player_vertical(game.player, game.rules.enhancements);
    step_block_effects_after_vertical(game);
    update_player_actions(game.player, input, game.rules.enhancements);
    advance_player_animation(game.player);
    if (jump_before == JumpPhase::none && game.player.jump == JumpPhase::rising)
        game.events.items.push_back({EventType::player_jumped});

    step_superballs(game, input);
    if (game.world.location == WorldLocation::overworld && !game.resources.actors.empty())
        step_actors_after_contacts(game);
    step_power_up_after_actors(game);

    resolve_player_head(game.player, game.world, game.block_bounce.active, frame.player_contacts);
    apply_player_head_block(game, frame.player_contacts);
}

void enforce_forward_lock(GameState& game) {
    if (game.rules.world != WorldPolicy::expanded_persistent ||
        game.rules.backtracking != BacktrackingPolicy::forward_lock) {
        return;
    }

    const int forward_lock_x = static_cast<int>(game.camera.stream_x);
    if (game.player.position.x > forward_lock_x ||
        (game.player.position.x == forward_lock_x &&
         game.player.direction != DirectionState::left)) {
        return;
    }

    game.player.position.x = forward_lock_x;
    game.player.movement = MovementMode::stopped;
    game.player.direction = DirectionState::none;
    game.player.momentum = 0;
}

void correct_original_stream_overflow(GameState& game, Vec2i player_before_horizontal,
                                      const StepInput& input) {
    const int camera_maximum = std::max(world_width(game.world) - original_view_width, 0);
    const bool coasting_right = !input.held.left && !input.held.right &&
                                game.player.direction == DirectionState::right &&
                                game.player.momentum != 0;
    const bool overflow = game.rules.world == WorldPolicy::original_streaming &&
                          game.camera.stream_x > static_cast<float>(camera_maximum) &&
                          (input.held.right || coasting_right);
    if (!overflow)
        return;

    game.player.position.x = player_before_horizontal.x;
    game.camera.stream_x = static_cast<float>(camera_maximum);
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle == EntityLifecycle::active)
            --entity.position.x;
    }
}

void step_player_collision(GameState& game, const StepInput& input, PlayingFrame& frame) {
    const Vec2i player_before_horizontal = game.player.position;
    move_player_horizontal(game.player, game.world, input, game.rules.enhancements,
                           frame.player_contacts);
    enforce_forward_lock(game);
    correct_original_stream_overflow(game, player_before_horizontal, input);

    frame.boss_switch_due = player_touches_boss_switch(game);
    if (!frame.boss_switch_due) {
        settle_player_on_floor(game.player, game.world, game.rules.enhancements,
                               frame.player_contacts);
    }
    if (game.world.location == WorldLocation::overworld && !game.resources.actors.empty())
        settle_player_on_actor(game);
    apply_player_coin_contacts(game, frame.player_contacts);
    frame.pipe_entry_started = try_begin_pipe_entry(game, input);
}

void resolve_terrain_flow(GameState& game, const StepInput& input, const PlayingFrame& frame) {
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
    if (foot_touches(game, TerrainRole::spike) && !protected_player) {
        if (game.player.form == PlayerForm::small) {
            begin_player_death(game, DeathCause::hazard);
        } else {
            game.player.power_transition = PowerTransition::shrinking;
            game.player.power_transition_ticks = damage_transition_ticks;
            game.player.crouched = false;
            game.player.pose = PlayerPose::standing;
            clear_superballs(game);
            game.events.items.push_back({EventType::player_damaged});
        }
        return;
    }
    if (frame.boss_switch_due) {
        begin_level_completion(game);
        return;
    }
    if (frame.pit_death_due) {
        begin_player_death(game, DeathCause::pit);
        game.death.sprite_y = frame.player_anchor_before_vertical - 6;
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

void finish_playing_frame(GameState& game, const StepInput& input, PlayingFrame& frame) {
    step_timer(game);

    // Camera motion follows simulation. Expanded zoom therefore cannot alter
    // entity activation or any other gameplay decision made earlier this tick.
    if (!frame.pipe_entry_started && game.world.location == WorldLocation::overworld) {
        follow_player_motion(game.camera, game.rules, frame.player_before_camera_motion,
                             game.player.position, world_width(game.world));
    }
    update_entity_visibility(game.entities, visible_world(game.camera), game.rules.world);

    if (frame.actor_contacts.player_death_due && game.phase == GamePhase::playing) {
        begin_player_death(game, DeathCause::contact);
        game.death.sprite_y = frame.actor_contacts.death_sprite_y;
        return;
    }
    resolve_terrain_flow(game, input, frame);
}

} // namespace

void step_playing(GameState& game, const StepInput& input) {
    // A zero display persists for one complete frame. This boundary promotes
    // it to TIME UP and executes the first death step immediately.
    if (game.session.time == 0) {
        game.session.timer_warning = TimerWarning::timeout;
        begin_player_death(game, DeathCause::time_up);
        step_death(game);
        return;
    }

    if (game.pipe.transition != PipeTransition::none) {
        step_pipe_transition(game, input);
        return;
    }
    if (game.world.location == WorldLocation::auxiliary_room &&
        (input.held.left || input.held.right)) {
        advance_player_animation(game.player);
        if (try_begin_room_exit(game, input)) {
            step_timer(game);
            return;
        }
    }
    if (game.vehicle.mode != VehicleMode::none) {
        step_vehicle(game, input);
        return;
    }

    PlayingFrame frame;
    begin_frame_systems(game, frame);
    step_player_and_actors(game, input, frame);
    step_player_collision(game, input, frame);
    finish_playing_frame(game, input, frame);
}

} // namespace sml
