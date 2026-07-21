#include "actor_fixtures.hpp"
#include "game/actors.hpp"
#include "game/state.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace {

void expect(bool condition) {
    if (!condition)
        std::abort();
}

sml::GameResources resources_with_actors(std::size_t actor_count) {
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(40);
    for (sml::AuthoredColumn& column : level.columns)
        column.tiles[13] = 0x60;

    sml::GameResources resources;
    resources.levels.push_back(std::move(level));
    resources.actors.resize(actor_count);
    for (std::size_t index = 0; index < actor_count; ++index)
        resources.actors[index].kind = sml::actor_kind(static_cast<std::uint8_t>(index));
    return resources;
}

sml::Entity live_actor(const sml::GameState& game, std::uint8_t actor, sml::Vec2i position,
                       std::uint32_t id) {
    const sml::ActorResource& definition = game.resources.actors[actor];
    sml::Entity entity;
    entity.id = {id};
    entity.actor = sml::actor_kind(actor);
    entity.authored_actor = sml::actor_kind(actor);
    entity.lifecycle = sml::EntityLifecycle::active;
    entity.authored_position = position;
    entity.position = position;
    entity.health = definition.hit_points;
    entity.reward = definition.reward;
    entity.movement = definition.movement;
    entity.bounds = definition.bounds;
    return entity;
}

