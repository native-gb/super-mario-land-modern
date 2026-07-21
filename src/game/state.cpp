#include "game/state.hpp"

#include "game/actors.hpp"
#include "game/player.hpp"

#include <algorithm>
#include <utility>

namespace sml {
namespace {

void stop_player(Player& player) {
    player.jump = JumpPhase::none;
    player.jump_curve = 0;
    player.jump_restore = 0;
    player.grounded = true;
    player.coyote_ticks = 0;
    player.smooth_fall = false;
    player.movement = MovementMode::stopped;
    player.momentum = 0;
}

bool pause_allowed(const GameState& game) {
    if (game.phase == GamePhase::playing || game.phase == GamePhase::player_dying)
        return true;
    if (game.phase == GamePhase::level_start)
        return game.level_start.from_death;
    return game.phase == GamePhase::level_complete &&
           game.completion.stage != CompletionStage::bonus &&
           game.completion.stage != CompletionStage::ending;
}

} // namespace

void reset_game(GameState& game) {
    game = {};
}

void start_game(GameState& game, GameResources resources, GameRules rules) {
    game = {};
    game.resources = std::move(resources);
    game.rules = rules;
    configure_camera(game.camera, game.rules, original_view_width, original_view_height);
    prepare_title(game);
}

void apply_runtime_rules(GameState& game, const GameRules& rules) {
    const bool reset_encounters = game.rules.behavior != rules.behavior ||
                                  game.rules.world != rules.world ||
                                  game.rules.enhancements.independent_block_actors !=
                                      rules.enhancements.independent_block_actors;
    game.rules = rules;
    if (!reset_encounters || game.world.columns.empty())
        return;

    const auto level = std::ranges::find_if(
        game.resources.levels, [&](const auto& item) { return item.index == game.session.level; });
    if (level == game.resources.levels.end())
        return;

    // A live population-policy change is an encounter reload. Re-seeding
    // avoids interpreting an in-flight actor command, defeated replacement,
    // child, or cartridge slot under a different contract. World mutations,
    // Mario, counters, and the current camera remain untouched.
    seed_entities(game.entities, *level, game.resources.actors);
    reset_entities(game.entities, game.rules.world, game.world.checkpoint_x);
    game.power_up = {};
    game.item_effects = {};
    game.block_bounce = {};
    game.pending_block_break.reset();
    game.pending_coin_award = 0;
    game.pending_life_award = 0;
    clear_superballs(game);
    if (game.world.location == WorldLocation::overworld) {
        activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                          game.player.position.x, static_cast<int>(game.camera.stream_x),
                          game.resources.actors, game.events);
    }
    update_entity_visibility(game.entities, visible_world(game.camera), game.rules.world);
}

bool load_level(GameState& game, std::uint8_t level, bool expert_mode) {
    const auto found = std::ranges::find_if(
        game.resources.levels, [level](const auto& item) { return item.index == level; });
    if (found == game.resources.levels.end())
        return false;

    game.phase = GamePhase::level_start;
    game.session.level = level;
    game.session.expert_mode = expert_mode;
    game.session.time = 400;
    game.session.timer_divider = 40;
    game.session.timer_start_delay = 12;
    game.session.timer_warning = TimerWarning::none;
    game.level_start = {};
    game.player = {};
    game.player.position.y = 112;
    game.death = {};
    game.completion = {};
    game.bonus = {};
    game.ending = {};
    configure_vehicle(game.vehicle, level);
    if (game.vehicle.mode == VehicleMode::marine_pop)
        game.player.animation = 0x0A;
    else if (game.vehicle.mode == VehicleMode::sky_pop)
        game.player.animation = 0x0C;
    reset_item_state(game);
    load_world(game.world, *found);
    seed_entities(game.entities, *found, game.resources.actors);
    game.combat = {};
    reset_entities(game.entities, game.rules.world, 0);
    game.camera.stream_x = 0.0F;
    game.camera.x = 0.0F;
    game.camera.y = 0.0F;
    if (game.vehicle.mode != VehicleMode::none)
        game.player.grounded = false;
    game.paused = false;
    game.events.items.push_back({EventType::level_prepared, {}, level});
    game.phase = GamePhase::playing;
    return true;
}

