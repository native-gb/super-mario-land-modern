#include "game/state.hpp"

#include "game/actors.hpp"
#include "game/play.hpp"

#include <algorithm>
#include <utility>

namespace sml {
namespace {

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
    game.player.body = setup.form == PlayerForm::small ? PlayerBody::small : PlayerBody::large;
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

    step_playing(game, dispatched);
}

void step_game(GameState& game) {
    step_game(game, {});
}

} // namespace sml