bool has_event(const sml::GameState& game, sml::EventType type, int value) {
    for (const sml::GameEvent& event : game.events.items) {
        if (event.type != type)
            continue;
        if (type == sml::EventType::actor_noise_requested) {
            if (event.noise_cue.value == value)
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

} // namespace

int main() {
    // Explode-all edits every live slot, then the currently dispatched buffer
    // writes its own actor, command, and flags back over that bulk mutation.
    sml::GameResources explosion_resources = resources_with_actors(0x28);
    explosion_resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .flags = 0x3C,
        .dimensions = 0x11,
        .health = 0x80,
        .commands =
            {
                {.type = sml::ActorCommandType::flags, .value = 0xA5},
                {.type = sml::ActorCommandType::orientation, .value = 0x03},
                {.type = sml::ActorCommandType::sprite, .value = 0x07},
                {.type = sml::ActorCommandType::explode_all},
            },
    });
    explosion_resources.actors[2] = actor_fixture::actor({
        .id = 2,
        .flags = 0x5A,
        .dimensions = 0x22,
        .health = 0x40,
        .commands = {},
    });
    explosion_resources.actors[0x27] = actor_fixture::actor({
        .id = 0x27,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    sml::GameState explosion;
    sml::start_game(explosion, std::move(explosion_resources));
    expect(sml::start_level(explosion, 0));
    explosion.entities.entities.push_back(live_actor(explosion, 1, {100, 80}, 1));
    explosion.entities.entities.push_back(live_actor(explosion, 2, {120, 88}, 2));
    sml::step_actors_after_contacts(explosion);
    expect(explosion.entities.entities[0].actor == sml::ActorKind::explosion &&
           explosion.entities.entities[1].actor == sml::ActorKind::explosion &&
           explosion.entities.entities[0].command == 0 &&
           explosion.entities.entities[1].command == 1 &&
           explosion.entities.entities[0].movement == sml::ActorMovementRules{} &&
           explosion.entities.entities[1].movement == actor_fixture::movement_rules(0x5A) &&
           explosion.entities.entities[0].bounds == actor_fixture::bounds(0x11) &&
           explosion.entities.entities[1].bounds == actor_fixture::bounds(0x22) &&
           explosion.entities.entities[0].health == 0 &&
           explosion.entities.entities[1].health == 0 &&
           explosion.entities.entities[0].reward == sml::ScoreKind::points_800 &&
           explosion.entities.entities[1].reward == sml::ScoreKind::points_400 &&
           has_event(explosion, sml::EventType::explosion_requested, 0));

    // Sound commands publish their raw driver request and return immediately;
    // the following command is not consumed until the next actor pass.
    sml::GameResources sound_resources = resources_with_actors(2);
    sound_resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .commands =
            {
                {.type = sml::ActorCommandType::noise_sound, .value = 0x04},
                {.type = sml::ActorCommandType::pulse_sound, .value = 0x09},
                {.type = sml::ActorCommandType::wait, .value = 0xFF},
            },
    });
    sml::GameState sound;
    sml::start_game(sound, std::move(sound_resources));
    expect(sml::start_level(sound, 0));
    sound.entities.entities.push_back(live_actor(sound, 1, {100, 80}, 1));
    sml::step_actors_after_contacts(sound);
    expect(has_event(sound, sml::EventType::actor_noise_requested, 0x04) &&
           sound.entities.entities[0].command == 1);
    sound.events.clear();
    sml::step_actors_after_contacts(sound);
    expect(has_event(sound, sml::EventType::actor_pulse_requested, 0x09) &&
           sound.entities.entities[0].command == 2);

    // Original actors cannot collide with decoded terrain beyond the 27
    // columns represented by the current streamed tile map.
    sml::GameResources edge_resources = resources_with_actors(2);
    edge_resources.levels[0].columns[27].tiles[8] = 0x60;
    edge_resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .flags = 0x04,
        .dimensions = 0x11,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x11},
                {.type = sml::ActorCommandType::speed, .value = 0x01},
                {.type = sml::ActorCommandType::wait, .value = 0x0F},
            },
    });
    sml::GameState edge;
    sml::start_game(edge, std::move(edge_resources));
    expect(sml::start_level(edge, 0));
    edge.entities.entities.push_back(live_actor(edge, 1, {208, 80}, 1));
    sml::step_actors_after_contacts(edge);
    expect(edge.entities.entities[0].position.x == 209 &&
           actor_fixture::heading(edge.entities.entities[0]) == 1);

    // Vertical targeting compares restored hardware anchors, not normalized
    // sprite tops. Raw actor y=132 is above raw player y=134 here.
    sml::GameResources target_resources = resources_with_actors(2);
    target_resources.actors[1] = actor_fixture::actor({
        .id = 1,
        .dimensions = 0x21,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x80},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 0x0F},
            },
    });
    sml::GameState target;
    sml::start_game(target, std::move(target_resources));
    expect(sml::start_level(target, 0));
    target.player.position.y = 112;
    target.entities.entities.push_back(live_actor(target, 1, {142, 116}, 1));
    sml::step_actors_after_contacts(target);
    expect(actor_fixture::heading(target.entities.entities[0]) == 2 &&
           target.entities.entities[0].position.y == 117);

    // Expanded Kumo use a six-jump territory patrol: three complete arcs
    // left, then three right. Nearby Mario redirects a complete jump without
    // consuming a patrol step, so the territory rhythm resumes afterward.
    sml::GameResources kumo_resources = resources_with_actors(0x57);
    kumo_resources.actors[0x0E] = actor_fixture::actor({
        .id = 0x0E,
        .flags = 0x34,
        .dimensions = 0x22,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x60},
                {.type = sml::ActorCommandType::speed, .value = 0x42},
                {.type = sml::ActorCommandType::orientation, .value = 0x22},
                {.type = sml::ActorCommandType::speed, .value = 0x42},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameRules expanded_rules = sml::original_rules();
    expanded_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState original_kumo;
    sml::start_game(original_kumo, kumo_resources);
    expect(sml::start_level(original_kumo, 0));
    original_kumo.player.position.x = 200;
    original_kumo.entities.entities.push_back(live_actor(original_kumo, 0x0E, {109, 96}, 1));
    sml::step_actors_after_contacts(original_kumo);
    expect(original_kumo.entities.entities[0].position.x == 111 &&
           actor_fixture::heading(original_kumo.entities.entities[0]) == 1 &&
           original_kumo.entities.entities[0].jump_patrol_step == 0);

    sml::GameState chasing_kumo;
    sml::start_game(chasing_kumo, kumo_resources, expanded_rules);
    expect(sml::start_level(chasing_kumo, 0));
    chasing_kumo.player.position.x = 140;
    chasing_kumo.entities.entities.push_back(live_actor(chasing_kumo, 0x0E, {109, 96}, 1));
    chasing_kumo.entities.entities[0].territory = {5, 109,
                                                   sml::TerritoryResponse::return_to_center};
    sml::step_actors_after_contacts(chasing_kumo);
    expect(chasing_kumo.entities.entities[0].position.x == 111 &&
           actor_fixture::heading(chasing_kumo.entities.entities[0]) == 1 &&
           chasing_kumo.entities.entities[0].jump_patrol_step == 0);
    chasing_kumo.player.position.x = 240;
    sml::step_actors_after_contacts(chasing_kumo);
    sml::step_actors_after_contacts(chasing_kumo);
    expect(chasing_kumo.entities.entities[0].position.x == 111 &&
           actor_fixture::heading(chasing_kumo.entities.entities[0]) == 0 &&
           chasing_kumo.entities.entities[0].jump_patrol_step == 1);

    sml::GameState kumo;
    sml::start_game(kumo, std::move(kumo_resources), expanded_rules);
    expect(sml::start_level(kumo, 0));
    kumo.player.position.x = 300;
    kumo.entities.entities.push_back(live_actor(kumo, 0x0E, {109, 96}, 1));
    kumo.entities.entities[0].territory = {5, 109, sml::TerritoryResponse::return_to_center};
    for (int step = 0; step < 6; ++step)
        sml::step_actors_after_contacts(kumo);
    expect(kumo.entities.entities[0].position.x == 97 &&
           kumo.entities.entities[0].position.y == 96 &&
           kumo.entities.entities[0].jump_patrol_step == 3);
    for (int step = 0; step < 6; ++step)
        sml::step_actors_after_contacts(kumo);
    expect(kumo.entities.entities[0].position.x == 109 &&
           kumo.entities.entities[0].position.y == 96 &&
           kumo.entities.entities[0].jump_patrol_step == 0);

    // Expanded descending actors probe their whole step and settle on the
    // tile boundary instead of moving one pixel into a newly reached floor.
    sml::GameResources landing_resources = resources_with_actors(0x0F);
    landing_resources.actors[0x0E] = actor_fixture::actor({
        .id = 0x0E,
        .flags = 0x34,
        .dimensions = 0x22,
        .commands =
            {
                {.type = sml::ActorCommandType::speed, .value = 0x40},
                {.type = sml::ActorCommandType::wait, .value = 1},
            },
    });
    sml::GameState landing;
    sml::start_game(landing, std::move(landing_resources), expanded_rules);
    expect(sml::start_level(landing, 0));
    landing.entities.entities.push_back(live_actor(landing, 0x0E, {100, 109}, 1));
    actor_fixture::set_heading(landing.entities.entities[0], 2);
    sml::step_actors_after_contacts(landing);
    expect(landing.entities.entities[0].position.y == 112 &&
           landing.entities.entities[0].command == 0);

    // A standable fixture that transforms into a falling platform adopts the
    // replacement actor's bounded Expanded lifetime and boundary policy.
    sml::GameResources drop_resources = resources_with_actors(0x38);
    drop_resources.actors[0x36] = actor_fixture::actor({
        .id = 0x36,
        .dimensions = 0x91,
        .hit_replacements = {0x37, 0, 0, 0, 0},
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0x0F}},
    });
    drop_resources.actors[0x37] = actor_fixture::actor({
        .id = 0x37,
        .dimensions = 0x91,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0x0F}},
    });
    sml::GameState drop;
    sml::start_game(drop, std::move(drop_resources), expanded_rules);
    expect(sml::start_level(drop, 0));
    drop.player.position = {32, 104};
    drop.player.grounded = false;
    drop.player.jump = sml::JumpPhase::falling;
    drop.entities.entities.push_back(live_actor(drop, 0x36, {40, 120}, 1));
    drop.entities.entities[0].expanded_lifetime = sml::ExpandedLifetime::fixture;
    drop.entities.entities[0].territory.response = sml::TerritoryResponse::perch;
    sml::settle_player_on_actor(drop);
    expect(drop.entities.entities[0].actor == sml::actor_kind(0x37) &&
           drop.entities.entities[0].expanded_lifetime == sml::ExpandedLifetime::parented &&
           drop.entities.entities[0].territory.response == sml::TerritoryResponse::none);

    // The 1-3 falling slab is a one-shot triggered hazard per encounter. The
    // cartridge retires it below the 160x144 screen; Expanded retires it at
    // the stage boundary instead of relaunching it forever.
    sml::GameResources slab_resources = resources_with_actors(0x0D);
    slab_resources.actors[0x0C] = actor_fixture::actor({
        .id = 0x0C,
        .dimensions = 0x91,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 1}},
    });
    sml::GameState slab;
    sml::start_game(slab, std::move(slab_resources), expanded_rules);
    expect(sml::start_level(slab, 0));
    slab.entities.entities.push_back(live_actor(slab, 0x0C, {40, 176}, 1));
    slab.entities.entities[0].expanded_lifetime = sml::actor_policy(sml::actor_kind(0x0C)).lifetime;
    slab.entities.entities[0].territory.response =
        sml::actor_policy(sml::actor_kind(0x0C)).territory;
    sml::step_actors_after_contacts(slab);
    expect(slab.entities.entities[0].lifecycle == sml::EntityLifecycle::completed);

    // Expanded Bunbun retains the patrol direction selected at its territory
    // edge instead of forcing left again at every cartridge-script restart.
    sml::GameResources bunbun_resources = resources_with_actors(0x46);
    bunbun_resources.actors[0x42] = actor_fixture::actor({
        .id = 0x42,
        .dimensions = 0x22,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x10},
                {.type = sml::ActorCommandType::speed, .value = 0x01},
                {.type = sml::ActorCommandType::wait, .value = 1},
            },
    });
    sml::GameState bunbun;
    sml::start_game(bunbun, std::move(bunbun_resources), expanded_rules);
    expect(sml::start_level(bunbun, 0));
    bunbun.entities.entities.push_back(live_actor(bunbun, 0x42, {100, 80}, 1));
    actor_fixture::set_heading(bunbun.entities.entities[0], 1);
    sml::step_actors_after_contacts(bunbun);
    expect(actor_fixture::heading(bunbun.entities.entities[0]) == 1 &&
           bunbun.entities.entities[0].position.x == 101);

    // Honen stay at their authored water line until Mario approaches, then
    // complete one rise/fall script and cool down at home.
    sml::GameResources honen_resources = resources_with_actors(0x11);
    honen_resources.actors[0x10] = actor_fixture::actor({
        .id = 0x10,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x20},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::orientation, .value = 0x22},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState honen;
    sml::start_game(honen, std::move(honen_resources), expanded_rules);
    expect(sml::start_level(honen, 0));
    honen.player.position.x = 300;
    honen.entities.entities.push_back(live_actor(honen, 0x10, {100, 100}, 1));
    sml::step_actors_after_contacts(honen);
    expect(honen.entities.entities[0].position == sml::Vec2i{100, 100} &&
           honen.entities.entities[0].command == 0);
    honen.player.position.x = 100;
    sml::step_actors_after_contacts(honen);
    expect(honen.entities.entities[0].position.y == 99);
    for (int tick = 0; tick < 20 && honen.entities.entities[0].behavior_timer == 0; ++tick)
        sml::step_actors_after_contacts(honen);
    expect(honen.entities.entities[0].position == sml::Vec2i{100, 100} &&
           honen.entities.entities[0].behavior_timer == 30);

    // Batadon commit to a whole jump toward nearby Mario. Outside aggro range
    // they alternate at home, then bias subsequent jumps back toward home.
    sml::GameResources batadon_resources = resources_with_actors(0x3D);
    batadon_resources.actors[0x3C] = actor_fixture::actor({
        .id = 0x3C,
        .dimensions = 0x22,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x60},
                {.type = sml::ActorCommandType::speed, .value = 0x31},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState batadon;
    sml::start_game(batadon, batadon_resources, expanded_rules);
    expect(sml::start_level(batadon, 0));
    batadon.player.position.x = 300;
    batadon.entities.entities.push_back(live_actor(batadon, 0x3C, {100, 100}, 1));
    batadon.entities.entities[0].territory = {60, 140, sml::TerritoryResponse::reverse};
    sml::step_actors_after_contacts(batadon);
    expect(batadon.entities.entities[0].position.x == 99 &&
           batadon.entities.entities[0].jump_patrol_step == 1);

    sml::GameState chasing_batadon;
    sml::start_game(chasing_batadon, std::move(batadon_resources), expanded_rules);
    expect(sml::start_level(chasing_batadon, 0));
    chasing_batadon.player.position.x = 140;
    chasing_batadon.entities.entities.push_back(live_actor(chasing_batadon, 0x3C, {100, 100}, 1));
    chasing_batadon.entities.entities[0].territory = {60, 140, sml::TerritoryResponse::reverse};
    sml::step_actors_after_contacts(chasing_batadon);
    expect(chasing_batadon.entities.entities[0].position.x == 101 &&
           chasing_batadon.entities.entities[0].jump_patrol_step == 0);

    // Yurarin preserve their Expanded patrol heading across the cartridge's
    // forced-left restart and return vertically toward home when Mario is far.
    sml::GameResources yurarin_resources = resources_with_actors(0x1E);
    yurarin_resources.actors[0x1D] = actor_fixture::actor({
        .id = 0x1D,
        .dimensions = 0x22,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x90},
                {.type = sml::ActorCommandType::speed, .value = 0x12},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState yurarin;
    sml::start_game(yurarin, std::move(yurarin_resources), expanded_rules);
    expect(sml::start_level(yurarin, 0));
    yurarin.player.position.x = 300;
    yurarin.entities.entities.push_back(live_actor(yurarin, 0x1D, {100, 100}, 1));
    yurarin.entities.entities[0].position = {80, 120};
    yurarin.entities.entities[0].territory = {80, 120, sml::TerritoryResponse::reverse};
    sml::step_actors_after_contacts(yurarin);
    expect(yurarin.entities.entities[0].position == sml::Vec2i{82, 119} &&
           actor_fixture::heading(yurarin.entities.entities[0]) == 1);

    // Vertical-cycle enemies stay in authored lanes even when a malformed or
    // interrupted script would otherwise drift forever in Expanded space.
    sml::GameResources gunion_resources = resources_with_actors(0x21);
    gunion_resources.actors[0x20] = actor_fixture::actor({
        .id = 0x20,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x08},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 0xFF},
            },
    });
    sml::GameState gunion;
    sml::start_game(gunion, std::move(gunion_resources), expanded_rules);
    expect(sml::start_level(gunion, 0));
    gunion.entities.entities.push_back(live_actor(gunion, 0x20, {100, 100}, 1));
    for (int tick = 0; tick < 80; ++tick)
        sml::step_actors_after_contacts(gunion);
    expect(gunion.entities.entities[0].position.y >= 76 &&
           gunion.entities.entities[0].position.y <= 124);

    // Roketon use the leftward half of their circuit for attacks and suppress
    // projectiles while visibly returning to the right side of their airspace.
    sml::GameResources roketon_resources = resources_with_actors(0x53);
    roketon_resources.actors[0x50] = actor_fixture::actor({
        .id = 0x50,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    roketon_resources.actors[0x52] = actor_fixture::actor({
        .id = 0x52,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x10},
                {.type = sml::ActorCommandType::speed, .value = 0x02},
                {.type = sml::ActorCommandType::spawn_actor, .value = 0x50},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState returning_roketon;
    sml::start_game(returning_roketon, roketon_resources, expanded_rules);
    expect(sml::start_level(returning_roketon, 0));
    returning_roketon.player.position.x = 100;
    returning_roketon.entities.entities.push_back(
        live_actor(returning_roketon, 0x52, {100, 80}, 1));
    returning_roketon.entities.entities[0].position.x = 80;
    returning_roketon.entities.entities[0].territory = {80, 120,
                                                        sml::TerritoryResponse::return_to_center};
    sml::step_actors_after_contacts(returning_roketon);
    sml::step_actors_after_contacts(returning_roketon);
    expect(returning_roketon.entities.entities.size() == 1 &&
           actor_fixture::heading(returning_roketon.entities.entities[0]) == 1);

    sml::GameState attacking_roketon;
    sml::start_game(attacking_roketon, std::move(roketon_resources), expanded_rules);
    expect(sml::start_level(attacking_roketon, 0));
    attacking_roketon.player.position.x = 100;
    attacking_roketon.entities.entities.push_back(
        live_actor(attacking_roketon, 0x52, {100, 80}, 1));
    attacking_roketon.entities.entities[0].position.x = 120;
    attacking_roketon.entities.entities[0].territory = {80, 120,
                                                        sml::TerritoryResponse::return_to_center};
    sml::step_actors_after_contacts(attacking_roketon);
    sml::step_actors_after_contacts(attacking_roketon);
    expect(attacking_roketon.entities.entities.size() == 2 &&
           actor_fixture::heading(attacking_roketon.entities.entities[0]) == 0 &&
           attacking_roketon.entities.entities[1].parent ==
               attacking_roketon.entities.entities[0].id);

    // Authored Chicken mirror their cruise at local territory edges. Their
    // native close-range command now uses a real world-space aggro distance.
    sml::GameResources chicken_resources = resources_with_actors(0x54);
    chicken_resources.actors[0x53] = actor_fixture::actor({
        .id = 0x53,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x90},
                {.type = sml::ActorCommandType::speed, .value = 0x02},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::reset_until_close, .value = 0x20},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState chicken;
    sml::start_game(chicken, std::move(chicken_resources), expanded_rules);
    expect(sml::start_level(chicken, 0));
    chicken.player.position.x = 300;
    chicken.entities.entities.push_back(live_actor(chicken, 0x53, {100, 80}, 1));
    chicken.entities.entities[0].position.x = 80;
    chicken.entities.entities[0].territory = {80, 120, sml::TerritoryResponse::return_to_center};
    sml::step_actors_after_contacts(chicken);
    expect(chicken.entities.entities[0].position.x == 82 &&
           actor_fixture::heading(chicken.entities.entities[0]) == 1);

    // Distant pipe cannons stay animated but do not fire across the global
    // stage. A nearby Gira crosses the complete stage instead of disappearing
    // at its source envelope, then retires beyond the world and reuses storage.
    sml::GameResources cannon_resources = resources_with_actors(0x4C);
    cannon_resources.actors[0x49] = actor_fixture::actor({
        .id = 0x49,
        .commands =
            {
                {.type = sml::ActorCommandType::spawn_actor, .value = 0x4B},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::end},
            },
    });
    cannon_resources.actors[0x4B] = actor_fixture::actor({
        .id = 0x4B,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x10},
                {.type = sml::ActorCommandType::speed, .value = 0x04},
                {.type = sml::ActorCommandType::wait, .value = 0x0F},
                {.type = sml::ActorCommandType::end},
            },
    });
    sml::GameState distant_cannon;
    sml::start_game(distant_cannon, cannon_resources, expanded_rules);
    expect(sml::start_level(distant_cannon, 0));
    distant_cannon.player.position.x = 500;
    distant_cannon.entities.entities.push_back(live_actor(distant_cannon, 0x49, {100, 80}, 1));
    distant_cannon.entities.entities[0].territory = {80, 120, sml::TerritoryResponse::perch};
    sml::step_actors_after_contacts(distant_cannon);
    expect(distant_cannon.entities.entities.size() == 1);

    sml::GameState cannon;
    sml::start_game(cannon, std::move(cannon_resources), expanded_rules);
    expect(sml::start_level(cannon, 0));
    cannon.player.position.x = 100;
    cannon.entities.entities.push_back(live_actor(cannon, 0x49, {100, 80}, 1));
    cannon.entities.entities[0].territory = {80, 120, sml::TerritoryResponse::perch};
    int cannon_shots = 0;
    int farthest_shot_travel = 0;
    for (int tick = 0; tick < 1'000; ++tick) {
        cannon.events.clear();
        sml::step_actors_after_contacts(cannon);
        for (const sml::GameEvent& event : cannon.events.items) {
            if (event.type == sml::EventType::actor_spawned && event.actor == sml::ActorKind::gira)
                ++cannon_shots;
        }
        for (const sml::Entity& entity : cannon.entities.entities) {
            if (entity.actor == sml::actor_kind(0x4B) &&
                entity.lifecycle == sml::EntityLifecycle::active)
                farthest_shot_travel =
                    std::max(farthest_shot_travel, std::abs(entity.position.x - 100));
        }
    }
    expect(cannon_shots > 100 && farthest_shot_travel > 84 && cannon.entities.entities.size() < 64);

    // Expanded Ganchan receive a bounded twenty-second lifetime. Expiry is a
    // visible block-fragment break rather than silent accumulation or deletion.
    sml::GameResources boulder_resources = resources_with_actors(0x48);
    boulder_resources.actors[0x03] = actor_fixture::actor({
        .id = 0x03,
        .commands =
            {
                {.type = sml::ActorCommandType::spawn_actor, .value = 0x47},
                {.type = sml::ActorCommandType::wait, .value = 0xFF},
            },
    });
    boulder_resources.actors[0x47] = actor_fixture::actor({
        .id = 0x47,
        .dimensions = 0x11,
        .commands = {{.type = sml::ActorCommandType::wait, .value = 0xFF}},
    });
    sml::GameState boulder;
    sml::start_game(boulder, std::move(boulder_resources), expanded_rules);
    expect(sml::start_level(boulder, 0));
    boulder.entities.entities.push_back(live_actor(boulder, 0x03, {100, 80}, 1));
    sml::step_actors_after_contacts(boulder);
    expect(boulder.entities.entities.size() == 2 &&
           boulder.entities.entities[1].actor == sml::actor_kind(0x47) &&
           boulder.entities.entities[1].lifetime_ticks > 1'000);
    boulder.entities.entities[1].lifetime_ticks = 1;
    sml::step_actors_after_contacts(boulder);
    expect(boulder.entities.entities[1].lifecycle == sml::EntityLifecycle::completed &&
           boulder.item_effects.block_fragments[0].active &&
           boulder.item_effects.block_fragments[0].position == sml::Vec2i{108, 80});

    // Retired Expanded children reuse their dynamic record, so a persistent
    // shooter can fire indefinitely without exhausting the entity-vector cap.
    sml::GameResources arrow_resources = resources_with_actors(0x46);
    arrow_resources.actors[0x42] = actor_fixture::actor({
        .id = 0x42,
        .commands =
            {
                {.type = sml::ActorCommandType::spawn_actor, .value = 0x45},
                {.type = sml::ActorCommandType::wait, .value = 1},
                {.type = sml::ActorCommandType::end},
            },
    });
    arrow_resources.actors[0x45] = actor_fixture::actor({
        .id = 0x45,
        .commands =
            {
                {.type = sml::ActorCommandType::orientation, .value = 0x22},
                {.type = sml::ActorCommandType::speed, .value = 0x10},
                {.type = sml::ActorCommandType::wait, .value = 1},
            },
    });
    sml::GameState arrows;
    sml::start_game(arrows, std::move(arrow_resources), expanded_rules);
    expect(sml::start_level(arrows, 0));
    arrows.entities.entities.push_back(live_actor(arrows, 0x42, {100, 175}, 1));
    int arrow_spawns = 0;
    for (int tick = 0; tick < 5'000 && arrow_spawns < 1'100; ++tick) {
        arrows.events.clear();
        sml::step_actors_after_contacts(arrows);
        for (const sml::GameEvent& event : arrows.events.items) {
            if (event.type == sml::EventType::actor_spawned && event.actor == sml::ActorKind::arrow)
                ++arrow_spawns;
        }
    }
    expect(arrow_spawns == 1'100 && arrows.entities.entities.size() == 2);
    return 0;
}