bool start_level(GameState& game, std::uint8_t level, bool expert_mode) {
    if (!load_level(game, level, expert_mode))
        return false;
    game.events.items.push_back({EventType::level_started, {}, level});
    return true;
}

bool apply_state_setup(GameState& game, const StateSetup& setup) {
    if (setup.level >= 12 || setup.checkpoint >= game.world.checkpoints.size() ||
        setup.lives > 99 || setup.coins > 99 || setup.score > 999'999U || setup.time < 0 ||
        setup.time > 999 || !start_level(game, setup.level, setup.expert)) {
        return false;
    }

    // State setup uses the same level/reset contracts as ordinary flow. Only
    // the requested semantic values are applied after the authored world and
    // entity population exist.
    const int maximum = std::max(world_width(game.world) - original_view_width, 0);
    const int checkpoint = std::clamp(game.world.checkpoints[setup.checkpoint], 0, maximum);
    game.world.checkpoint_x = checkpoint;
    game.player.position.x = checkpoint + 34;
    game.player.form = setup.form;
    game.session.lives = setup.lives;
    game.session.coins = setup.coins;
    game.session.score = setup.score;
    game.session.time = setup.time;
    game.session.timer_start_delay = 0;
    game.camera.stream_x = static_cast<float>(checkpoint);
    game.camera.x = game.camera.stream_x;
    game.camera.y = 0.0F;
    reset_entities(game.entities, game.rules.world, checkpoint);
    follow_player(game.camera, game.rules, game.player.position, world_width(game.world));
    update_entity_visibility(game.entities, visible_world(game.camera), game.rules.world);
    game.phase = GamePhase::playing;
    return true;
}

bool begin_pipe_route(GameState& game, std::size_t route_index) {
    if (game.phase != GamePhase::playing || game.world.location != WorldLocation::overworld ||
        route_index >= game.world.pipes.size()) {
        return false;
    }
    const PipeRoute& route = game.world.pipes[route_index];
    game.player.position = {
        static_cast<int>(route.column * tile_size) - 6,
        static_cast<int>(route.row * tile_size),
    };
    stop_player(game.player);
    return try_begin_pipe_entry(game, {.held = {.down = true}, .pressed = {}});
}

