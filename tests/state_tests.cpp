#include "actor_fixtures.hpp"
#include "game/bonus.hpp"
#include "game/player.hpp"
#include "game/powerups.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <source_location>

namespace {

void expect(bool condition, const std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "expectation failed at %s:%u\n", location.file_name(),
                     location.line());
        std::abort();
    }
}

sml::GameResources resources_with_spawns(std::size_t count) {
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(200);
    for (std::size_t index = 0; index < count; ++index) {
        level.spawns.push_back({
            .id = {0, static_cast<std::uint16_t>(index)},
            .actor = sml::ActorKind::chibibo,
            .progress = 12,
            .position = {192 + static_cast<int>(index) * 4, 96},
        });
    }
    return {.levels = {std::move(level)}, .actors = {}, .demos = {}};
}

std::size_t active_entities(const sml::GameState& game) {
    std::size_t count = 0;
    for (const sml::Entity& entity : game.entities.entities) {
        if (entity.lifecycle == sml::EntityLifecycle::active)
            ++count;
    }
    return count;
}

bool has_event(const sml::GameState& game, sml::EventType type, int value) {
    for (const sml::GameEvent& event : game.events.items) {
        if (event.type != type)
            continue;
        if (type == sml::EventType::power_up_collected ||
            type == sml::EventType::block_content_released) {
            if (sml::actor_id(event.actor) == value)
                return true;
            continue;
        }
        if (type == sml::EventType::actor_pulse_requested) {
            if (event.pulse_cue.value == value)
                return true;
            continue;
        }
        if (event.value == value)
            return true;
    }
    return false;
}

sml::GameResources block_resources(std::uint8_t tile,
                                   std::optional<std::uint8_t> content = std::nullopt) {
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(20);
    for (sml::AuthoredColumn& column : level.columns)
        column.tiles[14] = 0x60;
    level.columns[5].tiles[12] = tile;
    if (content) {
        level.blocks.push_back({
            .column = 5,
            .row = 12,
            .tile = tile,
            .content = actor_fixture::block_content(*content),
        });
    }
    return {.levels = {std::move(level)}, .actors = {}, .demos = {}};
}

sml::GameResources campaign_resources() {
    sml::GameResources resources;
    for (auto& rotation : resources.bonus_prize_rotations)
        rotation.fill(sml::BonusPrize::one_life);
    for (std::uint8_t index = 0; index < 12; ++index) {
        sml::LevelResource level;
        level.index = index;
        level.world = static_cast<std::uint8_t>(index / 3U + 1U);
        level.columns.resize(200);
        resources.levels.push_back(std::move(level));
    }
    return resources;
}

sml::GameResources actor_contact_resources(sml::Vec2i position, std::uint8_t dimensions,
                                           std::array<std::uint8_t, 5> replacements) {
    sml::GameResources resources = block_resources(0x2C);
    resources.levels[0].spawns.push_back({
        .id = {0, 0},
        .actor = sml::ActorKind::chibibo,
        .position = position,
    });
    resources.actors.push_back(actor_fixture::actor({
        .id = 0,
        .dimensions = dimensions,
        .health = 0,
        .hit_replacements = replacements,
        .commands =
            {
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::end},
            },
    }));
    return resources;
}

} // namespace

