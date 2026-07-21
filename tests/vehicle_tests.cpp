#include "actor_fixtures.hpp"
#include "game/encounter.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdlib>

namespace {

void expect(bool condition) {
    if (!condition)
        std::abort();
}

sml::LevelResource vehicle_level(std::uint8_t index) {
    sml::LevelResource level;
    level.index = index;
    level.world = static_cast<std::uint8_t>(index / 3U + 1U);
    level.columns.resize(40);
    for (sml::AuthoredColumn& column : level.columns)
        column.tiles.fill(0x2C);
    return level;
}

sml::GameResources vehicle_resources() {
    return {
        .levels = {vehicle_level(5), vehicle_level(11)},
        .actors = {},
        .demos = {},
    };
}

std::size_t active_shots(const sml::GameState& game) {
    return static_cast<std::size_t>(std::ranges::count_if(
        game.vehicle.projectiles, [](const sml::VehicleProjectile& shot) { return shot.active; }));
}

const sml::VehicleProjectile& first_shot(const sml::GameState& game) {
    const auto found = std::ranges::find_if(
        game.vehicle.projectiles, [](const sml::VehicleProjectile& shot) { return shot.active; });
    expect(found != game.vehicle.projectiles.end());
    return *found;
}

bool has_event(const sml::GameState& game, sml::EventType type) {
    return std::ranges::any_of(game.events.items,
                               [type](const sml::GameEvent& event) { return event.type == type; });
}

void hold(sml::GameState& game, sml::Buttons buttons, int ticks) {
    for (int tick = 0; tick < ticks; ++tick)
        sml::step_game(game, {.held = buttons, .pressed = tick == 0 ? buttons : sml::Buttons{}});
}

sml::GameResources boss_resources(std::uint8_t health = 0) {
    sml::GameResources resources;
    sml::LevelResource level = vehicle_level(11);
    level.spawns.push_back({
        .id = {11, 0},
        .actor = sml::ActorKind::tatanga,
        .progress = 0,
        .position = {44, 140},
    });
    resources.levels.push_back(std::move(level));
    resources.actors.resize(0x62);
    for (std::size_t index = 0; index < resources.actors.size(); ++index)
        resources.actors[index].kind = sml::actor_kind(static_cast<std::uint8_t>(index));
    resources.actors[0x60] = actor_fixture::actor({
        .id = 0x60,
        .dimensions = 0x24,
        .health = health,
        .hit_replacements = {0, 0, 0, 0, 0x61},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    resources.actors[0x61] = actor_fixture::actor({
        .id = 0x61,
        .dimensions = 0x24,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    return resources;
}

sml::GameResources contact_resources() {
    sml::GameResources resources;
    resources.levels.push_back(vehicle_level(5));
    resources.actors.push_back(actor_fixture::actor({
        .id = 0,
        .dimensions = 0x11,
        .health = 0x40,
        .hit_replacements = {0, 0, 0xFF, 0, 0},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    }));
    return resources;
}

void install_contact(sml::GameState& game) {
    sml::Entity entity;
    entity.id = {0x8000'0000U};
    entity.actor = sml::ActorKind::chibibo;
    entity.authored_actor = sml::ActorKind::chibibo;
    entity.lifecycle = sml::EntityLifecycle::active;
    entity.authored_position = {40, 112};
    entity.position = {40, 112};
    sml::initialize_entity(entity, game.resources.actors);
    game.entities.entities.push_back(entity);
}

sml::GameResources projectile_target_resources(std::uint8_t replacement) {
    sml::GameResources resources;
    resources.levels.push_back(vehicle_level(5));
    resources.actors.resize(2);
    resources.actors[0] = actor_fixture::actor({
        .id = 0,
        .dimensions = 0x14,
        .hit_replacements = {0, 0, 0, 0, replacement},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .dimensions = 0x14,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    return resources;
}

void install_projectile_target(sml::GameState& game) {
    sml::Entity entity;
    entity.id = {0x8000'0000U};
    entity.actor = sml::ActorKind::chibibo;
    entity.authored_actor = sml::ActorKind::chibibo;
    entity.lifecycle = sml::EntityLifecycle::active;
    entity.authored_position = {44, 140};
    entity.position = entity.authored_position;
    sml::initialize_entity(entity, game.resources.actors);
    game.entities.entities.push_back(entity);
}

} // namespace

int main() {
    sml::GameState marine;
    sml::start_game(marine, vehicle_resources());
    expect(sml::start_level(marine, 5));
    expect(marine.vehicle.mode == sml::VehicleMode::marine_pop);
    expect(sml::encounter_policy(marine).kind == sml::EncounterKind::vehicle_autoscroll &&
           sml::encounter_policy(marine).stream == sml::StreamDriver::vehicle_autoscroll);
    expect(marine.player.position.x == 34 && marine.player.position.y == 112);

    sml::GameState sky;
    sml::start_game(sky, vehicle_resources());
    expect(sml::start_level(sky, 11));
    expect(sky.vehicle.mode == sml::VehicleMode::sky_pop);

    // The ROM controller advances its 160-pixel stream every other tick and
    // moves the vehicle with it when the entering terrain is passable.
    const int initial_screen_x = marine.player.position.x;
    sml::step_game(marine);
    expect(marine.camera.stream_x == 0.0F);
    sml::step_game(marine);
    expect(marine.camera.stream_x == 1.0F);
    expect(marine.player.position.x - static_cast<int>(marine.camera.stream_x) == initial_screen_x);

    // Autoscroll still advances when the entering column is solid, but the
    // vehicle cannot follow it and is pushed one pixel left on screen.
    sml::GameState blocked_scroll;
    sml::start_game(blocked_scroll, vehicle_resources());
    expect(sml::start_level(blocked_scroll, 5));
    sml::step_game(blocked_scroll);
    expect(sml::set_tile(blocked_scroll.world, 6, 13, 0x60));
    sml::step_game(blocked_scroll, {.held = {.right = true}, .pressed = {}});
    expect(blocked_scroll.camera.stream_x == 1.0F && blocked_scroll.player.position.x == 34 &&
           blocked_scroll.player.position.x - static_cast<int>(blocked_scroll.camera.stream_x) ==
               33);

    // The scripted stream and vehicle anchor both stop at the last complete
    // native viewport; repeated controller ticks cannot drift either value.
    sml::GameState final_view;
    sml::start_game(final_view, vehicle_resources());
    expect(sml::start_level(final_view, 5));
    final_view.camera.stream_x = 160.0F;
    final_view.camera.x = 160.0F;
    final_view.player.position.x = 194;
    hold(final_view, {}, 8);
    expect(final_view.camera.stream_x == 160.0F && final_view.player.position.x == 194);

    // Player steering cannot accelerate the scripted stream. Forty held-right
    // ticks still produce exactly twenty autoscroll pixels while the vehicle
    // advances independently inside that viewport.
    sml::GameState scripted_scroll;
    sml::start_game(scripted_scroll, vehicle_resources());
    expect(sml::start_level(scripted_scroll, 5));
    hold(scripted_scroll, {.right = true}, 40);
    expect(scripted_scroll.camera.stream_x == 20.0F &&
           scripted_scroll.player.position.x - static_cast<int>(scripted_scroll.camera.stream_x) ==
               74);

    // Directional clamps use the original hardware-biased vehicle anchor.
    hold(marine, {.up = true}, 128);
    expect(marine.player.position.y + 22 == 0x2F);
    hold(marine, {.down = true}, 128);
    expect(marine.player.position.y + 22 == 0x94);
    hold(marine, {.left = true}, 128);
    expect(marine.player.position.x - static_cast<int>(marine.camera.stream_x) + 16 == 0x0E);
    hold(marine, {.right = true}, 160);
    expect(marine.player.position.x - static_cast<int>(marine.camera.stream_x) + 16 == 0xA0);

    // The asymmetric ROM probes are significant: the first Down probe treats
    // an exit as a wall, the second completes, Up only blocks, and Right can
    // complete from its leading lower probe.
    sml::GameState blocked_down;
    sml::start_game(blocked_down, vehicle_resources());
    expect(sml::start_level(blocked_down, 5));
    blocked_down.player.position = {38, 80};
    expect(sml::set_tile(blocked_down.world, 5, 10, 0xE1));
    sml::step_game(blocked_down, {.held = {.down = true}, .pressed = {}});
    expect(blocked_down.phase == sml::GamePhase::playing && blocked_down.player.position.y == 80);

    sml::GameState completing_down;
    sml::start_game(completing_down, vehicle_resources());
    expect(sml::start_level(completing_down, 5));
    completing_down.player.position = {38, 80};
    expect(sml::set_tile(completing_down.world, 6, 10, 0xE1));
    sml::step_game(completing_down, {.held = {.down = true}, .pressed = {}});
    expect(completing_down.phase == sml::GamePhase::level_complete);

    sml::GameState blocked_up;
    sml::start_game(blocked_up, vehicle_resources());
    expect(sml::start_level(blocked_up, 5));
    blocked_up.player.position = {38, 80};
    expect(sml::set_tile(blocked_up.world, 6, 8, 0xE1));
    sml::step_game(blocked_up, {.held = {.up = true}, .pressed = {}});
    expect(blocked_up.phase == sml::GamePhase::playing && blocked_up.player.position.y == 80);

    sml::GameState completing_right;
    sml::start_game(completing_right, vehicle_resources());
    expect(sml::start_level(completing_right, 5));
    expect(sml::set_tile(completing_right.world, 6, 13, 0x83));
    sml::step_game(completing_right, {.held = {.right = true}, .pressed = {}});
    expect(completing_right.phase == sml::GamePhase::level_complete);

    // Marine Pop permits held fire, has three slots, and starts another shot
    // only after the exact 13-tick cooldown expires.
    sml::GameState firing;
    sml::start_game(firing, vehicle_resources());
    expect(sml::start_level(firing, 5));
    sml::step_game(firing, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(active_shots(firing) == 1);
    const int first_x = first_shot(firing).screen_x;
    sml::step_game(firing, {.held = {.jump = true}, .pressed = {}});
    expect(first_shot(firing).screen_x == first_x + 2);
    for (int tick = 0; tick < 11; ++tick)
        sml::step_game(firing, {.held = {.jump = true}, .pressed = {}});
    expect(active_shots(firing) == 1);
    sml::step_game(firing, {.held = {.jump = true}, .pressed = {}});
    expect(active_shots(firing) == 2);

    sml::GameState faithful_limit;
    sml::start_game(faithful_limit, vehicle_resources());
    expect(sml::start_level(faithful_limit, 5));
    for (std::size_t slot = 0; slot < 3; ++slot)
        faithful_limit.vehicle.projectiles[slot].active = true;
    sml::step_game(faithful_limit, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(active_shots(faithful_limit) == 3);

    sml::GameState extended_limit;
    sml::start_game(extended_limit, vehicle_resources(), sml::enhanced_rules());
    expect(sml::start_level(extended_limit, 5));
    for (std::size_t slot = 0; slot < 3; ++slot)
        extended_limit.vehicle.projectiles[slot].active = true;
    sml::step_game(extended_limit, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(active_shots(extended_limit) == 4);
    extended_limit.rules.enhancements.extended_vehicle_projectiles = false;
    sml::step_game(extended_limit);
    expect(active_shots(extended_limit) == 3);

    sml::GameState firing_left;
    sml::start_game(firing_left, vehicle_resources());
    expect(sml::start_level(firing_left, 5));
    const int firing_anchor = firing_left.player.position.x + 16;
    sml::step_game(firing_left, {.held = {.left = true, .jump = true}, .pressed = {.jump = true}});
    expect(first_shot(firing_left).facing_left &&
           first_shot(firing_left).screen_x == firing_anchor - 10 &&
           first_shot(firing_left).y == firing_left.player.position.y + 20);

    // Vehicle probes collect terrain coins through the ordinary delayed award
    // path, so score and coin count change on the following game update.
    sml::GameState coin;
    sml::start_game(coin, vehicle_resources());
    expect(sml::start_level(coin, 5));
    expect(sml::set_tile(coin.world, 6, 13, 0xF4));
    sml::step_game(coin, {.held = {.right = true}, .pressed = {}});
    expect(sml::tile_at(coin.world, 6, 13) == 0x2C && coin.session.coins == 0);
    sml::step_game(coin);
    expect(coin.session.coins == 1 && coin.session.score == 100);

    // Shots use stream-relative world terrain and the same authored block
    // contents as ordinary Mario. There is no vehicle-only block catalog.
    sml::GameState block;
    sml::start_game(block, vehicle_resources());
    expect(sml::start_level(block, 5));
    block.world.blocks.push_back({
        .authored =
            {.column = 6, .row = 13, .tile = 0x80, .content = actor_fixture::block_content(0x28)},
    });
    expect(sml::set_tile(block.world, 6, 13, 0x80));
    sml::step_game(block, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(active_shots(block) == 1);
    sml::step_game(block);
    expect(active_shots(block) == 0 && sml::tile_at(block.world, 6, 13) == 0x2C &&
           !block.pending_block_break.has_value() && block.item_effects.block_fragments[0].active &&
           block.power_up.active && block.power_up.source == sml::ActorKind::mushroom_emerging &&
           block.session.score == 50);

    // A zero projectile replacement is true immunity: the actor, shot, score,
    // and stomp-chain bookkeeping all remain untouched.
    sml::GameState immune;
    sml::start_game(immune, projectile_target_resources(0));
    expect(sml::start_level(immune, 5));
    install_projectile_target(immune);
    sml::step_game(immune, {.held = {.jump = true}, .pressed = {.jump = true}});
    sml::step_game(immune, {.held = {.jump = true}, .pressed = {}});
    expect(immune.entities.entities.back().lifecycle == sml::EntityLifecycle::active &&
           immune.entities.entities.back().actor == sml::ActorKind::chibibo &&
           active_shots(immune) == 1 && immune.session.score == 0 &&
           immune.combat.stomp_chain == 0 && immune.combat.stomp_chain_timer == 0);

    // Vehicle kills always use the actor's base health score. They transform
    // through hit slot four without entering the ordinary stomp chain.
    sml::GameState base_score;
    sml::start_game(base_score, projectile_target_resources(1));
    expect(sml::start_level(base_score, 5));
    install_projectile_target(base_score);
    sml::step_game(base_score, {.held = {.jump = true}, .pressed = {.jump = true}});
    sml::step_game(base_score, {.held = {.jump = true}, .pressed = {}});
    expect(base_score.entities.entities.back().actor == sml::ActorKind::chibibo_stomped &&
           base_score.session.score == 100 && base_score.combat.stomp_chain == 0 &&
           base_score.combat.stomp_chain_timer == 0 && active_shots(base_score) == 0);

    // Generic solid terrain consumes a shot without mutating the tile or
    // producing a block reward.
    sml::GameState solid_shot;
    sml::start_game(solid_shot, vehicle_resources());
    expect(sml::start_level(solid_shot, 5));
    sml::step_game(solid_shot, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(sml::set_tile(solid_shot.world, 6, 13, 0x60));
    sml::step_game(solid_shot, {.held = {.jump = true}, .pressed = {}});
    expect(active_shots(solid_shot) == 0 && sml::tile_at(solid_shot.world, 6, 13) == 0x60 &&
           solid_shot.session.score == 0);

    // Original retains the cartridge's stuck vehicle damage transition.
    // Enhanced opts into recovery without changing the level or actor model.
    sml::GameState original_damage;
    sml::start_game(original_damage, contact_resources());
    expect(sml::start_level(original_damage, 5));
    original_damage.player.form = sml::PlayerForm::fire;
    install_contact(original_damage);
    sml::step_game(original_damage);
    expect(original_damage.player.power_transition == sml::PowerTransition::shrinking &&
           original_damage.player.power_transition_ticks == 0x50);
    original_damage.entities.entities.back().lifecycle = sml::EntityLifecycle::completed;
    for (int tick = 0; tick < 150; ++tick)
        sml::step_game(original_damage);
    expect(original_damage.player.power_transition == sml::PowerTransition::shrinking &&
           original_damage.player.power_transition_ticks == 0x50);

    sml::GameState fixed_damage;
    sml::start_game(fixed_damage, contact_resources(), sml::enhanced_rules());
    expect(sml::start_level(fixed_damage, 5));
    fixed_damage.player.form = sml::PlayerForm::fire;
    install_contact(fixed_damage);
    sml::step_game(fixed_damage);
    fixed_damage.entities.entities.back().lifecycle = sml::EntityLifecycle::completed;
    for (int tick = 0; tick < 150; ++tick)
        sml::step_game(fixed_damage);
    expect(fixed_damage.player.form == sml::PlayerForm::small &&
           fixed_damage.player.power_transition == sml::PowerTransition::none);

    // A lethal contact records the post-scroll vehicle anchor, then lets this
    // controller finish steering and actor/item work before death is exposed.
    sml::GameState deferred_damage;
    sml::start_game(deferred_damage, contact_resources());
    expect(sml::start_level(deferred_damage, 5));
    install_contact(deferred_damage);
    sml::step_game(deferred_damage, {.held = {.right = true}, .pressed = {}});
    expect(deferred_damage.phase == sml::GamePhase::player_dying &&
           deferred_damage.death.cause == sml::DeathCause::contact &&
           deferred_damage.player.position.x == 35 && deferred_damage.death.sprite_y == 134);

    // Presentation width cannot alter the faithful stream or controller.
    sml::GameRules wide_rules = sml::original_rules();
    wide_rules.world = sml::WorldPolicy::expanded_persistent;
    wide_rules.view = sml::ViewLayout::fullscreen;
    wide_rules.zoom = 0.5F;
    sml::GameState wide;
    sml::start_game(wide, vehicle_resources(), wide_rules);
    sml::configure_camera(wide.camera, wide.rules, 1920, 1080);
    expect(sml::start_level(wide, 5));
    sml::configure_camera(wide.camera, wide.rules, 1920, 1080);
    sml::step_game(wide);
    sml::step_game(wide);
    expect(wide.camera.stream_x == 1.0F && wide.camera.logical_width == 3840);

    // Expanded vehicle steering uses the visible decoded stage intersection,
    // not the embedded 160-pixel controller clamps. At the final view Marine
    // Pop can reach both visible world edges without triggering the old kill.
    sml::GameRules arena_rules = sml::original_rules();
    arena_rules.world = sml::WorldPolicy::expanded_persistent;
    arena_rules.view = sml::ViewLayout::expanded_follow;
    arena_rules.zoom = 5.0F;
    sml::GameState wide_arena;
    sml::start_game(wide_arena, vehicle_resources(), arena_rules);
    expect(sml::start_level(wide_arena, 5));
    sml::configure_camera(wide_arena.camera, wide_arena.rules, 1'280, 720);
    hold(wide_arena, {.right = true}, 400);
    expect(wide_arena.phase == sml::GamePhase::playing &&
           wide_arena.player.position.x == sml::world_width(wide_arena.world) - 16 &&
           wide_arena.camera.x == 64.0F);
    hold(wide_arena, {.left = true}, 400);
    expect(wide_arena.phase == sml::GamePhase::playing &&
           wide_arena.player.position.x == static_cast<int>(wide_arena.camera.x));

    // Player rounds cross the old A9 retirement edge and remain active until
    // reaching the actual wide-view right bound.
    sml::GameState wide_shot;
    sml::start_game(wide_shot, vehicle_resources(), arena_rules);
    expect(sml::start_level(wide_shot, 5));
    sml::configure_camera(wide_shot.camera, wide_shot.rules, 1'280, 720);
    sml::step_game(wide_shot, {.held = {.jump = true}, .pressed = {.jump = true}});
    for (int tick = 0; tick < 70; ++tick)
        sml::step_game(wide_shot);
    expect(first_shot(wide_shot).screen_x > 0xA9);

    // Tatanga's terminal projectile hit transforms the authored actor and
    // latches the final route; completion begins on the following update.
    sml::GameState boss;
    sml::start_game(boss, boss_resources());
    expect(sml::start_level(boss, 11));
    sml::step_game(boss, {.held = {.jump = true}, .pressed = {.jump = true}});
    sml::step_game(boss, {.held = {.jump = true}, .pressed = {}});
    expect(boss.vehicle.final_boss_defeated);
    expect(boss.session.score == 100);
    sml::step_game(boss);
    expect(boss.phase == sml::GamePhase::level_complete && boss.completion.timer == 0);

    // Nonterminal boss health decrements before replacement and emits both
    // the vehicle-specific wave request and the shared boss-hit fact.
    sml::GameState boss_hit;
    sml::start_game(boss_hit, boss_resources(0x41));
    expect(sml::start_level(boss_hit, 11));
    sml::step_game(boss_hit, {.held = {.jump = true}, .pressed = {.jump = true}});
    sml::step_game(boss_hit, {.held = {.jump = true}, .pressed = {}});
    expect(boss_hit.entities.entities.front().actor == sml::ActorKind::tatanga &&
           boss_hit.entities.entities.front().health == 0 && boss_hit.session.score == 0 &&
           has_event(boss_hit, sml::EventType::vehicle_boss_hit) &&
           has_event(boss_hit, sml::EventType::boss_hit));

    return 0;
}