void step_game(GameState& game, const StepInput& input) {
    game.events.clear();
    ++game.tick;
    const bool redraw_frame =
        (game.pipe.transition == PipeTransition::loading_room && game.pipe.redraw_ticks == 1) ||
        (game.pipe.transition == PipeTransition::leaving_room && game.pipe.redraw_ticks != 0);
    if (!redraw_frame)
        ++game.frame_cadence;

    // Preserve the original software-reset chord as an explicit root-level
    // transition. Content and selected rules survive the return to title.
    if (!game.title.demo.active && input.held.jump && input.held.run && input.held.start &&
        input.held.select) {
        GameResources resources = std::move(game.resources);
        const GameRules rules = game.rules;
        game = {};
        game.resources = std::move(resources);
        game.rules = rules;
        game.session.lives = 0;
        configure_camera(game.camera, game.rules, original_view_width, original_view_height);
        game.events.items.push_back({EventType::software_reset});
        return;
    }
    if (!game.title.demo.active && input.pressed.start && (game.paused || pause_allowed(game))) {
        game.paused = !game.paused;
        game.events.items.push_back({EventType::pause_changed, {}, game.paused ? 1 : 0});
    }
    if (game.paused)
        return;
    if (game.phase == GamePhase::boot) {
        prepare_title(game);
        return;
    }
    if (game.phase == GamePhase::title) {
        step_title(game, input);
        return;
    }

    StepInput dispatched = input;
    if (!dispatch_demo_input(game, input, dispatched))
        return;
    if (game.phase == GamePhase::level_start) {
        step_level_start(game);
        return;
    }
    if (game.phase == GamePhase::player_dying) {
        step_death(game);
        return;
    }
    if (game.phase == GamePhase::level_complete) {
        step_completion(game, dispatched);
        return;
    }
    if (game.phase == GamePhase::game_over) {
        step_game_over(game);
        return;
    }
    if (game.phase == GamePhase::ending) {
        step_ending(game, dispatched);
        return;
    }
    if (game.phase != GamePhase::playing)
        return;

    // Flag 3 remains observable for the complete frame that decrements the
    // display to zero. The following main-loop boundary latches $FF and runs
    // the first TIME UP death dispatch immediately.
    if (game.session.time == 0) {
        game.session.timer_warning = TimerWarning::timeout;
        begin_player_death(game, DeathCause::time_up);
        step_death(game);
        return;
    }

    if (game.pipe.transition != PipeTransition::none) {
        step_pipe_transition(game, dispatched);
        return;
    }
    if (game.world.location == WorldLocation::auxiliary_room &&
        (dispatched.held.left || dispatched.held.right)) {
        // The ordinary player animation pass precedes the side-pipe probe.
        // A successful exit then freezes that just-selected walking frame.
        advance_player_animation(game.player);
        if (try_begin_room_exit(game, dispatched)) {
            step_timer(game);
            return;
        }
    }

    if (game.vehicle.mode != VehicleMode::none) {
        step_vehicle(game, dispatched);
        return;
    }

    step_score_floaties(game);
    apply_pending_actor_award(game);
    step_pending_item_awards(game);
    step_item_counters(game);
    step_power_up_counter(game);
    collect_player_power_up(game);

    // Call_84E observes the frame-opening player anchor. Its death result is
    // committed only after the rest of GameState_00 has advanced.
    ActorContacts actor_contacts;
    if (game.world.location == WorldLocation::overworld) {
        activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                          game.player.position.x, static_cast<int>(game.camera.stream_x),
                          game.resources.actors, game.events);
        if (!game.resources.actors.empty())
            actor_contacts = resolve_actor_contacts(game, true);
    }

    // State $01 samples the original player anchor before the final ordinary
    // fall. Crossing into $B4..$BF during this frame remains observable and
    // is consumed by the next dispatcher pass.
    const int player_anchor_before_vertical = game.player.position.y + 22;
    const bool pit_death_due =
        player_anchor_before_vertical >= 0xB4 && player_anchor_before_vertical < 0xC0;

    step_block_effects_before_player(game);

    // Simulation decisions use player and world coordinates. View changes are
    // applied afterward so expanded zoom cannot change activation outcomes.
    const Vec2i player_before_camera_motion = game.player.position;
    const JumpPhase jump_before = game.player.jump;
    PlayerContacts contacts;
    advance_player_vertical(game.player, game.rules.enhancements);
    step_block_effects_after_vertical(game);
    update_player_actions(game.player, dispatched, game.rules.enhancements);
    advance_player_animation(game.player);
    if (jump_before == JumpPhase::none && game.player.jump == JumpPhase::rising)
        game.events.items.push_back({EventType::player_jumped});
    step_superballs(game, dispatched);
    if (game.world.location == WorldLocation::overworld) {
        if (!game.resources.actors.empty())
            step_actors_after_contacts(game);
    }
    step_power_up_after_actors(game);
    resolve_player_head(game.player, game.world, game.block_bounce.active, contacts);
    apply_player_head_block(game, contacts);
    const Vec2i player_before_horizontal = game.player.position;
    const int camera_maximum = std::max(world_width(game.world) - original_view_width, 0);
    const bool coasting_right = !dispatched.held.left && !dispatched.held.right &&
                                game.player.direction == DirectionState::right &&
                                game.player.momentum != 0;
    const bool correct_stream_overflow =
        game.rules.world == WorldPolicy::original_streaming &&
        game.camera.stream_x > static_cast<float>(camera_maximum) &&
        (dispatched.held.right || coasting_right);
    move_player_horizontal(game.player, game.world, dispatched, game.rules.enhancements, contacts);
    const int forward_lock_x = static_cast<int>(game.camera.stream_x);
    if (game.rules.world == WorldPolicy::expanded_persistent &&
        game.rules.backtracking == BacktrackingPolicy::forward_lock &&
        (game.player.position.x < forward_lock_x ||
         (game.player.position.x == forward_lock_x &&
          game.player.direction == DirectionState::left))) {
        game.player.position.x = forward_lock_x;
        game.player.movement = MovementMode::stopped;
        game.player.direction = DirectionState::none;
        game.player.momentum = 0;
    }
    if (correct_stream_overflow) {
        game.player.position.x = player_before_horizontal.x;
        game.camera.stream_x = static_cast<float>(camera_maximum);
        for (Entity& entity : game.entities.entities) {
            if (entity.lifecycle == EntityLifecycle::active)
                --entity.position.x;
        }
    }
    const bool boss_switch_due = player_touches_boss_switch(game);
    if (!boss_switch_due)
        settle_player_on_floor(game.player, game.world, game.rules.enhancements, contacts);
    if (game.world.location == WorldLocation::overworld && !game.resources.actors.empty())
        settle_player_on_actor(game);
    apply_player_coin_contacts(game, contacts);
    const bool pipe_entry_started = try_begin_pipe_entry(game, dispatched);

    step_timer(game);
    if (!pipe_entry_started && game.world.location == WorldLocation::overworld)
        follow_player_motion(game.camera, game.rules, player_before_camera_motion,
                             game.player.position, world_width(game.world));
    update_entity_visibility(game.entities, visible_world(game.camera), game.rules.world);
    if (actor_contacts.player_death_due && game.phase == GamePhase::playing) {
        begin_player_death(game, DeathCause::contact);
        game.death.sprite_y = actor_contacts.death_sprite_y;
        return;
    }
    resolve_terrain_flow(game, dispatched, pit_death_due, player_anchor_before_vertical - 6,
                         boss_switch_due);
}