int main() {
    sml::GameState game;

    // The transparent root resets predictably and advances only through an
    // explicit deterministic game step.
    sml::step_game(game);
    expect(game.tick == 1);
    sml::reset_game(game);
    expect(game.tick == 0);
    expect(game.phase == sml::GamePhase::boot);

    // Behavior, world policy, layout, and zoom remain independent axes.
    sml::GameRules rules = sml::enhanced_rules();
    rules.world = sml::WorldPolicy::expanded_persistent;
    rules.view = sml::ViewLayout::fullscreen;
    rules.zoom = 0.5F;
    expect(rules.enhancements.coyote_time);
    expect(!rules.infinite_lives);
    expect(sml::valid_zoom(rules.zoom) && !sml::valid_zoom(0.0F));

    // The ordinary Expanded default is a playable widescreen framing at the
    // working 1280x720 resolution, not the one-pixel full-level debug view.
    sml::GameRules default_expanded = sml::original_rules();
    default_expanded.view = sml::ViewLayout::expanded_follow;
    sml::Camera default_expanded_camera;
    sml::configure_camera(default_expanded_camera, default_expanded, 1'280, 720);
    expect(default_expanded_camera.zoom == 5.0F && default_expanded_camera.logical_width == 256 &&
           default_expanded_camera.logical_height == 144 && default_expanded_camera.y == 0.0F);

    // Developer state setup rebuilds through the public level/reset contract,
    // then applies only typed semantic fields at an authored checkpoint.
    sml::GameState setup_game;
    sml::start_game(setup_game, resources_with_spawns(3));
    const sml::StateSetup setup{
        .level = 0,
        .checkpoint = 1,
        .form = sml::PlayerForm::fire,
        .lives = 9,
        .coins = 42,
        .score = 123'400,
        .time = 87,
        .expert = true,
    };
    expect(sml::apply_state_setup(setup_game, setup));
    expect(setup_game.phase == sml::GamePhase::playing && setup_game.session.expert_mode &&
           setup_game.session.lives == 9 && setup_game.session.coins == 42 &&
           setup_game.session.score == 123'400 && setup_game.session.time == 87 &&
           setup_game.player.form == sml::PlayerForm::fire && setup_game.player.position.x == 674 &&
           setup_game.world.checkpoint_x == 640 && setup_game.camera.stream_x == 640.0F &&
           setup_game.entities.original.next_spawn == 3);
    sml::StateSetup invalid_setup = setup;
    invalid_setup.score = 1'000'000;
    expect(!sml::apply_state_setup(setup_game, invalid_setup) &&
           setup_game.session.score == 123'400);

    // Pause eligibility belongs to the root dispatcher. It freezes ordinary
    // play, death, death-origin setup, and goal flow; the unpause edge resumes
    // that same state machine immediately.
    sml::GameState paused_play;
    sml::start_game(paused_play, block_resources(0x2C));
    expect(sml::start_level(paused_play, 0));
    paused_play.session.time = 101;
    paused_play.session.timer_start_delay = 0;
    paused_play.session.timer_divider = 1;
    sml::step_game(paused_play, {.held = {.start = true}, .pressed = {.start = true}});
    expect(paused_play.paused && paused_play.session.time == 101 &&
           has_event(paused_play, sml::EventType::pause_changed, 1));
    const int paused_x = paused_play.player.position.x;
    for (int tick = 0; tick < 12; ++tick)
        sml::step_game(paused_play, {.held = {.right = true}, .pressed = {}});
    expect(paused_play.paused && paused_play.player.position.x == paused_x &&
           paused_play.session.time == 101);
    sml::step_game(paused_play, {.held = {.start = true}, .pressed = {.start = true}});
    expect(!paused_play.paused && paused_play.session.time == 100 &&
           has_event(paused_play, sml::EventType::pause_changed, 0));

    sml::GameState paused_death;
    sml::start_game(paused_death, block_resources(0x2C));
    expect(sml::start_level(paused_death, 0));
    sml::begin_player_death(paused_death, sml::DeathCause::contact);
    paused_death.death.stage = sml::DeathStage::falling;
    const int paused_death_y = paused_death.death.sprite_y;
    sml::step_game(paused_death, {.held = {.start = true}, .pressed = {.start = true}});
    sml::step_game(paused_death);
    expect(paused_death.paused && paused_death.death.sprite_y == paused_death_y);
    sml::step_game(paused_death, {.held = {.start = true}, .pressed = {.start = true}});
    expect(!paused_death.paused && paused_death.death.sprite_y != paused_death_y);

    sml::GameState paused_completion;
    sml::start_game(paused_completion, block_resources(0x2C));
    expect(sml::start_level(paused_completion, 0));
    sml::begin_level_completion(paused_completion);
    const std::uint16_t gate_timer = paused_completion.completion.timer;
    sml::step_game(paused_completion, {.held = {.start = true}, .pressed = {.start = true}});
    expect(paused_completion.paused && paused_completion.completion.timer == gate_timer);
    sml::step_game(paused_completion, {.held = {.start = true}, .pressed = {.start = true}});
    expect(!paused_completion.paused && paused_completion.completion.timer + 1 == gate_timer);

    sml::GameState paused_setup;
    sml::start_game(paused_setup, block_resources(0x2C));
    expect(sml::start_level(paused_setup, 0));
    paused_setup.phase = sml::GamePhase::level_start;
    paused_setup.level_start = {.delay = 2, .from_death = true};
    sml::step_game(paused_setup, {.held = {.start = true}, .pressed = {.start = true}});
    expect(paused_setup.paused && paused_setup.level_start.delay == 2);

    sml::GameState unpausable_bonus;
    sml::start_game(unpausable_bonus, block_resources(0x2C));
    expect(sml::start_level(unpausable_bonus, 0));
    unpausable_bonus.phase = sml::GamePhase::level_complete;
    unpausable_bonus.completion.stage = sml::CompletionStage::bonus;
    sml::step_game(unpausable_bonus, {.held = {.start = true}, .pressed = {.start = true}});
    expect(!unpausable_bonus.paused);

    // The software-reset chord returns to the observable Boot boundary with
    // deterministic session state while retaining immutable content and the
    // selected rules. The following dispatcher pass prepares the title.
    sml::GameState software_reset;
    sml::start_game(software_reset, block_resources(0x2C), sml::enhanced_rules());
    expect(sml::start_level(software_reset, 0));
    software_reset.session.score = 80'000;
    const sml::Buttons reset_chord{
        .jump = true,
        .run = true,
        .start = true,
        .select = true,
    };
    sml::step_game(software_reset, {.held = reset_chord, .pressed = reset_chord});
    expect(software_reset.phase == sml::GamePhase::boot && software_reset.tick == 0 &&
           software_reset.session.score == 0 && software_reset.session.lives == 0 &&
           software_reset.rules.enhancements.coyote_time &&
           software_reset.resources.levels.size() == 1 &&
           has_event(software_reset, sml::EventType::software_reset, 0));
    sml::step_game(software_reset);
    expect(software_reset.phase == sml::GamePhase::title);

    // Original streaming observes its nine-slot budget and ordered cursor.
    sml::start_game(game, resources_with_spawns(12));
    expect(game.phase == sml::GamePhase::title);
    sml::step_game(game, {.held = {}, .pressed = {.start = true}});
    expect(game.phase == sml::GamePhase::level_start && game.session.level == 0 &&
           has_event(game, sml::EventType::game_started, 0) &&
           !has_event(game, sml::EventType::level_started, 0));
    sml::step_game(game);
    expect(game.phase == sml::GamePhase::playing &&
           has_event(game, sml::EventType::level_started, 0) &&
           game.session.timer_start_delay == 12 && game.player.position == sml::Vec2i{34, 112});

    // The title waits 40 sixteen-tick divisions, selects each immutable demo
    // in turn, and feeds its run-length input through the ordinary step path.
    sml::GameResources demo_resources = resources_with_spawns(0);
    for (sml::AuthoredColumn& column : demo_resources.levels[0].columns)
        column.tiles[14] = 0x60;
    demo_resources.demos.push_back({
        .level = 0,
        .inputs =
            {
                {.held_buttons = 0, .duration = 0x41},
                {.held_buttons = 1U << 4U, .duration = 7},
            },
    });
    sml::GameState demo;
    sml::start_game(demo, std::move(demo_resources));
    demo.session.expert_mode = true;
    expect(demo.title.demo.selection == 0 && demo.title.attract_timer == 0x28);
    for (int tick = 0; tick < 639; ++tick)
        sml::step_game(demo);
    expect(demo.phase == sml::GamePhase::title);
    sml::step_game(demo);
    expect(demo.phase == sml::GamePhase::level_start && demo.title.demo.active &&
           !demo.session.expert_mode);
    sml::step_game(demo);
    expect(demo.phase == sml::GamePhase::playing &&
           has_event(demo, sml::EventType::level_started, 0) &&
           demo.session.timer_start_delay == 0);
    for (int tick = 0; tick < 66; ++tick) {
        sml::step_game(demo);
        expect(!demo.title.demo.held.jump);
    }
    sml::step_game(demo);
    expect(demo.title.demo.held.jump);
    sml::step_game(demo, {.held = {.start = true}, .pressed = {.start = true}});
    expect(demo.phase == sml::GamePhase::title && !demo.title.demo.active &&
           demo.session.expert_mode);

    // Two completed campaigns unlock A-button level selection. Expert mode is
    // independent and follows the selected level into ordinary play.
    sml::GameState selection;
    sml::start_game(selection, campaign_resources());
    selection.session.wins = 2;
    selection.session.expert_mode = true;
    sml::step_game(selection, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(selection.title.selected_level == 1);
    sml::step_game(selection, {.held = {.start = true}, .pressed = {.start = true}});
    expect(selection.phase == sml::GamePhase::level_start && selection.session.level == 1 &&
           selection.session.expert_mode);
    sml::step_game(selection);
    expect(selection.phase == sml::GamePhase::playing);

    // Game over slides for 79 ticks, holds for 256, then exposes title setup.
    // Select consumes a score-earned continue and restores its saved level.
    sml::GameState continuing;
    sml::start_game(continuing, campaign_resources());
    expect(sml::start_level(continuing, 5));
    continuing.session.score = 100'000;
    sml::begin_game_over(continuing);
    expect(continuing.session.continues == 1 && continuing.game_over.window_y == 0x8F);
    for (int tick = 0; tick < 336; ++tick)
        sml::step_game(continuing);
    expect(continuing.phase == sml::GamePhase::title && continuing.title.setup_delay == 5);
    for (int tick = 0; tick < 5; ++tick)
        sml::step_game(continuing);
    expect(continuing.session.top_score == 100'000);
    sml::step_game(continuing, {.held = {.select = true}, .pressed = {.select = true}});
    expect(continuing.title.continue_selected);
    sml::step_game(continuing, {.held = {.start = true}, .pressed = {.start = true}});
    expect(continuing.phase == sml::GamePhase::level_start && continuing.session.level == 5 &&
           continuing.session.continues == 0 && continuing.session.lives == 2 &&
           continuing.session.score == 0);

    sml::start_game(game, resources_with_spawns(12));
    expect(sml::start_level(game, 0));
    game.camera.stream_x = 8.0F;
    game.camera.x = 8.0F;
    sml::step_game(game);
    expect(active_entities(game) == 9);
    expect(game.entities.original.next_spawn == 12);

    // Spawn progress gates on the coarse record byte, while the actor's
    // quarter-tile offset is applied to the current edge after an overshoot.
    sml::GameResources overshot_resources = resources_with_spawns(0);
    overshot_resources.levels[0].spawns.push_back({
        .id = {0, 0},
        .actor = sml::ActorKind::chibibo,
        .progress = 13,
        .position = {211, 96},
    });
    sml::GameState overshot_spawn;
    sml::start_game(overshot_spawn, std::move(overshot_resources));
    expect(sml::start_level(overshot_spawn, 0));
    overshot_spawn.camera.stream_x = 25.0F;
    overshot_spawn.camera.x = 25.0F;
    sml::step_game(overshot_spawn);
    expect(overshot_spawn.entities.original.next_spawn == 1 &&
           overshot_spawn.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           overshot_spawn.entities.entities[0].position.x == 212);

    // Semantic actor resources execute without ROM addresses. A parent can
    // allocate a bounded child, and a later-slot child runs its first command
    // during the same actor pass just like the nine-slot dispatcher.
    sml::GameResources actor_resources = resources_with_spawns(1);
    actor_resources.actors = {
        actor_fixture::actor({
            .id = 0,
            .commands =
                {
                    {.type = sml::ActorCommandType::spawn_actor, .value = 1},
                    {.type = sml::ActorCommandType::orientation, .value = 0x11},
                    {.type = sml::ActorCommandType::speed, .value = 0x01},
                    {.type = sml::ActorCommandType::end},
                },
        }),
        actor_fixture::actor({
            .id = 1,
            .commands =
                {
                    {.type = sml::ActorCommandType::sprite, .value = 0x2A},
                    {.type = sml::ActorCommandType::wait, .value = 1},
                    {.type = sml::ActorCommandType::end},
                },
        }),
    };
    sml::GameState actor_game;
    sml::start_game(actor_game, actor_resources);
    expect(sml::start_level(actor_game, 0));
    actor_game.camera.stream_x = 8.0F;
    actor_game.camera.x = 8.0F;
    sml::step_game(actor_game);
    expect(actor_game.entities.entities.size() == 2 &&
           actor_game.entities.entities[0].position.x == 193 &&
           actor_game.entities.entities[1].frame == sml::ActorFrameId{0x2A} &&
           actor_game.entities.entities[1].parent == actor_game.entities.entities[0].id &&
           actor_game.entities.original.slots[0] && actor_game.entities.original.slots[1]);

    // Replacement column zero owns stomps. The geometric classification does
    // not require the jump byte to say falling and frees the Original slot.
    sml::GameState stomp;
    sml::start_game(stomp, actor_contact_resources({40, 122}, 0x11, {0xFF, 0, 0, 0, 0}));
    expect(sml::start_level(stomp, 0));
    sml::step_game(stomp);
    expect(stomp.entities.entities[0].lifecycle == sml::EntityLifecycle::defeated &&
           stomp.player.jump == sml::JumpPhase::rising && stomp.player.jump_curve == 0x0F &&
           stomp.player.jump_restore == 0x0D && stomp.player.position.y == 111 &&
           stomp.session.score == 100 && !stomp.entities.original.slots[0] &&
           has_event(stomp, sml::EventType::player_stomped, 0));

    // Touch replacement $FF damages a powered player, while the star column
    // defeats the same actor and keeps the reference score omission optional.
    sml::GameState touch;
    sml::start_game(touch, actor_contact_resources({40, 112}, 0x11, {0, 0, 0xFF, 0, 0xFF}));
    expect(sml::start_level(touch, 0));
    touch.player.form = sml::PlayerForm::super;
    sml::step_game(touch);
    expect(touch.player.power_transition == sml::PowerTransition::shrinking &&
           touch.phase == sml::GamePhase::playing);

    // Crouched Super Mario removes the upright body's two-pixel reach. The
    // same actor clips the standing body but remains clear of the short pose.
    sml::GameState upright_body;
    sml::start_game(upright_body, actor_contact_resources({40, 109}, 0x11, {0, 0, 0xFF, 0, 0}));
    expect(sml::start_level(upright_body, 0));
    upright_body.player.form = sml::PlayerForm::super;
    sml::step_game(upright_body);
    expect(upright_body.player.power_transition == sml::PowerTransition::shrinking);

    sml::GameState crouched_body;
    sml::start_game(crouched_body, actor_contact_resources({40, 109}, 0x11, {0, 0, 0xFF, 0, 0}));
    expect(sml::start_level(crouched_body, 0));
    crouched_body.player.form = sml::PlayerForm::super;
    crouched_body.entities.entities[0].lifecycle = sml::EntityLifecycle::completed;
    crouched_body.entities.original.next_spawn = 1;
    sml::step_game(crouched_body, {.held = {.down = true}, .pressed = {.down = true}});
    sml::step_game(crouched_body, {.held = {.down = true}, .pressed = {}});
    expect(crouched_body.player.crouched &&
           crouched_body.player.pose == sml::PlayerPose::crouching);
    crouched_body.entities.entities[0].lifecycle = sml::EntityLifecycle::active;
    crouched_body.entities.entities[0].position = {40, 109};
    sml::step_game(crouched_body, {.held = {.down = true}, .pressed = {}});
    expect(crouched_body.player.power_transition == sml::PowerTransition::none &&
           crouched_body.player.form == sml::PlayerForm::super);

    sml::GameState star_contact;
    sml::GameRules star_rules = sml::enhanced_rules();
    sml::start_game(star_contact, actor_contact_resources({40, 112}, 0x11, {0, 0, 0xFF, 0, 0xFF}),
                    star_rules);
    expect(sml::start_level(star_contact, 0));
    star_contact.player.invulnerability = 8;
    sml::step_game(star_contact);
    expect(star_contact.entities.entities[0].lifecycle == sml::EntityLifecycle::defeated &&
           star_contact.session.score == 100);

    sml::GameResources transformed_star_resources =
        actor_contact_resources({40, 112}, 0x11, {0, 0, 0xFF, 0, 1});
    transformed_star_resources.actors[0].reward = sml::ScoreKind::points_400;
    transformed_star_resources.actors.push_back(actor_fixture::actor({
        .id = 1,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 1}},
    }));
    sml::GameState transformed_star;
    sml::start_game(transformed_star, std::move(transformed_star_resources), star_rules);
    expect(sml::start_level(transformed_star, 0));
    transformed_star.player.invulnerability = 8;
    sml::step_game(transformed_star);
    expect(transformed_star.entities.entities[0].actor == sml::actor_kind(1) &&
           transformed_star.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           transformed_star.session.score == 400 &&
           transformed_star.combat.score_floaties[0].score == sml::ScoreKind::points_400);

    sml::GameState original_star_contact;
    sml::start_game(original_star_contact,
                    actor_contact_resources({40, 112}, 0x11, {0, 0, 0xFF, 0, 0xFF}));
    expect(sml::start_level(original_star_contact, 0));
    original_star_contact.player.invulnerability = 8;
    sml::step_game(original_star_contact);
    expect(original_star_contact.entities.entities[0].lifecycle == sml::EntityLifecycle::defeated &&
           original_star_contact.session.score == 0);

    // Enemy contact uses the frame-opening anchor, but KillMario is deferred
    // until movement, actors, timer, and camera have completed that frame.
    sml::GameState deferred_contact;
    sml::start_game(deferred_contact,
                    actor_contact_resources({32, 112}, 0x11, {0, 0, 0xFF, 0, 0xFF}));
    expect(sml::start_level(deferred_contact, 0));
    sml::step_game(deferred_contact, {.held = {.right = true}, .pressed = {}});
    expect(deferred_contact.phase == sml::GamePhase::player_dying &&
           deferred_contact.death.stage == sml::DeathStage::pre_death &&
           deferred_contact.death.sprite_y == 134 && deferred_contact.player.position.x == 35 &&
           deferred_contact.session.timer_start_delay == 11);

    // Power-up collection precedes actor contact. A mushroom collected in
    // the same frame therefore turns a lethal small-Mario touch into damage.
    sml::GameState protected_contact;
    sml::start_game(protected_contact,
                    actor_contact_resources({40, 112}, 0x11, {0, 0, 0xFF, 0, 0xFF}));
    expect(sml::start_level(protected_contact, 0));
    protected_contact.power_up = {
        .active = true,
        .source = sml::ActorKind::mushroom_emerging,
        .kind = sml::ActorKind::mushroom,
        .speed = {},
        .movement = {},
        .position = {48, 134},
    };
    sml::step_game(protected_contact);
    expect(protected_contact.phase == sml::GamePhase::playing &&
           protected_contact.player.power_transition == sml::PowerTransition::shrinking &&
           protected_contact.player.power_transition_ticks == 0x50 &&
           !protected_contact.power_up.active &&
           has_event(protected_contact, sml::EventType::power_up_collected, 0x29) &&
           has_event(protected_contact, sml::EventType::player_damaged, 0));

    // Platform dimensions publish support and carrying independently from
    // hostile contact replacements.
    sml::GameState platform;
    sml::GameResources platform_resources =
        actor_contact_resources({40, 137}, 0x91, {0, 0, 0, 0, 0});
    for (sml::AuthoredColumn& column : platform_resources.levels[0].columns)
        column.tiles[14] = 0x2C;
    sml::start_game(platform, std::move(platform_resources));
    expect(sml::start_level(platform, 0));
    for (int tick = 0; tick < 3; ++tick)
        sml::step_game(platform);
    expect(platform.player.grounded && platform.entities.entities[0].carrying_player &&
           platform.player.position.y == 121);

    // Drop blocks use the platform-contact replacement column, then publish
    // support from the transformed actor during the same settlement pass.
    sml::GameResources drop_resources = actor_contact_resources({40, 137}, 0x91, {1, 0, 0, 0, 0});
    for (sml::AuthoredColumn& column : drop_resources.levels[0].columns)
        column.tiles[14] = 0x2C;
    drop_resources.actors.push_back(actor_fixture::actor({
        .id = 1,
        .dimensions = 0x91,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0x0F}},
    }));
    sml::GameState drop_block;
    sml::start_game(drop_block, std::move(drop_resources));
    expect(sml::start_level(drop_block, 0));
    for (int tick = 0; tick < 3; ++tick)
        sml::step_game(drop_block);
    expect(drop_block.entities.entities[0].actor == sml::actor_kind(1) &&
           drop_block.entities.entities[0].carrying_player && drop_block.player.grounded);

    // A moving platform consumes the prior support byte, carries Mario, then
    // the later support pass republishes it. Rightward carry past x=64 scrolls
    // immediately even though ordinary walking uses the delayed anchor.
    sml::GameResources moving_platform_resources =
        actor_contact_resources({56, 129}, 0xA1, {0, 0, 0, 0, 0});
    moving_platform_resources.levels[0].columns.resize(200);
    for (sml::AuthoredColumn& column : moving_platform_resources.levels[0].columns)
        column.tiles[13] = 0x2C;
    moving_platform_resources.actors[0].commands = {
        actor_fixture::command({.type = sml::ActorCommandType::orientation, .value = 0x11}),
        actor_fixture::command({.type = sml::ActorCommandType::speed, .value = 0x01}),
        actor_fixture::command({.type = sml::ActorCommandType::wait, .value = 0xFF}),
    };
    sml::GameState moving_platform;
    sml::start_game(moving_platform, std::move(moving_platform_resources));
    expect(sml::start_level(moving_platform, 0));
    moving_platform.player.position = {64, 104};
    for (int tick = 0; tick < 3; ++tick)
        sml::step_game(moving_platform);
    expect(moving_platform.entities.entities[0].carrying_player &&
           moving_platform.player.position.y == 113);
    sml::step_game(moving_platform);
    expect(moving_platform.entities.entities[0].carrying_player &&
           moving_platform.player.position.x == 65 && moving_platform.camera.stream_x == 1.0F &&
           moving_platform.camera.x == 1.0F);

    // Camera follow observes the complete player displacement, including the
    // movement applied by a supporting actor before Mario's own input pass.
    // Centered, forward-biased, and directional cameras therefore all track a
    // right-moving boulder or lift on the same tick.
    const std::array<sml::CameraFollow, 3> carried_follow_modes{{
        sml::CameraFollow::centered,
        sml::CameraFollow::forward_biased,
        sml::CameraFollow::smw_directional,
    }};
    const std::array<float, 3> carried_camera_starts{{80.0F, 106.0F, 100.0F}};
    const std::array<float, 3> carried_camera_ends{{81.0F, 107.0F, 101.0F}};
    for (std::size_t mode = 0; mode < carried_follow_modes.size(); ++mode) {
        sml::GameResources carried_resources =
            actor_contact_resources({200, 129}, 0xA1, {0, 0, 0, 0, 0});
        carried_resources.levels[0].columns.resize(200);
        carried_resources.actors[0].commands = {
            actor_fixture::command({.type = sml::ActorCommandType::orientation, .value = 0x11}),
            actor_fixture::command({.type = sml::ActorCommandType::speed, .value = 0x01}),
            actor_fixture::command({.type = sml::ActorCommandType::wait, .value = 0xFF}),
        };
        sml::GameRules carried_rules;
        carried_rules.world = sml::WorldPolicy::expanded_persistent;
        carried_rules.view = sml::ViewLayout::expanded_follow;
        carried_rules.camera_follow = carried_follow_modes[mode];
        sml::GameState carried;
        sml::start_game(carried, std::move(carried_resources), carried_rules);
        expect(sml::start_level(carried, 0));
        sml::configure_camera(carried.camera, carried.rules, 1'280, 720);
        carried.player.position = {208, 113};
        carried.player.grounded = true;
        sml::Entity& support = carried.entities.entities[0];
        support.lifecycle = sml::EntityLifecycle::active;
        support.position = {200, 129};
        actor_fixture::set_speed(support, 1);
        actor_fixture::set_heading(support, 1);
        support.command = 2;
        support.duration = 0xFF;
        support.carrying_player = true;
        carried.camera.x = carried_camera_starts[mode];
        if (carried_follow_modes[mode] == sml::CameraFollow::smw_directional) {
            carried.camera.smw_bias = sml::CameraBias::right;
            carried.camera.smw_focus_offset_x = -32;
        }
        sml::step_game(carried);
        expect(carried.player.position.x == 209 && carried.camera.x == carried_camera_ends[mode]);
    }

    // Replacement column one handles an actor directly above a bumped block.
    sml::GameState block_enemy;
    sml::start_game(block_enemy, actor_contact_resources({40, 102}, 0x11, {0, 0xFF, 0, 0, 0}));
    expect(sml::start_level(block_enemy, 0));
    block_enemy.camera.stream_x = 0.0F;
    block_enemy.camera.x = 0.0F;
    sml::step_game(block_enemy);
    block_enemy.entities.entities[0].position = {40, 102};
    block_enemy.entities.entities[0].lifecycle = sml::EntityLifecycle::active;
    block_enemy.entities.entities[0].original_slot = 0;
    block_enemy.entities.original.slots[0] = 0;
    const std::uint32_t block_enemy_score = block_enemy.session.score;
    sml::hit_actors_above_block(block_enemy);
    expect(block_enemy.entities.entities[0].lifecycle == sml::EntityLifecycle::defeated &&
           block_enemy.session.score == block_enemy_score &&
           block_enemy.combat.pending_score == sml::ScoreKind::points_100 &&
           !block_enemy.entities.original.slots[0]);
    sml::apply_pending_actor_award(block_enemy);
    expect(block_enemy.session.score == block_enemy_score + 100 &&
           block_enemy.combat.pending_score == sml::ScoreKind::none);

    // Expanded activation depends on world progress, never camera extent or zoom.
    sml::GameState narrow;
    sml::GameState wide;
    sml::GameRules expanded;
    expanded.world = sml::WorldPolicy::expanded_persistent;
    expanded.view = sml::ViewLayout::expanded_follow;
    expanded.zoom = 1.0F;
    sml::start_game(narrow, resources_with_spawns(12), expanded);
    expanded.zoom = 0.25F;
    sml::start_game(wide, resources_with_spawns(12), expanded);
    expect(sml::start_level(narrow, 0) && sml::start_level(wide, 0));
    sml::configure_camera(narrow.camera, narrow.rules, 160, 144);
    sml::configure_camera(wide.camera, wide.rules, 3440, 1440);
    expect(narrow.camera.y == 0.0F && wide.camera.y == -2'808.0F);
    narrow.player.position.x = 180;
    wide.player.position.x = 180;
    sml::step_game(narrow);
    sml::step_game(wide);
    expect(active_entities(narrow) == active_entities(wide));

    // A wider presentation view cannot delay or advance faithful Original
    // stream activation. It gets a separate visual origin while the 160-pixel
    // gameplay observation remains identical.
    sml::GameState original_narrow;
    sml::GameState original_wide;
    sml::GameRules wide_original;
    wide_original.view = sml::ViewLayout::expanded_follow;
    wide_original.zoom = 1.0F;
    sml::start_game(original_narrow, resources_with_spawns(12));
    sml::start_game(original_wide, resources_with_spawns(12), wide_original);
    expect(sml::start_level(original_narrow, 0) && sml::start_level(original_wide, 0));
    sml::configure_camera(original_narrow.camera, original_narrow.rules, 160, 144);
    sml::configure_camera(original_wide.camera, original_wide.rules, 1'920, 1'080);
    sml::follow_player(original_narrow.camera, original_narrow.rules, {500, 104}, 1'600);
    sml::follow_player(original_wide.camera, original_wide.rules, {500, 104}, 1'600);
    sml::activate_entities(original_narrow.entities, original_narrow.rules.world, false, 500,
                           static_cast<int>(original_narrow.camera.stream_x),
                           original_narrow.resources.actors, original_narrow.events);
    sml::activate_entities(original_wide.entities, original_wide.rules.world, false, 500,
                           static_cast<int>(original_wide.camera.stream_x),
                           original_wide.resources.actors, original_wide.events);
    expect(original_narrow.camera.stream_x == 435.0F &&
           original_narrow.camera.stream_x == original_wide.camera.stream_x &&
           original_narrow.camera.x != original_wide.camera.x &&
           active_entities(original_narrow) == active_entities(original_wide));

    sml::Camera scroll_threshold;
    sml::follow_player(scroll_threshold, original_narrow.rules, {65, 104}, 1'600);
    expect(scroll_threshold.stream_x == 0.0F);
    sml::follow_player(scroll_threshold, original_narrow.rules, {66, 104}, 1'600);
    expect(scroll_threshold.stream_x == 1.0F);

    // Expanded follow centers a room that is narrower than the viewport.
    // Its origin is deliberately negative so both side gutters are equal.
    sml::Camera short_room_camera;
    sml::configure_camera(short_room_camera, default_expanded, 1'280, 720);
    sml::center_camera_on_player(short_room_camera, default_expanded, {13, 10}, 168);
    expect(short_room_camera.x == -44.0F);

    // SMW-style follow moves its focus one pixel per tick toward a fixed
    // directional look-ahead. At steady right travel, the player's left edge
    // is held 20 native pixels left of viewport center.
    sml::GameRules smw_follow = default_expanded;
    smw_follow.camera_follow = sml::CameraFollow::smw_directional;
    sml::Camera smw_camera;
    sml::configure_camera(smw_camera, smw_follow, 1'280, 720);
    for (int step = 0; step < 32; ++step) {
        sml::follow_player_motion(smw_camera, smw_follow, {34 + step, 104}, {35 + step, 104},
                                  1'600);
    }
    expect(smw_camera.smw_focus_offset_x == -32 && smw_camera.x == 0.0F);
    sml::follow_player_motion(smw_camera, smw_follow, {107, 104}, {108, 104}, 1'600);
    expect(smw_camera.x == 0.0F);
    sml::follow_player_motion(smw_camera, smw_follow, {108, 104}, {109, 104}, 1'600);
    expect(smw_camera.x == 1.0F);

    // A wider viewport moves the same fixed guide with its center instead of
    // stretching the response zone as a percentage of the new width.
    sml::Camera ultrawide_camera;
    sml::configure_camera(ultrawide_camera, smw_follow, 1'920, 720);
    ultrawide_camera.x = 100.0F;
    ultrawide_camera.smw_focus_offset_x = -32;
    ultrawide_camera.smw_bias = sml::CameraBias::right;
    sml::follow_player_motion(ultrawide_camera, smw_follow, {271, 104}, {272, 104}, 1'600);
    expect(ultrawide_camera.logical_width == 384 && ultrawide_camera.x == 100.0F);
    sml::follow_player_motion(ultrawide_camera, smw_follow, {272, 104}, {273, 104}, 1'600);
    expect(ultrawide_camera.x == 101.0F);

    // Minor corrections do not reverse the directional framing. Resuming the
    // established direction clears the accumulated reversal distance.
    smw_camera.x = 100.0F;
    int correction_x = 208;
    for (int step = 0; step < 8; ++step) {
        sml::follow_player_motion(smw_camera, smw_follow, {correction_x, 104},
                                  {correction_x - 1, 104}, 1'600);
        --correction_x;
    }
    expect(smw_camera.smw_bias == sml::CameraBias::right && smw_camera.smw_reversal_distance == 8 &&
           smw_camera.smw_focus_offset_x == -32 && smw_camera.x == 100.0F);
    sml::follow_player_motion(smw_camera, smw_follow, {correction_x, 104}, {correction_x + 1, 104},
                              1'600);
    expect(smw_camera.smw_bias == sml::CameraBias::right && smw_camera.smw_reversal_distance == 0);

    // A sustained reversal commits after the wider corridor, then walks the
    // focus smoothly across to the left-facing target.
    int left_x = 300;
    for (int step = 0; step < 64; ++step) {
        sml::follow_player_motion(smw_camera, smw_follow, {left_x, 104}, {left_x - 1, 104}, 1'600);
        --left_x;
    }
    expect(smw_camera.smw_bias == sml::CameraBias::left && smw_camera.smw_focus_offset_x == 16 &&
           smw_camera.x == 100.0F);
    sml::follow_player_motion(smw_camera, smw_follow, {233, 104}, {232, 104}, 1'600);
    expect(smw_camera.x == 100.0F);
    sml::follow_player_motion(smw_camera, smw_follow, {232, 104}, {231, 104}, 1'600);
    expect(smw_camera.x == 99.0F);

    sml::GameRules centered_follow = default_expanded;
    centered_follow.camera_follow = sml::CameraFollow::centered;
    sml::follow_player_motion(smw_camera, centered_follow, {231, 104}, {239, 104}, 1'600);
    expect(smw_camera.x == 111.0F && smw_camera.smw_focus_offset_x == 0);

    // Forward-biased follow has centered behavior with a fixed 40% anchor,
    // leaving 60% of every viewport visible ahead of Mario.
    sml::GameRules forward_follow = default_expanded;
    forward_follow.camera_follow = sml::CameraFollow::forward_biased;
    sml::Camera forward_camera;
    sml::configure_camera(forward_camera, forward_follow, 1'280, 720);
    sml::follow_player_motion(forward_camera, forward_follow, {201, 104}, {202, 104}, 1'600);
    expect(forward_camera.logical_width == 256 && forward_camera.x == 100.0F);
    sml::center_camera_on_player(forward_camera, forward_follow, {302, 104}, 1'600);
    expect(forward_camera.x == 200.0F);
    sml::configure_camera(forward_camera, forward_follow, 1'920, 720);
    sml::follow_player_motion(forward_camera, forward_follow, {252, 104}, {253, 104}, 1'600);
    expect(forward_camera.logical_width == 384 && forward_camera.x == 100.0F);

    // Expanded backtracking is independent from follow style. The optional
    // forward lock clamps Mario to the faithful stream edge; Allowed retains
    // the global-world traversal default.
    sml::GameRules locked_rules = default_expanded;
    locked_rules.world = sml::WorldPolicy::expanded_persistent;
    locked_rules.backtracking = sml::BacktrackingPolicy::forward_lock;
    sml::GameState locked_backtracking;
    sml::start_game(locked_backtracking, block_resources(0x2C), locked_rules);
    expect(sml::start_level(locked_backtracking, 0));
    locked_backtracking.camera.stream_x = 40.0F;
    locked_backtracking.player.position.x = 41;
    locked_backtracking.player.direction = sml::DirectionState::left;
    locked_backtracking.player.momentum = 6;
    sml::step_game(locked_backtracking, {.held = {.left = true}, .pressed = {}});
    expect(locked_backtracking.player.position.x == 40 &&
           locked_backtracking.player.direction == sml::DirectionState::none);

    sml::GameRules allowed_rules = locked_rules;
    allowed_rules.backtracking = sml::BacktrackingPolicy::allowed;
    sml::GameState allowed_backtracking;
    sml::start_game(allowed_backtracking, block_resources(0x2C), allowed_rules);
    expect(sml::start_level(allowed_backtracking, 0));
    allowed_backtracking.camera.stream_x = 40.0F;
    allowed_backtracking.player.position.x = 41;
    allowed_backtracking.player.direction = sml::DirectionState::left;
    allowed_backtracking.player.momentum = 6;
    sml::step_game(allowed_backtracking, {.held = {.left = true}, .pressed = {}});
    sml::step_game(allowed_backtracking, {.held = {.left = true}, .pressed = {}});
    expect(allowed_backtracking.player.position.x < 40);

    // Free-camera pan is bounded presentation state. It neither moves the
    // faithful stream observation nor supplies actor activation progress.
    sml::Camera free_camera;
    sml::GameRules free_rules = expanded;
    free_rules.view = sml::ViewLayout::free_debug;
    free_rules.zoom = 2.0F;
    sml::configure_camera(free_camera, free_rules, 320, 144);
    sml::pan_camera(free_camera, 500.0F, 100.0F, 1'600);
    expect(free_camera.x == 500.0F && free_camera.y == 72.0F && free_camera.stream_x == 0.0F);
    sml::pan_camera(free_camera, 5'000.0F, -5'000.0F, 1'600);
    expect(free_camera.x == 1'440.0F && free_camera.y == 0.0F);

    // Every decoded ID owns a concrete Expanded policy. Persistent residents
    // simulate from level start, while falling entrances remain hidden until
    // a camera-independent player-progress trigger begins their motion.
    for (unsigned actor = 0; actor < 0x63; ++actor)
        expect(
            sml::actor_policy(sml::actor_kind(static_cast<std::uint8_t>(actor))).activation_before >
            0);
    sml::GameResources policy_resources;
    sml::LevelResource policy_level;
    policy_level.index = 0;
    policy_level.world = 1;
    policy_level.columns.resize(200);
    policy_level.spawns = {
        {.id = {0, 0}, .actor = sml::ActorKind::chibibo, .progress = 40, .position = {500, 104}},
        {.id = {0, 1},
         .actor = sml::ActorKind::falling_slab,
         .progress = 50,
         .position = {700, 104}},
    };
    policy_resources.levels.push_back(policy_level);
    policy_resources.actors.resize(0x0D);
    for (std::size_t actor = 0; actor < policy_resources.actors.size(); ++actor) {
        policy_resources.actors[actor].kind = sml::actor_kind(static_cast<std::uint8_t>(actor));
        policy_resources.actors[actor].commands = {
            actor_fixture::command({.type = sml::ActorCommandType::wait, .value = 1}),
            actor_fixture::command({.type = sml::ActorCommandType::end}),
        };
    }
    sml::GameState policies;
    sml::start_game(policies, std::move(policy_resources), expanded);
    expect(sml::start_level(policies, 0));
    sml::configure_camera(policies.camera, policies.rules, 1'000, 400);
    sml::step_game(policies);
    expect(policies.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           policies.entities.entities[0].visible &&
           policies.entities.entities[1].lifecycle == sml::EntityLifecycle::waiting &&
           !policies.entities.entities[1].visible);
    policies.player.position.x = 600;
    sml::step_game(policies);
    expect(policies.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           policies.entities.entities[1].lifecycle == sml::EntityLifecycle::entering &&
           policies.entities.entities[1].position.y == -14);
    policies.entities.entities[0].position.x = policies.entities.entities[0].territory.right;
    actor_fixture::set_speed(policies.entities.entities[0], 1);
    actor_fixture::set_heading(policies.entities.entities[0], 1);
    policies.entities.entities[0].duration = 1;
    sml::step_actors(policies);
    expect(policies.entities.entities[0].position.x ==
               policies.entities.entities[0].territory.right &&
           !policies.entities.entities[0].moving_right);

    // Render-frame sampling retains rising edges until one fixed step consumes them.
    sml::ButtonBuffer input;
    sml::sample_buttons(input, {.jump = true});
    sml::sample_buttons(input, {.jump = false});
    const sml::StepInput step = sml::consume_buttons(input);
    expect(step.pressed.jump && !step.held.jump);
    expect(!sml::consume_buttons(input).pressed.jump);

    // Mutable terrain overlays do not destroy the immutable source columns.
    expect(sml::set_tile(game.world, 3, 4, 0x99));
    expect(sml::tile_at(game.world, 3, 4) == 0x99);
    expect(sml::checkpoint_for(game.world, 1300) == 1280);

    // Auxiliary rooms are explicit spaces and preserve overworld mutations
    // while the room owns its own terrain and block state.
    sml::LevelResource room_level;
    room_level.index = 2;
    room_level.world = 1;
    room_level.columns.resize(40);
    room_level.pipes.push_back({
        .column = 5,
        .row = 8,
        .room = 1,
        .exit_camera_x = 0,
        .exit_player = {},
    });
    sml::RoomResource room_resource;
    room_resource.id = 1;
    room_resource.columns.resize(21);
    room_level.rooms.push_back(room_resource);
    sml::World room_world;
    sml::load_world(room_world, room_level);
    expect(sml::set_tile(room_world, 2, 3, 0x88));
    expect(sml::pipe_at(room_world, 5, 8) != nullptr);
    expect(sml::enter_room(room_world, 1));
    expect(room_world.location == sml::WorldLocation::auxiliary_room &&
           sml::world_width(room_world) == 168);
    expect(sml::leave_room(room_world));
    expect(room_world.location == sml::WorldLocation::overworld &&
           sml::tile_at(room_world, 2, 3) == 0x88);

    // The natural pipe state machine traverses explicit room space and
    // restores the authored overworld exit without ROM-address knowledge.
    sml::LevelResource pipe_level;
    pipe_level.index = 0;
    pipe_level.world = 1;
    pipe_level.columns.resize(80);
    pipe_level.columns[5].tiles[13] = 0x70;
    pipe_level.pipes.push_back({
        .column = 5,
        .row = 13,
        .room = 1,
        .exit_camera_x = 160,
        .exit_player = {194, 104},
    });
    sml::RoomResource pipe_room;
    pipe_room.id = 1;
    pipe_room.columns.resize(21);
    pipe_room.columns[3].tiles[0] = 0x77;
    pipe_level.rooms.push_back(pipe_room);
    sml::GameResources pipe_resources;
    pipe_resources.levels.push_back(pipe_level);
    sml::GameState pipe_game;
    sml::start_game(pipe_game, pipe_resources);
    expect(sml::start_level(pipe_game, 0));
    pipe_game.player.position.y = 104;
    sml::step_game(pipe_game, {.held = {.down = true}, .pressed = {}});
    expect(pipe_game.pipe.transition == sml::PipeTransition::entering);
    for (int tick = 0; tick < 24 && pipe_game.world.location != sml::WorldLocation::auxiliary_room;
         ++tick) {
        sml::step_game(pipe_game);
    }
    expect(pipe_game.world.location == sml::WorldLocation::auxiliary_room);
    sml::step_game(pipe_game, {.held = {.right = true}, .pressed = {}});
    expect(pipe_game.pipe.transition == sml::PipeTransition::leaving_room);
    for (int tick = 0; tick < 100 && pipe_game.pipe.transition != sml::PipeTransition::none;
         ++tick) {
        sml::step_game(pipe_game, {.held = {.right = true}, .pressed = {}});
    }
    expect(pipe_game.world.location == sml::WorldLocation::overworld &&
           pipe_game.pipe.transition == sml::PipeTransition::none &&
           static_cast<int>(pipe_game.camera.stream_x) == 160 &&
           static_cast<int>(pipe_game.camera.x) == 160);

    // Pipe room loads and overworld emergence both snap the independent
    // Expanded presentation view around their restored player/world state.
    sml::GameRules expanded_pipe_rules = sml::enhanced_rules();
    expanded_pipe_rules.world = sml::WorldPolicy::expanded_persistent;
    expanded_pipe_rules.view = sml::ViewLayout::expanded_follow;
    sml::GameState expanded_pipe_game;
    sml::start_game(expanded_pipe_game, pipe_resources, expanded_pipe_rules);
    expect(sml::start_level(expanded_pipe_game, 0));
    sml::configure_camera(expanded_pipe_game.camera, expanded_pipe_game.rules, 1'280, 720);
    expanded_pipe_game.player.position.y = 104;
    sml::step_game(expanded_pipe_game, {.held = {.down = true}, .pressed = {}});
    for (int tick = 0;
         tick < 24 && expanded_pipe_game.world.location != sml::WorldLocation::auxiliary_room;
         ++tick) {
        sml::step_game(expanded_pipe_game);
    }
    expect(expanded_pipe_game.world.location == sml::WorldLocation::auxiliary_room &&
           expanded_pipe_game.camera.x == -44.0F);
    sml::step_game(expanded_pipe_game, {.held = {.right = true}, .pressed = {}});
    for (int tick = 0;
         tick < 100 && expanded_pipe_game.pipe.transition != sml::PipeTransition::none; ++tick) {
        sml::step_game(expanded_pipe_game, {.held = {.right = true}, .pressed = {}});
    }
    expect(expanded_pipe_game.world.location == sml::WorldLocation::overworld &&
           expanded_pipe_game.pipe.transition == sml::PipeTransition::none &&
           expanded_pipe_game.camera.stream_x == 160.0F && expanded_pipe_game.camera.x == 66.0F);

    // The player curve begins on the tick after the jump edge and preserves
    // the original 4,4,3... displacement table.
    sml::World floor;
    floor.world = 1;
    floor.columns.resize(20);
    for (auto& column : floor.columns)
        column.tiles[13] = 0x60;
    sml::Player player;
    sml::step_player(player, floor, {.held = {.jump = true}, .pressed = {.jump = true}}, {});
    expect(player.jump == sml::JumpPhase::rising && player.position.y == 104);
    sml::step_player(player, floor, {.held = {.jump = true}, .pressed = {}}, {});
    expect(player.position.y == 101 && player.jump_curve == 3);

    sml::Player tapped_jump;
    sml::step_player(tapped_jump, floor, {.held = {.jump = true}, .pressed = {.jump = true}}, {});
    sml::step_player(tapped_jump, floor, {}, {});
    expect(tapped_jump.position.y == 101 && tapped_jump.jump_curve == 0x0F &&
           tapped_jump.jump_restore == 2);
    int tapped_apex = tapped_jump.position.y;
    for (int tick = 0; tick < 40 && !tapped_jump.grounded; ++tick) {
        sml::step_player(tapped_jump, floor, {}, {});
        tapped_apex = std::min(tapped_apex, tapped_jump.position.y);
    }
    expect(tapped_apex == 94 && tapped_jump.grounded && tapped_jump.position.y == 104);

    sml::Player held_jump;
    sml::step_player(held_jump, floor, {.held = {.jump = true}, .pressed = {.jump = true}}, {});
    int held_apex = held_jump.position.y;
    for (int tick = 0; tick < 70 && !held_jump.grounded; ++tick) {
        sml::step_player(held_jump, floor, {.held = {.jump = true}, .pressed = {}}, {});
        held_apex = std::min(held_apex, held_jump.position.y);
    }
    expect(held_apex == 71 && held_jump.grounded && held_jump.position.y == 104);

    // Enhanced coyote time is exactly three steps and is absent in Original.
    sml::Player coyote;
    sml::World empty;
    empty.world = 1;
    empty.columns.resize(20);
    sml::Enhancements enhanced = sml::enhancements_for(sml::BehaviorPreset::enhanced);
    sml::step_player(coyote, empty, {}, enhanced);
    expect(coyote.coyote_ticks == 3 && !coyote.grounded);
    sml::step_player(coyote, empty, {.held = {.jump = true}, .pressed = {.jump = true}}, enhanced);
    expect(coyote.jump == sml::JumpPhase::rising && coyote.coyote_ticks == 0);

    sml::Player original_coyote;
    sml::step_player(original_coyote, empty, {}, {});
    expect(original_coyote.coyote_ticks == 0 && original_coyote.position.y == 107);

    // Each movement enhancement is an independent rule at the shared player
    // boundary; Original keeps its airborne locks and abrupt ledge drop.
    sml::Player original_reversal;
    original_reversal.position = {80, 80};
    original_reversal.grounded = false;
    original_reversal.jump = sml::JumpPhase::rising;
    original_reversal.direction = sml::DirectionState::right;
    original_reversal.momentum = 5;
    sml::Player enhanced_reversal = original_reversal;
    sml::step_player(original_reversal, empty, {.held = {.left = true}, .pressed = {}}, {});
    sml::step_player(enhanced_reversal, empty, {.held = {.left = true}, .pressed = {}}, enhanced);
    expect(original_reversal.direction == sml::DirectionState::reversing &&
           enhanced_reversal.direction == sml::DirectionState::left);

    sml::Player original_air_run;
    original_air_run.position = {80, 80};
    original_air_run.grounded = false;
    original_air_run.jump = sml::JumpPhase::rising;
    original_air_run.direction = sml::DirectionState::right;
    original_air_run.movement = sml::MovementMode::walking;
    original_air_run.momentum = 4;
    sml::Player enhanced_air_run = original_air_run;
    sml::step_player(original_air_run, empty, {.held = {.right = true, .run = true}, .pressed = {}},
                     {});
    sml::step_player(enhanced_air_run, empty, {.held = {.right = true, .run = true}, .pressed = {}},
                     enhanced);
    expect(original_air_run.movement == sml::MovementMode::walking &&
           enhanced_air_run.movement == sml::MovementMode::running);

    sml::Player original_crouch;
    original_crouch.position = {80, 80};
    original_crouch.form = sml::PlayerForm::super;
    original_crouch.grounded = false;
    original_crouch.jump = sml::JumpPhase::rising;
    original_crouch.crouched = true;
    sml::Player enhanced_crouch = original_crouch;
    sml::step_player(original_crouch, empty, {.held = {.right = true}, .pressed = {}}, {});
    sml::step_player(enhanced_crouch, empty, {.held = {.right = true}, .pressed = {}}, enhanced);
    expect(!original_crouch.crouched && enhanced_crouch.crouched);

    sml::Player original_jump_lock;
    original_jump_lock.direction = sml::DirectionState::reversing;
    original_jump_lock.momentum = 8;
    sml::Player fixed_jump_lock = original_jump_lock;
    sml::step_player(original_jump_lock, floor, {.held = {.jump = true}, .pressed = {.jump = true}},
                     {});
    sml::step_player(fixed_jump_lock, floor, {.held = {.jump = true}, .pressed = {.jump = true}},
                     enhanced);
    expect(original_jump_lock.momentum > 8 && fixed_jump_lock.momentum <= 8);

    sml::Player smooth_ledge;
    sml::step_player(smooth_ledge, empty, {}, enhanced);
    expect(smooth_ledge.smooth_fall && smooth_ledge.position.y == 104);

    // An ordinary fall exhausts after roughly five blocks. Its final curve
    // step hands directly to terminal gravity instead of resetting the smooth
    // accumulator to the zero-displacement apex.
    sml::Player exhausted_fall;
    exhausted_fall.position = {64, 64};
    exhausted_fall.grounded = false;
    exhausted_fall.jump = sml::JumpPhase::falling;
    exhausted_fall.jump_curve = 0;
    sml::step_player(exhausted_fall, empty, {}, enhanced);
    expect(exhausted_fall.position.y == 68 && exhausted_fall.jump_curve == 0xFF);
    sml::step_player(exhausted_fall, empty, {}, enhanced);
    expect(exhausted_fall.position.y == 71 && exhausted_fall.jump == sml::JumpPhase::none &&
           exhausted_fall.smooth_fall && exhausted_fall.smooth_fall_curve == 0xFF);

    sml::Player original_exhausted_fall = exhausted_fall;
    original_exhausted_fall.position.y = 68;
    original_exhausted_fall.jump = sml::JumpPhase::falling;
    original_exhausted_fall.jump_curve = 0xFF;
    original_exhausted_fall.smooth_fall = false;
    original_exhausted_fall.smooth_fall_curve = 0;
    sml::step_player(original_exhausted_fall, empty, {}, {});
    expect(original_exhausted_fall.position.y == 71 && !original_exhausted_fall.smooth_fall);

    // Player animation is its own deterministic cartridge counter. It is not
    // inferred from render cadence, and jump, skid, and crouch select their
    // dedicated low-nibble frames immediately.
    sml::Player walking;
    for (int tick = 0; tick < 4; ++tick)
        sml::step_player(walking, floor, {.held = {.right = true}, .pressed = {}}, {});
    expect(walking.pose == sml::PlayerPose::walk_one && walking.animation_counter == 5);
    for (int tick = 0; tick < 4; ++tick)
        sml::step_player(walking, floor, {.held = {.right = true}, .pressed = {}}, {});
    expect(walking.pose == sml::PlayerPose::walk_two && walking.animation_counter == 9);

    sml::Player jumping;
    sml::step_player(jumping, floor, {.held = {.jump = true}, .pressed = {.jump = true}}, {});
    expect(jumping.pose == sml::PlayerPose::jumping);

    sml::Player crouching;
    crouching.form = sml::PlayerForm::super;
    sml::step_player(crouching, floor, {.held = {.down = true}, .pressed = {}}, {});
    expect(crouching.crouched && crouching.pose == sml::PlayerPose::crouching);

    sml::Player skidding;
    skidding.direction = sml::DirectionState::right;
    sml::step_player(skidding, floor, {.held = {.left = true}, .pressed = {}}, {});
    expect(skidding.direction == sml::DirectionState::reversing &&
           skidding.pose == sml::PlayerPose::skidding && skidding.animation_counter == 1);

    // Original horizontal motion retains the cartridge's alternating startup,
    // coast, run, brake, and six-tick grounded skid states exactly.
    sml::Player momentum;
    constexpr std::array<int, 20> walking_x{{
        35, 35, 36, 36, 37, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,
    }};
    for (const int expected_x : walking_x) {
        sml::step_player(momentum, floor, {.held = {.right = true}, .pressed = {}}, {});
        expect(momentum.position.x == expected_x);
    }
    expect(momentum.momentum == 6 && momentum.direction == sml::DirectionState::right &&
           momentum.movement == sml::MovementMode::walking);
    constexpr std::array<int, 7> coast_x{{52, 52, 53, 53, 54, 54, 54}};
    for (const int expected_x : coast_x) {
        sml::step_player(momentum, floor, {}, {});
        expect(momentum.position.x == expected_x);
    }
    expect(momentum.momentum == 0 && momentum.direction == sml::DirectionState::none);

    sml::Player running;
    constexpr std::array<int, 9> running_x{{35, 36, 37, 38, 40, 41, 43, 44, 46}};
    for (const int expected_x : running_x) {
        sml::step_player(running, floor, {.held = {.right = true, .run = true}, .pressed = {}}, {});
        expect(running.position.x == expected_x);
    }
    expect(running.movement == sml::MovementMode::running);
    sml::step_player(running, floor, {.held = {.left = true}, .pressed = {}}, {});
    expect(running.direction == sml::DirectionState::reversing && running.momentum == 6);
    const int skid_x = running.position.x;
    for (int tick = 0; tick < 7; ++tick)
        sml::step_player(running, floor, {.held = {.left = true}, .pressed = {}}, {});
    expect(running.position.x == skid_x);
    sml::step_player(running, floor, {.held = {.left = true}, .pressed = {}}, {});
    expect(running.direction == sml::DirectionState::left && running.momentum == 1);
    sml::step_player(running, floor, {.held = {.left = true}, .pressed = {}}, {});
    expect(running.position.x == skid_x - 1);

    sml::Player brake;
    for (int tick = 0; tick < 20; ++tick)
        sml::step_player(brake, floor, {.held = {.right = true}, .pressed = {}}, {});
    const int brake_x = brake.position.x;
    sml::step_player(brake, floor, {.held = {.run = true}, .pressed = {.run = true}}, {});
    expect(brake.position.x == brake_x && brake.momentum == 0 &&
           brake.direction == sml::DirectionState::none &&
           brake.movement == sml::MovementMode::stopped);

    // FFEE is one serialized collision object. A head coin owns the step and
    // suppresses both the later side probe and horizontal movement.
    sml::World serialized_coins = floor;
    serialized_coins.columns[5].tiles[10] = 0xF4;
    serialized_coins.columns[6].tiles[12] = 0xF4;
    sml::Player coin_runner;
    coin_runner.position = {34, 104};
    coin_runner.jump = sml::JumpPhase::rising;
    coin_runner.jump_curve = 1;
    coin_runner.grounded = false;
    coin_runner.direction = sml::DirectionState::right;
    coin_runner.movement = sml::MovementMode::running;
    coin_runner.momentum = 6;
    const sml::PlayerContacts coin_contacts = sml::step_player(
        coin_runner, serialized_coins, {.held = {.right = true, .run = true}, .pressed = {}}, {});
    expect(coin_contacts.coin_count == 1 && coin_contacts.coins[0].column == 5 &&
           coin_contacts.coins[0].row == 10 && coin_contacts.movement_blocked_by_coin &&
           coin_runner.position.x == 34);

    sml::World single_side_coin = floor;
    single_side_coin.columns[6].tiles[12] = 0xF4;
    sml::Player side_coin_runner;
    const sml::PlayerContacts side_coin_contacts = sml::step_player(
        side_coin_runner, single_side_coin, {.held = {.right = true}, .pressed = {}}, {});
    expect(side_coin_contacts.coin_count == 1 && !side_coin_contacts.movement_blocked_by_coin &&
           side_coin_runner.position.x == 35);

    // Powered Mario owns a second upper-body side probe. A coin beside his
    // head is passable and serialized through the same one-contact object.
    sml::World upper_side_coin = floor;
    upper_side_coin.columns[6].tiles[11] = 0xF4;
    sml::Player super_coin_runner;
    super_coin_runner.form = sml::PlayerForm::super;
    const sml::PlayerContacts upper_coin_contacts = sml::step_player(
        super_coin_runner, upper_side_coin, {.held = {.right = true}, .pressed = {}}, {});
    expect(upper_coin_contacts.coin_count == 1 &&
           upper_coin_contacts.coins[0] == sml::TilePosition{6, 11} &&
           !upper_coin_contacts.movement_blocked_by_coin && super_coin_runner.position.x == 35);

    // A solid first foot probe prevents the second running probe from
    // claiming a coin through the adjacent tile.
    sml::World floor_coin = floor;
    floor_coin.columns[8].tiles[12] = 0xF4;
    sml::Player floor_runner;
    floor_runner.position = {49, 104};
    floor_runner.direction = sml::DirectionState::right;
    floor_runner.movement = sml::MovementMode::running;
    floor_runner.momentum = 6;
    const sml::PlayerContacts floor_contacts = sml::step_player(
        floor_runner, floor_coin, {.held = {.right = true, .run = true}, .pressed = {}}, {});
    expect(floor_contacts.coin_count == 0);

    // The single ROM collision object blanks a struck question block on the
    // following step, holds it while Mario separates, then restores and
    // awards the coin. The immutable source column remains untouched.
    sml::GameState question;
    sml::start_game(question, block_resources(0x81));
    expect(sml::start_level(question, 0));
    sml::step_game(question, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(question.block_bounce.active && sml::tile_at(question.world, 5, 12) == 0x81 &&
           question.combat.score_floaties[0].active &&
           question.combat.score_floaties[0].score == sml::ScoreKind::coin &&
           question.combat.score_floaties[0].movement_phase == 0);
    sml::step_game(question, {.held = {.jump = true}, .pressed = {}});
    expect(sml::tile_at(question.world, 5, 12) == 0x2C &&
           question.combat.score_floaties[0].movement_phase == 1);
    for (int tick = 0; tick < 40 && question.block_bounce.active; ++tick)
        sml::step_game(question);
    expect(!question.block_bounce.active && sml::tile_at(question.world, 5, 12) == 0x7F &&
           question.session.coins == 1 && question.world.columns[5].tiles[12] == 0x81);

    // Repeated multi-coin blocks create the same live four-phase effect. The
    // first release advances independently from the reusable block timer.
    sml::GameState multi_coin;
    sml::start_game(multi_coin, block_resources(0x82, 0xC0));
    expect(sml::start_level(multi_coin, 0));
    sml::step_game(multi_coin, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(multi_coin.combat.score_floaties[0].active &&
           multi_coin.combat.score_floaties[0].score == sml::ScoreKind::coin &&
           multi_coin.combat.score_floaties[0].movement_phase == 0 &&
           multi_coin.multi_coin_timer == 0xFE);
    for (std::uint8_t phase = 1; phase < 4; ++phase) {
        sml::step_game(multi_coin, {.held = {.jump = true}, .pressed = {}});
        expect(multi_coin.combat.score_floaties[0].movement_phase == phase);
    }

    // Large Mario breaks a plain brick for fifty points. As on hardware, the
    // background tile is removed at the start of the next logical step.
    sml::GameState brick;
    sml::start_game(brick, block_resources(0x80));
    expect(sml::start_level(brick, 0));
    brick.player.form = sml::PlayerForm::super;
    sml::step_game(brick, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(brick.session.score == 50 && sml::tile_at(brick.world, 5, 12) == 0x80 &&
           has_event(brick, sml::EventType::block_broken, 0) &&
           brick.item_effects.block_fragments[0].active &&
           brick.item_effects.block_fragments[0].trajectory_step == 7 &&
           !brick.item_effects.block_fragments[0].moving_left &&
           brick.item_effects.block_fragments[1].moving_left);
    const int fragment_x = brick.item_effects.block_fragments[0].position.x;
    sml::step_game(brick);
    expect(sml::tile_at(brick.world, 5, 12) == 0x2C &&
           brick.item_effects.block_fragments[0].position.x == fragment_x + 1);
    for (int tick = 0; tick < 80 && brick.item_effects.block_fragments[0].active; ++tick) {
        sml::step_game(brick);
    }
    expect(!brick.item_effects.block_fragments[0].active);

    // A live hidden block participates only in the upward head probe. Its
    // authored content is consumed once and publishes the selected actor ID.
    sml::GameState hidden;
    sml::start_game(hidden, block_resources(0x5F, 0x2A));
    expect(sml::start_level(hidden, 0));
    sml::step_game(hidden, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(hidden.world.blocks[0].consumed &&
           has_event(hidden, sml::EventType::block_content_released, 0x2A));

    // The three cataloged special blocks instantiate actor 07 rather than
    // falling through the ordinary power-up path. Its cartridge script rises
    // from the block and transforms into the standable lift actor 13.
    sml::GameResources lift_resources = block_resources(0x5F, 0x07);
    lift_resources.actors.resize(0x14);
    lift_resources.actors[0x07] = actor_fixture::actor({
        .id = 0x07,
        .dimensions = 0x91,
        .commands =
            {
                {.type = sml::ActorCommandType::sprite, .value = 0x68},
                {.type = sml::ActorCommandType::fractional_timer, .value = 1},
                {.type = sml::ActorCommandType::orientation, .value = 0x20},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 2},
                {.type = sml::ActorCommandType::transform, .value = 0x13},
            },
    });
    lift_resources.actors[0x13] = actor_fixture::actor({
        .id = 0x13,
        .dimensions = 0x91,
        .commands =
            {
                {.type = sml::ActorCommandType::sprite, .value = 0x68},
                {.type = sml::ActorCommandType::wait, .value = 0x0F},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState lift;
    sml::start_game(lift, lift_resources);
    expect(sml::start_level(lift, 0));
    lift.power_up.active = true;
    sml::step_game(lift, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(!lift.power_up.active && lift.entities.entities.size() == 1 &&
           lift.entities.entities[0].actor == sml::ActorKind::platform_source &&
           lift.entities.entities[0].position == sml::Vec2i{40, 111} &&
           has_event(lift, sml::EventType::actor_pulse_requested, 0x0B));
    for (int tick = 0; tick < 20 && lift.entities.entities[0].actor != sml::ActorKind::lift; ++tick)
        sml::step_game(lift);
    expect(lift.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           lift.entities.entities[0].actor == sml::ActorKind::lift &&
           lift.entities.entities[0].position.y == 107);
    lift.world.blocks[0].authored.content = actor_fixture::block_content(0x28);
    sml::spawn_power_up(lift, lift.world.blocks[0]);
    expect(lift.power_up.active &&
           lift.entities.entities[0].lifecycle == sml::EntityLifecycle::completed);

    sml::GameRules enhanced_lift_rules = sml::enhanced_rules();
    sml::GameState enhanced_lifts;
    sml::start_game(enhanced_lifts, lift_resources, enhanced_lift_rules);
    expect(sml::start_level(enhanced_lifts, 0));
    sml::spawn_block_actor(enhanced_lifts, sml::ActorKind::platform_source, {40, 111});
    enhanced_lifts.world.blocks[0].authored.content = actor_fixture::block_content(0x28);
    sml::spawn_power_up(enhanced_lifts, enhanced_lifts.world.blocks[0]);
    expect(enhanced_lifts.power_up.active && enhanced_lifts.entities.entities.size() == 1 &&
           enhanced_lifts.entities.entities[0].lifecycle == sml::EntityLifecycle::active);

    sml::GameRules expanded_lift_rules = sml::original_rules();
    expanded_lift_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState expanded_lifts;
    sml::start_game(expanded_lifts, std::move(lift_resources), expanded_lift_rules);
    expect(sml::start_level(expanded_lifts, 0));
    sml::spawn_block_actor(expanded_lifts, sml::ActorKind::platform_source, {40, 111});
    sml::spawn_block_actor(expanded_lifts, sml::ActorKind::platform_source, {120, 95});
    expect(expanded_lifts.entities.entities.size() == 2 &&
           expanded_lifts.entities.entities[0].id != expanded_lifts.entities.entities[1].id &&
           expanded_lifts.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           expanded_lifts.entities.entities[1].lifecycle == sml::EntityLifecycle::active);
    expanded_lifts.world.blocks[0].authored.content = actor_fixture::block_content(0x28);
    sml::spawn_power_up(expanded_lifts, expanded_lifts.world.blocks[0]);
    expect(expanded_lifts.power_up.active &&
           expanded_lifts.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           expanded_lifts.entities.entities[1].lifecycle == sml::EntityLifecycle::active);

    // Independent block actors may reuse completed dynamic storage, but the
    // new identity never inherits a defeated actor's sprite or motion state.
    sml::Entity& stale_block_record = expanded_lifts.entities.entities[0];
    const sml::EntityId stale_block_id = stale_block_record.id;
    stale_block_record.lifecycle = sml::EntityLifecycle::completed;
    actor_fixture::set_speed(stale_block_record, 0x42);
    actor_fixture::set_heading(stale_block_record, 3);
    stale_block_record.frame = {0x2C};
    sml::spawn_block_actor(expanded_lifts, sml::ActorKind::platform_source, {160, 111});
    const sml::Entity& fresh_block_actor = expanded_lifts.entities.entities[0];
    expect(fresh_block_actor.id != stale_block_id &&
           fresh_block_actor.actor == sml::ActorKind::platform_source &&
           fresh_block_actor.position == sml::Vec2i{160, 111} &&
           fresh_block_actor.speed == sml::Vec2i{} &&
           actor_fixture::heading(fresh_block_actor) == 0 &&
           fresh_block_actor.frame == sml::ActorFrameId{} && !fresh_block_actor.defeat_sequence);

    // Floating terrain coins disappear on contact but award on the next
    // step, sharing the same one-pending-award ownership as multi-coin blocks.
    sml::GameResources coin_resources = block_resources(0x2C);
    coin_resources.levels[0].columns[6].tiles[13] = 0xF4;
    sml::GameState floating_coin;
    sml::start_game(floating_coin, std::move(coin_resources));
    expect(sml::start_level(floating_coin, 0));
    sml::step_game(floating_coin, {.held = {.right = true}, .pressed = {}});
    expect(sml::tile_at(floating_coin.world, 6, 13) == 0x2C && floating_coin.session.coins == 0 &&
           floating_coin.pending_coin_award == 1);
    sml::step_game(floating_coin);
    expect(floating_coin.session.coins == 1 && floating_coin.pending_coin_award == 0);

    // Block contents occupy the original dedicated power-up slot. Mushroom
    // and flower actors promote through their distinct emergence programs.
    sml::GameState power_ups;
    sml::start_game(power_ups, block_resources(0x81, 0x28));
    expect(sml::start_level(power_ups, 0));
    sml::spawn_power_up(power_ups, power_ups.world.blocks[0]);
    expect(power_ups.power_up.active &&
           power_ups.power_up.kind == sml::ActorKind::mushroom_emerging);
    for (int tick = 0; tick < 160 && power_ups.power_up.kind != sml::ActorKind::mushroom; ++tick)
        sml::step_game(power_ups);
    expect(power_ups.power_up.active && power_ups.power_up.kind == sml::ActorKind::mushroom);

    power_ups.player.form = sml::PlayerForm::super;
    sml::spawn_power_up(power_ups, power_ups.world.blocks[0]);
    expect(power_ups.power_up.kind == sml::ActorKind::flower_growing);
    for (int tick = 0; tick < 24 && power_ups.power_up.kind != sml::ActorKind::flower; ++tick)
        sml::step_game(power_ups);
    expect(power_ups.power_up.active && power_ups.power_up.kind == sml::ActorKind::flower);

    // Heart collection queues its life for the next dispatcher step; stars
    // score immediately and start the four-step-gated invincibility counter.
    const std::uint8_t lives_before_heart = power_ups.session.lives;
    power_ups.power_up = {
        .active = true,
        .source = sml::ActorKind::heart_emerging,
        .kind = sml::ActorKind::heart,
        .speed = {},
        .movement = {},
        .position = {power_ups.player.position.x + 14, power_ups.player.position.y + 22},
    };
    sml::step_game(power_ups);
    expect(!power_ups.power_up.active && power_ups.pending_life_award == 1 &&
           power_ups.session.lives == lives_before_heart);
    sml::step_game(power_ups);
    expect(power_ups.session.lives == lives_before_heart + 1U);

    const std::uint32_t score_before_star = power_ups.session.score;
    power_ups.power_up = {
        .active = true,
        .source = sml::ActorKind::star_emerging,
        .kind = sml::ActorKind::star,
        .speed = {},
        .movement = {},
        .position = {power_ups.player.position.x + 14, power_ups.player.position.y + 22},
    };
    sml::step_game(power_ups);
    expect(!power_ups.power_up.active && power_ups.player.invulnerability != 0 &&
           power_ups.session.score == score_before_star + 1'000);

    // The terminating star song is the primary protection lifetime. It ends
    // on the same four-step gate as the fallback counter and restores normal
    // level music through a semantic event on the measured tick.
    sml::GameState star_duration;
    sml::start_game(star_duration, block_resources(0x2C));
    expect(sml::start_level(star_duration, 0));
    star_duration.power_up = {
        .active = true,
        .source = sml::ActorKind::star_emerging,
        .kind = sml::ActorKind::star,
        .speed = {},
        .movement = {},
        .position = {star_duration.player.position.x + 14, star_duration.player.position.y + 22},
    };
    sml::step_game(star_duration);
    expect(star_duration.player.invulnerability == 0xF7 &&
           star_duration.player.invincibility_song_ticks == 956);
    int protected_ticks = 1;
    while (star_duration.player.invulnerability != 0 && protected_ticks < 1'000) {
        sml::step_game(star_duration);
        ++protected_ticks;
    }
    expect(protected_ticks == 957 && star_duration.player.visible &&
           has_event(star_duration, sml::EventType::invincibility_ended, 0));

    // Offscreen retirement belongs only to Original streaming. Expanded
    // world items remain live independent of camera extent and zoom.
    sml::GameState original_item;
    sml::start_game(original_item, resources_with_spawns(0));
    expect(sml::start_level(original_item, 0));
    original_item.power_up = {.active = true,
                              .kind = sml::ActorKind::flower,
                              .speed = {},
                              .movement = {},
                              .position = {500, 80}};
    sml::step_game(original_item);
    expect(!original_item.power_up.active);
    sml::GameRules persistent_rules;
    persistent_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState persistent_item;
    sml::start_game(persistent_item, resources_with_spawns(0), persistent_rules);
    expect(sml::start_level(persistent_item, 0));
    persistent_item.power_up = {.active = true,
                                .kind = sml::ActorKind::flower,
                                .speed = {},
                                .movement = {},
                                .position = {500, 80}};
    sml::step_game(persistent_item);
    expect(persistent_item.power_up.active);

    // Fire Mario launches on the B-button edge. Original owns one active
    // projectile; the enhancement admits the second slot without changing
    // either projectile's deterministic 2-by-2 movement.
    sml::GameState superball;
    sml::start_game(superball, block_resources(0x2C));
    expect(sml::start_level(superball, 0));
    superball.player.form = sml::PlayerForm::fire;
    sml::step_game(superball, {.held = {.run = true}, .pressed = {.run = true}});
    expect(!superball.projectiles.superballs[0].active);
    sml::step_game(superball, {.held = {.powerball = true}, .pressed = {.powerball = true}});
    expect(superball.projectiles.superballs[0].active &&
           superball.projectiles.superballs[0].position.x == 54 &&
           !superball.projectiles.superballs[1].active);
    sml::step_game(superball, {.held = {.powerball = true}, .pressed = {.powerball = true}});
    expect(!superball.projectiles.superballs[1].active);

    sml::GameRules two_ball_rules = sml::enhanced_rules();
    sml::GameState two_balls;
    sml::start_game(two_balls, block_resources(0x2C), two_ball_rules);
    expect(sml::start_level(two_balls, 0));
    two_balls.player.form = sml::PlayerForm::fire;
    sml::step_game(two_balls, {.held = {.powerball = true}, .pressed = {.powerball = true}});
    sml::step_game(two_balls, {.held = {.powerball = true}, .pressed = {.powerball = true}});
    expect(two_balls.projectiles.superballs[0].active &&
           two_balls.projectiles.superballs[1].active);

    // A Superball consumes replacement column three and its actor score. The
    // projectile is removed only after a replacement or health hit succeeds.
    sml::GameState ball_hit;
    sml::start_game(ball_hit, actor_contact_resources({40, 100}, 0x11, {0, 0, 0, 0xFF, 0}));
    expect(sml::start_level(ball_hit, 0));
    ball_hit.entities.entities[0].lifecycle = sml::EntityLifecycle::active;
    ball_hit.entities.entities[0].bounds = actor_fixture::bounds(0x11);
    ball_hit.entities.entities[0].health = 0;
    ball_hit.entities.entities[0].original_slot = 0;
    ball_hit.entities.original.slots[0] = 0;
    ball_hit.projectiles.superballs[0] = {
        .active = true,
        .moving_right = true,
        .moving_up = false,
        .ttl = 0xFF,
        .position = {46, 114},
    };
    sml::step_superballs(ball_hit, {});
    expect(!ball_hit.projectiles.superballs[0].active &&
           ball_hit.entities.entities[0].lifecycle == sml::EntityLifecycle::defeated &&
           ball_hit.session.score == 100);

    // The optional reflection fix separates axes when both probes name the
    // same tile; Original retains its diagonal corner reversal.
    sml::GameState original_reflection;
    sml::start_game(original_reflection, block_resources(0x2C));
    expect(sml::start_level(original_reflection, 0));
    original_reflection.world.columns[5].tiles[10] = 0x60;
    original_reflection.projectiles.superballs[0] = {
        .active = true, .moving_right = true, .ttl = 10, .position = {46, 112}};
    sml::step_superballs(original_reflection, {});
    expect(!original_reflection.projectiles.superballs[0].moving_right &&
           original_reflection.projectiles.superballs[0].moving_up);
    sml::GameState fixed_reflection;
    sml::start_game(fixed_reflection, block_resources(0x2C), two_ball_rules);
    expect(sml::start_level(fixed_reflection, 0));
    fixed_reflection.world.columns[5].tiles[10] = 0x60;
    fixed_reflection.projectiles.superballs[0] = {
        .active = true, .moving_right = true, .ttl = 10, .position = {46, 112}};
    sml::step_superballs(fixed_reflection, {});
    expect(fixed_reflection.projectiles.superballs[0].moving_right &&
           fixed_reflection.projectiles.superballs[0].moving_up);

    // Adjacent solid tiles in the same row are also one continuous ceiling.
    // The fixed path reverses Y while preserving horizontal travel.
    sml::GameState adjacent_ceiling;
    sml::start_game(adjacent_ceiling, block_resources(0x2C), two_ball_rules);
    expect(sml::start_level(adjacent_ceiling, 0));
    adjacent_ceiling.world.columns[4].tiles[10] = 0x60;
    adjacent_ceiling.world.columns[5].tiles[10] = 0x60;
    adjacent_ceiling.projectiles.superballs[0] = {
        .active = true, .moving_right = true, .moving_up = true, .ttl = 10, .position = {45, 115}};
    sml::step_superballs(adjacent_ceiling, {});
    expect(adjacent_ceiling.projectiles.superballs[0].moving_right &&
           !adjacent_ceiling.projectiles.superballs[0].moving_up);

    // Two probes in one column describe one continuous wall. Only X reverses.
    sml::GameState adjacent_wall;
    sml::start_game(adjacent_wall, block_resources(0x2C), two_ball_rules);
    expect(sml::start_level(adjacent_wall, 0));
    adjacent_wall.world.columns[5].tiles[9] = 0x60;
    adjacent_wall.world.columns[5].tiles[10] = 0x60;
    adjacent_wall.projectiles.superballs[0] = {
        .active = true, .moving_right = true, .ttl = 10, .position = {46, 111}};
    sml::step_superballs(adjacent_wall, {});
    expect(!adjacent_wall.projectiles.superballs[0].moving_right &&
           !adjacent_wall.projectiles.superballs[0].moving_up);

    // Contacts separated across both tile axes are two distinct sides reached
    // in the same sequential X/Y step, so both directions reverse.
    sml::GameState true_corner;
    sml::start_game(true_corner, block_resources(0x2C), two_ball_rules);
    expect(sml::start_level(true_corner, 0));
    true_corner.world.columns[5].tiles[9] = 0x60;
    true_corner.world.columns[4].tiles[10] = 0x60;
    true_corner.projectiles.superballs[0] = {
        .active = true, .moving_right = true, .ttl = 10, .position = {45, 111}};
    sml::step_superballs(true_corner, {});
    expect(!true_corner.projectiles.superballs[0].moving_right &&
           true_corner.projectiles.superballs[0].moving_up);

    // A roaming actor's replacement death script is transient. It no longer
    // inherits territory reversals or bounces forever at Expanded Y bounds.
    sml::GameResources shell_resources = block_resources(0x2C);
    shell_resources.levels[0].spawns.push_back(
        {.id = {0, 0}, .actor = sml::ActorKind::nokobon, .position = {80, 104}});
    shell_resources.actors.resize(0x13);
    shell_resources.actors[0x04] = actor_fixture::actor({
        .id = 0x04,
        .dimensions = 0x11,
        .health = 0,
        .hit_replacements = {0, 0, 0, 0x12, 0},
        .commands = {},
    });
    shell_resources.actors[0x12] = actor_fixture::actor({
        .id = 0x12,
        .dimensions = 0x11,
        .commands = {},
    });
    sml::GameRules shell_rules = two_ball_rules;
    shell_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState shell_defeat;
    sml::start_game(shell_defeat, shell_resources, shell_rules);
    expect(sml::start_level(shell_defeat, 0));
    sml::Entity& shell = shell_defeat.entities.entities[0];
    shell.lifecycle = sml::EntityLifecycle::active;
    expect(shell.expanded_lifetime == sml::ExpandedLifetime::authored_persistent &&
           shell.territory.response == sml::TerritoryResponse::reverse &&
           sml::hit_actor_with_superball(shell_defeat, shell));
    expect(shell.actor == sml::ActorKind::unknown_12 &&
           shell.lifecycle == sml::EntityLifecycle::active &&
           shell.expanded_lifetime == sml::ExpandedLifetime::transient &&
           shell.territory.response == sml::TerritoryResponse::none);
    shell.position.y = 175;
    actor_fixture::set_speed(shell, 0x20);
    actor_fixture::set_heading(shell, 2);
    shell.duration = 1;
    sml::step_actors_after_contacts(shell_defeat);
    expect(shell.lifecycle == sml::EntityLifecycle::completed);

    // A live preset change reloads the encounter population instead of
    // reinterpreting a defeated actor or dynamic child under new rules.
    sml::GameState preset_change;
    sml::start_game(preset_change, shell_resources, shell_rules);
    expect(sml::start_level(preset_change, 0));
    preset_change.player.position = {321, 88};
    preset_change.session.score = 12'300;
    preset_change.camera.stream_x = 240.0F;
    preset_change.world.columns[0].tiles[0] = 0x2C;
    preset_change.entities.entities[0].actor = sml::ActorKind::unknown_12;
    preset_change.entities.entities[0].defeat_sequence = true;
    sml::Entity stale_child;
    stale_child.id = {preset_change.entities.next_dynamic_id++};
    stale_child.actor = sml::ActorKind::unknown_12;
    stale_child.lifecycle = sml::EntityLifecycle::active;
    preset_change.entities.entities.push_back(stale_child);
    preset_change.power_up.active = true;
    preset_change.projectiles.superballs[0].active = true;
    sml::GameRules changed_preset = shell_rules;
    changed_preset.behavior = sml::BehaviorPreset::original;
    changed_preset.enhancements = {};
    sml::apply_runtime_rules(preset_change, changed_preset);
    expect(preset_change.rules.behavior == sml::BehaviorPreset::original &&
           preset_change.entities.entities.size() == 1 &&
           preset_change.entities.entities[0].actor == sml::ActorKind::nokobon &&
           !preset_change.entities.entities[0].defeat_sequence &&
           preset_change.player.position == sml::Vec2i{321, 88} &&
           preset_change.session.score == 12'300 && preset_change.camera.stream_x == 240.0F &&
           preset_change.world.columns[0].tiles[0] == 0x2C && !preset_change.power_up.active &&
           !preset_change.projectiles.superballs[0].active);

    // Kumo/Bunbun-style defeat chains pass through support IDs before the
    // shared falling corpse. They remain one transient defeated instance and
    // cannot adopt actor 0D's authored persistent policy and bounce forever.
    sml::GameResources chained_resources = block_resources(0x2C);
    chained_resources.levels[0].spawns.push_back(
        {.id = {0, 0}, .actor = sml::ActorKind::kumo, .position = {80, 104}});
    chained_resources.actors.resize(0x16);
    chained_resources.actors[0x0D] = actor_fixture::actor({
        .id = 0x0D,
        .dimensions = 0x11,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    chained_resources.actors[0x0E] = actor_fixture::actor({
        .id = 0x0E,
        .dimensions = 0x11,
        .health = 0,
        .hit_replacements = {0, 0, 0, 0x0F, 0},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    chained_resources.actors[0x0F] = actor_fixture::actor({
        .id = 0x0F,
        .commands = {{.type = sml::ActorCommandType::transform, .value = 0x15}},
    });
    chained_resources.actors[0x15] = actor_fixture::actor({
        .id = 0x15,
        .commands = {{.type = sml::ActorCommandType::transform, .value = 0x0D}},
    });
    sml::GameState chained_defeat;
    sml::start_game(chained_defeat, std::move(chained_resources), shell_rules);
    expect(sml::start_level(chained_defeat, 0));
    sml::Entity& chained_actor = chained_defeat.entities.entities[0];
    chained_actor.lifecycle = sml::EntityLifecycle::active;
    expect(sml::hit_actor_with_superball(chained_defeat, chained_actor) &&
           chained_actor.actor == sml::ActorKind::kumo_stomped && chained_actor.defeat_sequence);
    sml::step_actors_after_contacts(chained_defeat);
    expect(chained_actor.actor == sml::ActorKind::unknown_0d && chained_actor.defeat_sequence &&
           chained_actor.expanded_lifetime == sml::ExpandedLifetime::transient &&
           chained_actor.territory.response == sml::TerritoryResponse::none);
    chained_actor.position.y = 176;
    chained_actor.speed = {};
    chained_actor.duration = 1;
    sml::step_actors_after_contacts(chained_defeat);
    expect(chained_actor.lifecycle == sml::EntityLifecycle::completed);

    // A genuinely recovering actor clears the defeated sequence when its
    // script returns to the authored actor ID and regains its reviewed policy.
    sml::GameResources recovery_resources = block_resources(0x2C);
    recovery_resources.levels[0].spawns.push_back(
        {.id = {0, 0}, .actor = sml::ActorKind::pionpi, .position = {80, 104}});
    recovery_resources.actors.resize(0x58);
    recovery_resources.actors[0x56] = actor_fixture::actor({
        .id = 0x56,
        .dimensions = 0x11,
        .health = 0,
        .hit_replacements = {0, 0, 0, 0x57, 0},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    recovery_resources.actors[0x57] = actor_fixture::actor({
        .id = 0x57,
        .commands = {{.type = sml::ActorCommandType::transform, .value = 0x56}},
    });
    sml::GameState recovery;
    sml::start_game(recovery, std::move(recovery_resources), shell_rules);
    expect(sml::start_level(recovery, 0));
    sml::Entity& recovering_actor = recovery.entities.entities[0];
    recovering_actor.lifecycle = sml::EntityLifecycle::active;
    expect(sml::hit_actor_with_superball(recovery, recovering_actor) &&
           recovering_actor.actor == sml::ActorKind::pionpi_stomped &&
           recovering_actor.defeat_sequence);
    sml::step_actors_after_contacts(recovery);
    expect(recovering_actor.actor == sml::ActorKind::pionpi && !recovering_actor.defeat_sequence &&
           recovering_actor.expanded_lifetime == sml::ExpandedLifetime::authored_persistent &&
           recovering_actor.territory.response == sml::TerritoryResponse::reverse);

    // Score saturation, coin rollover, life caps, and independent infinite
    // lives match the campaign-wide counter rules.
    sml::GameState counters;
    sml::start_game(counters, resources_with_spawns(0));
    expect(sml::start_level(counters, 0));
    counters.session.score = 999'950;
    counters.session.coins = 99;
    counters.session.lives = 98;
    sml::add_coin(counters);
    expect(counters.session.score == 999'999 && counters.session.coins == 0 &&
           counters.session.lives == 99 && counters.session.top_score == 999'999);
    counters.rules.infinite_lives = true;
    expect(!sml::lose_life(counters) && counters.session.lives == 99);

    // Spikes use the two post-floor foot probes. Small Mario enters the death
    // route; powered Mario enters the shrink and flashing protection route.
    sml::GameResources hazard_resources = block_resources(0x2C);
    hazard_resources.levels[0].columns[5].tiles[14] = 0xED;
    sml::GameState hazard;
    sml::start_game(hazard, hazard_resources);
    expect(sml::start_level(hazard, 0));
    sml::step_game(hazard);
    expect(hazard.phase == sml::GamePhase::player_dying &&
           hazard.death.cause == sml::DeathCause::hazard && !hazard.player.visible);
    sml::step_game(hazard);
    expect(hazard.death.stage == sml::DeathStage::falling && !hazard.player.visible);

    sml::GameState damaged;
    sml::start_game(damaged, hazard_resources);
    expect(sml::start_level(damaged, 0));
    damaged.player.form = sml::PlayerForm::super;
    sml::step_game(damaged);
    expect(damaged.phase == sml::GamePhase::playing &&
           damaged.player.power_transition == sml::PowerTransition::shrinking &&
           has_event(damaged, sml::EventType::player_damaged, 0));
    for (int tick = 0; tick < 80; ++tick)
        sml::step_game(damaged);
    expect(damaged.player.form == sml::PlayerForm::small &&
           damaged.player.power_transition == sml::PowerTransition::hurt);

    // A contact death exposes the same complete sequence as the native state
    // machine: 66 falling poses, 144 delay observations, and three staged
    // level-start steps before ordinary play resumes on tick 214.
    sml::GameState measured_death;
    sml::start_game(measured_death, block_resources(0x2C));
    expect(sml::start_level(measured_death, 0));
    measured_death.player.position.y = 112;
    sml::begin_player_death(measured_death, sml::DeathCause::contact);
    int falling_observations = 0;
    int restart_delay_observations = 0;
    int death_ticks = 0;
    for (; death_ticks < 240 && measured_death.phase != sml::GamePhase::playing; ++death_ticks) {
        sml::step_game(measured_death);
        falling_observations += measured_death.death.stage == sml::DeathStage::falling;
        restart_delay_observations += measured_death.death.stage == sml::DeathStage::restart_delay;
    }
    expect(falling_observations == 66 && restart_delay_observations == 144 && death_ticks == 214 &&
           measured_death.session.lives == 1);

    // A completed death consumes one spare life and reconstructs the stream
    // at the latest authored checkpoint. Zero spare lives routes to game over.
    sml::GameState restart;
    sml::start_game(restart, block_resources(0x2C));
    expect(sml::start_level(restart, 0));
    restart.world.checkpoint_x = 640;
    restart.camera.stream_x = 700.0F;
    restart.camera.x = 700.0F;
    restart.session.time = 271;
    restart.session.timer_divider = 9;
    restart.session.timer_warning = sml::TimerWarning::under_100;
    sml::begin_player_death(restart, sml::DeathCause::contact);
    restart.death.stage = sml::DeathStage::restart_delay;
    restart.death.timer = 0;
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::level_start && restart.session.lives == 2 &&
           restart.level_start.delay == 2 && restart.level_start.pending_life_loss &&
           restart.camera.stream_x == 700.0F);
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::level_start && restart.session.lives == 1 &&
           restart.level_start.delay == 1 && restart.world.checkpoint_x == 640 &&
           restart.camera.stream_x == 700.0F && restart.player.position.x == 734 &&
           !restart.player.grounded && restart.session.time == 271 &&
           restart.session.timer_divider == 9 &&
           restart.session.timer_warning == sml::TimerWarning::under_100);
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::level_start && restart.level_start.delay == 0 &&
           restart.camera.stream_x == 700.0F && restart.player.position.x == 734);
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::playing && restart.camera.stream_x == 640.0F &&
           restart.player.position.x == 674 &&
           has_event(restart, sml::EventType::level_started, 0) && restart.session.time == 400 &&
           restart.session.timer_divider == 40 && restart.session.timer_start_delay == 0 &&
           restart.session.timer_warning == sml::TimerWarning::none);

    // Expanded respawn initializes the selected presentation camera before
    // play resumes. SMW directional state cannot retain a stale pre-death
    // focus and wait for the first movement to repair the frame.
    sml::GameRules smw_respawn_rules;
    smw_respawn_rules.world = sml::WorldPolicy::expanded_persistent;
    smw_respawn_rules.view = sml::ViewLayout::expanded_follow;
    smw_respawn_rules.camera_follow = sml::CameraFollow::smw_directional;
    sml::GameState smw_respawn;
    sml::start_game(smw_respawn, resources_with_spawns(0), smw_respawn_rules);
    expect(sml::start_level(smw_respawn, 0));
    sml::configure_camera(smw_respawn.camera, smw_respawn.rules, 1'280, 720);
    smw_respawn.world.checkpoint_x = 640;
    smw_respawn.camera.stream_x = 700.0F;
    smw_respawn.camera.x = 700.0F;
    smw_respawn.camera.smw_focus_offset_x = -32;
    smw_respawn.camera.smw_bias = sml::CameraBias::right;
    sml::begin_player_death(smw_respawn, sml::DeathCause::contact);
    smw_respawn.death.stage = sml::DeathStage::restart_delay;
    smw_respawn.death.timer = 0;
    for (int tick = 0; tick < 4; ++tick)
        sml::step_game(smw_respawn);
    expect(smw_respawn.phase == sml::GamePhase::playing && smw_respawn.camera.stream_x == 640.0F &&
           smw_respawn.player.position.x == 674 && smw_respawn.camera.x == 546.0F &&
           smw_respawn.camera.smw_focus_offset_x == 0 &&
           smw_respawn.camera.smw_bias == sml::CameraBias::none);
    restart.session.lives = 0;
    sml::begin_player_death(restart, sml::DeathCause::contact);
    restart.death.stage = sml::DeathStage::restart_delay;
    restart.death.timer = 0;
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::level_start && restart.session.lives == 0);
    sml::step_game(restart);
    expect(restart.phase == sml::GamePhase::game_over &&
           has_event(restart, sml::EventType::game_over, 0));

    // Death rebuilds the complete authored encounter population in both world
    // policies. Expanded does not preserve defeated records or stale children
    // across a player respawn.
    sml::GameRules persistent_death_rules;
    persistent_death_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState persistent_death;
    sml::start_game(persistent_death, resources_with_spawns(1), persistent_death_rules);
    expect(sml::start_level(persistent_death, 0));
    const sml::EntityId defeated_id = persistent_death.entities.entities[0].id;
    persistent_death.entities.entities[0].lifecycle = sml::EntityLifecycle::defeated;
    sml::Entity stale_respawn_child = persistent_death.entities.entities[0];
    stale_respawn_child.id = {persistent_death.entities.next_dynamic_id++};
    stale_respawn_child.lifecycle = sml::EntityLifecycle::active;
    persistent_death.entities.entities.push_back(stale_respawn_child);
    persistent_death.power_up.active = true;
    persistent_death.projectiles.superballs[0].active = true;
    sml::begin_player_death(persistent_death, sml::DeathCause::pit);
    persistent_death.death.timer = 0;
    sml::step_game(persistent_death);
    sml::step_game(persistent_death);
    expect(persistent_death.entities.entities.size() == 1 &&
           persistent_death.entities.entities[0].id == defeated_id &&
           persistent_death.entities.entities[0].lifecycle == sml::EntityLifecycle::waiting &&
           !persistent_death.power_up.active && !persistent_death.projectiles.superballs[0].active);

    // An Expanded checkpoint overlap remains dormant until Mario leaves its
    // horizontal body span, preventing an immediate repeated-death loop.
    sml::GameState guarded_respawn;
    sml::start_game(guarded_respawn, actor_contact_resources({40, 116}, 0x11, {0, 0, 0xFF, 0, 0}),
                    persistent_death_rules);
    expect(sml::start_level(guarded_respawn, 0));
    sml::begin_player_death(guarded_respawn, sml::DeathCause::pit);
    guarded_respawn.death.timer = 0;
    for (int tick = 0; tick < 8 && guarded_respawn.phase != sml::GamePhase::playing; ++tick)
        sml::step_game(guarded_respawn);
    expect(guarded_respawn.phase == sml::GamePhase::playing &&
           guarded_respawn.entities.entities[0].lifecycle == sml::EntityLifecycle::waiting &&
           guarded_respawn.entities.entities[0].respawn_guarded);
    sml::step_game(guarded_respawn);
    expect(guarded_respawn.phase == sml::GamePhase::playing &&
           guarded_respawn.entities.entities[0].lifecycle == sml::EntityLifecycle::waiting);
    guarded_respawn.player.position.x = 80;
    sml::step_game(guarded_respawn);
    expect(guarded_respawn.entities.entities[0].lifecycle == sml::EntityLifecycle::active &&
           !guarded_respawn.entities.entities[0].respawn_guarded);

    sml::GameState original_death;
    sml::start_game(original_death, resources_with_spawns(1));
    expect(sml::start_level(original_death, 0));
    original_death.entities.entities[0].lifecycle = sml::EntityLifecycle::defeated;
    sml::begin_player_death(original_death, sml::DeathCause::pit);
    original_death.death.timer = 0;
    sml::step_game(original_death);
    sml::step_game(original_death);
    expect(original_death.entities.entities[0].lifecycle == sml::EntityLifecycle::waiting);

    // Boundary goals enter the fixed gate and time-to-score conversion, then
    // install the next immutable level without rebuilding campaign content.
    sml::GameResources completion_resources;
    sml::LevelResource first = block_resources(0x2C).levels.front();
    first.goals.push_back({
        .kind = sml::GoalKind::level_boundary,
        .position = {50, 0},
    });
    sml::LevelResource second = first;
    second.index = 1;
    completion_resources.levels = {first, second};
    sml::GameState completion;
    sml::start_game(completion, completion_resources);
    expect(sml::start_level(completion, 0));
    sml::step_game(completion, {.held = {.right = true}, .pressed = {}});
    expect(completion.phase == sml::GamePhase::level_complete);
    completion.completion.stage = sml::CompletionStage::score_countdown;
    completion.completion.timer = 0;
    completion.session.time = 2;
    completion.camera.stream_x = 200.0F;
    completion.camera.x = 200.0F;
    completion.player.position.x = 260;
    completion.player.form = sml::PlayerForm::super;
    const std::uint32_t completion_score = completion.session.score;
    for (int tick = 0; tick < 50 && completion.phase != sml::GamePhase::level_start; ++tick)
        sml::step_game(completion);
    expect(completion.phase == sml::GamePhase::level_start && completion.session.level == 1 &&
           completion.session.score == completion_score + 20 &&
           completion.camera.stream_x == 200.0F && completion.player.position.x == 260 &&
           completion.player.form == sml::PlayerForm::super && completion.session.time == 0 &&
           has_event(completion, sml::EventType::level_prepared, 1));
    sml::step_game(completion);
    expect(completion.level_start.delay == 1 && completion.camera.stream_x == 200.0F &&
           completion.player.position.x == 234 && !completion.player.grounded &&
           completion.player.form == sml::PlayerForm::super);
    sml::step_game(completion);
    expect(completion.level_start.delay == 0 && completion.camera.stream_x == 200.0F &&
           completion.player.position.x == 234);
    sml::step_game(completion);
    expect(completion.phase == sml::GamePhase::playing && completion.camera.stream_x == 0.0F &&
           completion.player.position.x == 34 && completion.session.time == 400 &&
           completion.session.timer_divider == 40 && completion.session.timer_start_delay == 0 &&
           has_event(completion, sml::EventType::level_started, 1));

    // Boss switches branch before ordinary floor snapping. Stable powered
    // Mario survives the handoff, transitional power collapses to small, and
    // an airborne contact retains its falling state.
    sml::GameResources boss_switch_resources = block_resources(0x2C);
    boss_switch_resources.levels[0].index = 2;
    boss_switch_resources.levels[0].columns[5].tiles[14] = 0xE1;

    sml::GameState boss_switch;
    sml::start_game(boss_switch, boss_switch_resources);
    expect(sml::start_level(boss_switch, 2));
    boss_switch.player.form = sml::PlayerForm::super;
    sml::step_game(boss_switch);
    expect(boss_switch.phase == sml::GamePhase::level_complete &&
           boss_switch.completion.stage == sml::CompletionStage::gate &&
           boss_switch.player.form == sml::PlayerForm::super);

    sml::GameState transitional_switch;
    sml::start_game(transitional_switch, boss_switch_resources);
    expect(sml::start_level(transitional_switch, 2));
    transitional_switch.player.power_transition = sml::PowerTransition::growing;
    transitional_switch.player.power_transition_ticks = 0x30;
    transitional_switch.player.pose = sml::PlayerPose::walk_three;
    sml::step_game(transitional_switch);
    expect(transitional_switch.phase == sml::GamePhase::level_complete &&
           transitional_switch.player.form == sml::PlayerForm::small &&
           transitional_switch.player.power_transition == sml::PowerTransition::none &&
           transitional_switch.player.pose == sml::PlayerPose::standing);

    sml::GameState airborne_switch;
    sml::start_game(airborne_switch, boss_switch_resources);
    expect(sml::start_level(airborne_switch, 2));
    airborne_switch.player.position.y = 108;
    airborne_switch.player.jump = sml::JumpPhase::falling;
    airborne_switch.player.grounded = false;
    sml::step_game(airborne_switch);
    expect(airborne_switch.phase == sml::GamePhase::level_complete &&
           airborne_switch.player.jump == sml::JumpPhase::falling &&
           !airborne_switch.player.grounded);

    // World-boss completion converts every live actor at the score-countdown
    // boundary, preserving its remaining wait state, then keeps dispatching
    // the converted explosion scripts during countdown.
    sml::GameResources boss_actor_resources = boss_switch_resources;
    boss_actor_resources.actors.resize(0x28);
    boss_actor_resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .dimensions = 0x33,
        .health = 0xC4,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 3}},
    });
    boss_actor_resources.actors[0x27] = actor_fixture::actor({
        .id = 0x27,
        .commands =
            {
                {.type = sml::ActorCommandType::sprite, .value = 0x14},
                {.type = sml::ActorCommandType::wait, .value = 6},
            },
    });
    sml::GameState boss_explosion;
    sml::start_game(boss_explosion, std::move(boss_actor_resources));
    expect(sml::start_level(boss_explosion, 2));
    sml::Entity boss_actor;
    boss_actor.id = {100};
    boss_actor.actor = sml::actor_kind(1);
    boss_actor.authored_actor = sml::actor_kind(1);
    boss_actor.lifecycle = sml::EntityLifecycle::active;
    boss_actor.position = {100, 80};
    boss_actor.authored_position = boss_actor.position;
    boss_actor.bounds = actor_fixture::bounds(0x33);
    boss_actor.health = 4;
    boss_actor.reward = sml::ScoreKind::points_5000;
    boss_explosion.entities.entities.push_back(boss_actor);
    sml::step_game(boss_explosion);
    expect(boss_explosion.entities.entities[0].duration == 2);
    boss_explosion.completion.timer = 1;
    sml::step_game(boss_explosion);
    expect(boss_explosion.completion.stage == sml::CompletionStage::score_countdown &&
           boss_explosion.entities.entities[0].actor == sml::ActorKind::explosion &&
           boss_explosion.entities.entities[0].duration == 2 &&
           boss_explosion.entities.entities[0].bounds == actor_fixture::bounds(0x33) &&
           boss_explosion.entities.entities[0].health == 4 &&
           boss_explosion.entities.entities[0].reward == sml::ScoreKind::points_5000 &&
           has_event(boss_explosion, sml::EventType::explosion_requested, 0));
    sml::step_game(boss_explosion);
    expect(boss_explosion.entities.entities[0].duration == 1);

    sml::GameState original_conversion;
    sml::start_game(original_conversion, completion_resources);
    expect(sml::start_level(original_conversion, 0));
    original_conversion.phase = sml::GamePhase::level_complete;
    original_conversion.completion.stage = sml::CompletionStage::score_countdown;
    original_conversion.session.time = 12;
    sml::step_game(original_conversion);
    expect(original_conversion.session.time == 11 && original_conversion.session.score == 10);

    sml::GameState fast_conversion;
    sml::start_game(fast_conversion, completion_resources, sml::enhanced_rules());
    expect(sml::start_level(fast_conversion, 0));
    fast_conversion.phase = sml::GamePhase::level_complete;
    fast_conversion.completion.stage = sml::CompletionStage::score_countdown;
    fast_conversion.session.time = 12;
    sml::step_game(fast_conversion);
    expect(fast_conversion.session.time == 2 && fast_conversion.session.score == 100);

    // Upper exits enter the four-floor bonus state. Ladder zero carries a
    // floor-one Mario upward to prize row zero, awards one life, and hands the
    // preserved powered form to the next level.
    sml::GameState bonus;
    sml::start_game(bonus, campaign_resources());
    expect(sml::start_level(bonus, 0));
    bonus.player.form = sml::PlayerForm::super;
    bonus.player.position.y = 50;
    bonus.bonus.prize_rotation = 0;
    bonus.bonus.start_floor = 1;
    bonus.bonus.setup_override = true;
    bonus.completion = {.stage = sml::CompletionStage::delay, .timer = 0};
    bonus.phase = sml::GamePhase::level_complete;
    sml::step_game(bonus);
    expect(bonus.completion.stage == sml::CompletionStage::bonus &&
           bonus.bonus.stage == sml::BonusStage::setup);
    sml::step_game(bonus);
    sml::step_game(bonus);
    sml::step_game(bonus);
    expect(bonus.bonus.stage == sml::BonusStage::waiting && bonus.bonus.player_floor == 1 &&
           bonus.bonus.prizes[0] == sml::BonusPrize::one_life);
    for (int tick = 0; tick < 4; ++tick)
        sml::step_game(bonus);
    expect(bonus.bonus.stage == sml::BonusStage::waiting && bonus.bonus.ladder_status == 1);
    sml::step_game(bonus, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(bonus.bonus.stage == sml::BonusStage::walking && bonus.bonus.selected_ladder == 0);
    for (int tick = 0; tick < 1'000 && bonus.phase != sml::GamePhase::level_start; ++tick)
        sml::step_game(bonus);
    expect(bonus.session.level == 1 && bonus.phase == sml::GamePhase::level_start &&
           bonus.session.lives == 3 && bonus.player.form == sml::PlayerForm::super);
    sml::step_game(bonus);
    sml::step_game(bonus);
    sml::step_game(bonus);
    expect(bonus.phase == sml::GamePhase::playing);

    // A flower upgrades an unpowered result in either preset. Rev A's empty
    // duplicate result remains available in Original; Enhanced converts that
    // visibly selected flower to one life.
    sml::GameState flower;
    flower.player.form = sml::PlayerForm::super;
    flower.bonus.stage = sml::BonusStage::award;
    flower.bonus.prizes[0] = sml::BonusPrize::flower;
    flower.bonus.player_floor = 0;
    flower.bonus.animation_timer = 0;
    sml::step_bonus(flower, {});
    expect(flower.bonus.award_stage == sml::BonusAwardStage::flower &&
           flower.bonus.flower_animation_step == 0);
    for (int tick = 0; tick < 100 && flower.player.form != sml::PlayerForm::fire; ++tick)
        sml::step_bonus(flower, {});
    expect(flower.player.form == sml::PlayerForm::fire);

    sml::GameState original_duplicate;
    original_duplicate.player.form = sml::PlayerForm::fire;
    original_duplicate.bonus.stage = sml::BonusStage::award;
    original_duplicate.bonus.prizes[0] = sml::BonusPrize::flower;
    sml::step_bonus(original_duplicate, {});
    expect(original_duplicate.bonus.award_stage == sml::BonusAwardStage::hold &&
           original_duplicate.session.lives == 2);

    sml::GameState enhanced_duplicate;
    enhanced_duplicate.rules = sml::enhanced_rules();
    enhanced_duplicate.player.form = sml::PlayerForm::fire;
    enhanced_duplicate.bonus.stage = sml::BonusStage::award;
    enhanced_duplicate.bonus.prizes[0] = sml::BonusPrize::flower;
    enhanced_duplicate.bonus.animation_timer = 0;
    sml::step_bonus(enhanced_duplicate, {});
    for (int tick = 0; tick < 100 && enhanced_duplicate.session.lives == 2; ++tick)
        sml::step_bonus(enhanced_duplicate, {});
    expect(enhanced_duplicate.session.lives == 3);

    // A fresh title-start level waits twelve steps, then decrements once per
    // exact forty-step timer subdivision and publishes threshold state.
    counters.session.time = 101;
    counters.session.timer_start_delay = 12;
    counters.session.timer_divider = 40;
    for (int tick = 0; tick < 51; ++tick)
        sml::step_timer(counters);
    expect(counters.session.time == 101);
    sml::step_timer(counters);
    expect(counters.session.time == 100 &&
           counters.session.timer_warning == sml::TimerWarning::under_100);

    // Reaching zero exposes warning flag 3 for one complete gameplay frame.
    // TIME UP is latched at the next main-loop boundary and immediately runs
    // the pre-death dispatcher once.
    sml::GameState timeout;
    sml::start_game(timeout, block_resources(0x2C));
    expect(sml::start_level(timeout, 0));
    timeout.session.time = 1;
    timeout.session.timer_start_delay = 0;
    timeout.session.timer_divider = 1;
    sml::step_game(timeout);
    expect(timeout.phase == sml::GamePhase::playing && timeout.session.time == 0 &&
           timeout.session.timer_warning == sml::TimerWarning::expired);
    sml::step_game(timeout);
    expect(timeout.phase == sml::GamePhase::player_dying &&
           timeout.death.cause == sml::DeathCause::time_up &&
           timeout.death.stage == sml::DeathStage::falling &&
           timeout.session.timer_warning == sml::TimerWarning::timeout);

    // Pit state samples the pre-motion anchor. The first three-pixel fall
    // crosses into the band; the following frame falls once more before the
    // direct restart state becomes observable.
    sml::GameState pit;
    sml::start_game(pit, block_resources(0x2C));
    expect(sml::start_level(pit, 0));
    pit.player.position = {64, 156};
    pit.player.grounded = false;
    sml::step_game(pit);
    expect(pit.phase == sml::GamePhase::playing && pit.player.position.y + 22 == 0xB5);
    sml::step_game(pit);
    expect(pit.phase == sml::GamePhase::player_dying && pit.death.cause == sml::DeathCause::pit &&
           pit.death.stage == sml::DeathStage::restart_delay &&
           pit.player.position.y + 22 == 0xB8 && pit.death.sprite_y == 0xAF && pit.player.visible);
    int pit_restart_ticks = 0;
    while (pit.phase != sml::GamePhase::playing && pit_restart_ticks < 160) {
        sml::step_game(pit);
        ++pit_restart_ticks;
    }
    expect(pit_restart_ticks == 147 && pit.session.lives == 1 &&
           pit.player.position == sml::Vec2i{34, 112});
    return 0;
}