void step_game(GameState& game) {
    step_game(game, {});
}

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
    if (game.title.demo.active)
        return false;
    if (game.rules.infinite_lives)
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

bool try_begin_pipe_entry(GameState& game, const StepInput& input) {
    if (game.world.location != WorldLocation::overworld || !input.held.down)
        return false;
    const Vec2i probe{game.player.position.x + 6, game.player.position.y + 16};
    if (probe.x < 0 || probe.y < level_top || tile_at_pixel(game.world, probe) != 0x70)
        return false;
    const std::size_t column = static_cast<std::size_t>(probe.x / tile_size);
    const std::size_t row = static_cast<std::size_t>((probe.y - level_top) / tile_size);
    const PipeRoute* route = pipe_at(game.world, column, row);
    if (route == nullptr)
        return false;

    game.pipe.route = *route;
    game.pipe.transition = PipeTransition::entering;
    game.pipe.target = game.player.position.y + 16;
    game.pipe.entry_camera_x = static_cast<int>(game.camera.stream_x);
    game.pipe.entry_scroll_x = static_cast<std::uint8_t>(game.camera.stream_x);
    game.pipe.redraw_ticks = 0;
    game.pipe.music_pending = game.player.invulnerability == 0;
    game.pipe.restored_overworld = false;
    game.player.position.x = static_cast<int>(column * tile_size);
    stop_player(game.player);
    return true;
}

bool try_begin_room_exit(GameState& game, const StepInput& input) {
    if (game.world.location != WorldLocation::auxiliary_room || !game.pipe.route ||
        (!input.held.left && !input.held.right)) {
        return false;
    }
    const int direction = input.held.right ? 1 : -1;
    const int probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
    if (tile_at_pixel(game.world, {probe_x, game.player.position.y + 13}) != 0x77)
        return false;
    game.pipe.transition = PipeTransition::leaving_room;
    game.pipe.target = game.player.position.x + 24;
    game.pipe.redraw_ticks = 0;
    const int anchor_y = game.player.position.y + 22;
    game.player.position.y = (anchor_y & 0xF8) + 6 - 22;
    return true;
}

void step_pipe_transition(GameState& game, const StepInput& input) {
    switch (game.pipe.transition) {
    case PipeTransition::none: return;
    case PipeTransition::entering:
        if (game.pipe.music_pending) {
            game.pipe.music_pending = false;
            game.events.items.push_back({EventType::actor_music_requested, {}, 4});
        }
        if (game.player.position.y != game.pipe.target) {
            ++game.player.position.y;
            return;
        }
        game.pipe.transition = PipeTransition::loading_room;
        game.pipe.redraw_ticks = 0;
        return;
    case PipeTransition::loading_room:
        if (game.pipe.redraw_ticks == 0) {
            game.player.position.x = 0x32 - 16;
            game.player.movement_phase = 0;
            game.camera.stream_x = 0.0F;
            game.camera.x = 0.0F;
            game.player.grounded = false;
            game.pipe.redraw_ticks = 1;
            return;
        }
        if (!game.pipe.route || !enter_room(game.world, game.pipe.route->room)) {
            game.pipe = {};
            return;
        }
        game.player.position = {0x1D - 16, 0x20 - 22};
        game.player.grounded = false;
        game.player.animation_counter = 0;
        game.player.movement_phase = 0;
        reset_item_state(game);
        center_camera_on_player(game.camera, game.rules, game.player.position,
                                world_width(game.world));
        if (game.rules.world == WorldPolicy::original_streaming)
            reset_entities(game.entities, game.rules.world, game.pipe.route->exit_camera_x);
        game.pipe.transition = PipeTransition::none;
        game.events.items.push_back({EventType::room_entered, {}, game.world.room});
        return;
    case PipeTransition::leaving_room:
        if (!game.pipe.route) {
            game.pipe = {};
            return;
        }
        if (game.pipe.redraw_ticks != 0) {
            if (game.pipe.redraw_ticks < 2) {
                ++game.pipe.redraw_ticks;
                return;
            }
            if (!leave_room(game.world)) {
                game.pipe = {};
                return;
            }
            game.camera.stream_x = static_cast<float>(game.pipe.route->exit_camera_x);
            game.pipe.restored_overworld = true;
            game.player.position = game.pipe.route->exit_player;
            center_camera_on_player(game.camera, game.rules, game.player.position,
                                    world_width(game.world));
            reset_item_state(game);
            game.pipe.target = game.pipe.route->exit_player.y - 18;
            game.pipe.transition = PipeTransition::emerging;
            game.events.items.push_back({EventType::room_exited});
            return;
        }
        if ((game.tick & 1U) == 0)
            return;
        if (game.player.position.x <= game.pipe.target) {
            ++game.player.position.x;
            // The ordinary side-collision path keeps rediscovering the pipe
            // while Mario crosses it, extending the forced travel target.
            const int direction = input.held.right ? 1 : input.held.left ? -1 : 0;
            const int probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
            if (direction != 0 &&
                tile_at_pixel(game.world, {probe_x, game.player.position.y + 13}) == 0x77) {
                game.pipe.target = game.player.position.x + direction * 24;
                return;
            }
            PlayerContacts contacts;
            move_player_horizontal(game.player, game.world, input, game.rules.enhancements,
                                   contacts);
            return;
        }
        game.player.position.x = 0x32 - 16;
        game.player.position.y = game.pipe.route->exit_player.y - 2;
        game.player.grounded = false;
        game.player.visible = true;
        game.player.coyote_ticks = 0;
        game.player.momentum = 0;
        game.player.direction = DirectionState::none;
        game.player.movement = MovementMode::stopped;
        game.player.movement_phase = 0;
        game.world.room = 0;
        game.pipe.redraw_ticks = 1;
        return;
    case PipeTransition::emerging:
        if ((game.tick & 1U) == 0)
            return;
        if (game.player.position.y != game.pipe.target) {
            --game.player.position.y;
            PlayerContacts contacts;
            move_player_horizontal(game.player, game.world, input, game.rules.enhancements,
                                   contacts);
            return;
        }
        game.pipe.transition = PipeTransition::none;
        return;
    }
}

} // namespace sml
