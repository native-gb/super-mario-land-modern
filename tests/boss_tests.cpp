#include "content/game_resources.hpp"
#include "game/actors.hpp"
#include "game/encounter.hpp"
#include "game/state.hpp"

#include <cstdlib>
#include <string>

namespace {

#ifdef SML_MODERN_TEST_ROM

void expect(bool condition) {
    if (!condition)
        std::abort();
}

bool has_event(const sml::GameState& game, sml::EventType type, int value) {
    for (const sml::GameEvent& event : game.events.items) {
        if (event.type != type)
            continue;
        if (type == sml::EventType::actor_music_requested) {
            if (event.music_cue.value == value)
                return true;
            continue;
        }
        if (event.value == value)
            return true;
    }
    return false;
}

sml::Entity actor_entity(const sml::GameState& game, std::uint8_t actor,
                         sml::Vec2i position = {72, 114}) {
    expect(actor < game.resources.actors.size());
    const sml::ActorResource& definition = game.resources.actors[actor];
    sml::Entity entity;
    entity.id = {0x8000'0000U};
    entity.actor = sml::actor_kind(actor);
    entity.authored_actor = sml::actor_kind(actor);
    entity.lifecycle = sml::EntityLifecycle::active;
    entity.authored_position = position;
    entity.position = position;
    entity.movement = definition.movement;
    entity.bounds = definition.bounds;
    entity.health = definition.hit_points;
    entity.reward = definition.reward;
    return entity;
}

void test_ground_boss(sml::GameResources resources, std::uint8_t actor) {
    sml::GameState game;
    sml::start_game(game, std::move(resources));
    expect(sml::start_level(game, 0));
    game.entities.entities.push_back(actor_entity(game, actor));
    sml::Entity& boss = game.entities.entities.back();
    expect(sml::encounter_policy(game).kind == sml::EncounterKind::boss_arena);
    const unsigned hits = static_cast<unsigned>(boss.health) + 1U;
    for (unsigned hit = 0; hit < hits; ++hit)
        expect(sml::hit_actor_with_superball(game, boss));
    expect(boss.actor == sml::ActorKind::defeated_boss && game.session.score == 5'000 &&
           game.combat.score_floaties.front().score == sml::ScoreKind::points_5000);
}

void test_vehicle_boss(sml::GameResources resources, std::uint8_t actor, std::uint8_t replacement) {
    sml::GameState game;
    sml::start_game(game, std::move(resources));
    expect(sml::start_level(game, 5));
    game.entities.entities.push_back(actor_entity(game, actor));
    sml::Entity& boss = game.entities.entities.back();
    const unsigned hits = static_cast<unsigned>(boss.health) + 1U;
    sml::VehicleHit result = sml::VehicleHit::immune;
    for (unsigned hit = 0; hit < hits; ++hit)
        result = sml::hit_actor_with_vehicle(game, boss);
    expect(result == sml::VehicleHit::defeated && boss.actor == sml::actor_kind(replacement) &&
           game.session.score == 5'000);
}

void test_boss_child(sml::GameResources resources, std::uint8_t boss_actor,
                     std::uint8_t child_actor) {
    sml::GameState game;
    sml::start_game(game, std::move(resources));
    expect(sml::start_level(game, 0));
    game.player.position = {64, 100};
    game.entities.entities.push_back(actor_entity(game, boss_actor));
    const sml::EntityId parent = game.entities.entities.back().id;
    for (int tick = 0; tick < 4'000; ++tick) {
        sml::step_actors_after_contacts(game);
        for (const sml::Entity& entity : game.entities.entities) {
            if (entity.actor == sml::actor_kind(child_actor) && entity.parent == parent)
                return;
        }
    }
    expect(false);
}

void test_final_boss_chain(sml::GameResources resources) {
    sml::GameState game;
    sml::start_game(game, std::move(resources));
    expect(sml::start_level(game, 11));
    game.entities.entities.push_back(actor_entity(game, 0x61));
    sml::Entity& boss = game.entities.entities.back();

    const unsigned biokinton_hits = static_cast<unsigned>(boss.health) + 1U;
    for (unsigned hit = 0; hit < biokinton_hits; ++hit)
        (void)sml::hit_actor_with_vehicle(game, boss);
    expect(boss.actor == sml::ActorKind::tatanga_positioning && game.session.score == 5'000);

    for (int tick = 0; tick < 1'000 && boss.actor != sml::ActorKind::tatanga; ++tick)
        sml::step_actors_after_contacts(game);
    expect(boss.actor == sml::ActorKind::tatanga);

    const unsigned tatanga_hits = static_cast<unsigned>(boss.health) + 1U;
    sml::VehicleHit result = sml::VehicleHit::immune;
    for (unsigned hit = 0; hit < tatanga_hits; ++hit)
        result = sml::hit_actor_with_vehicle(game, boss);
    expect(result == sml::VehicleHit::final_boss_defeated &&
           boss.actor == sml::ActorKind::defeated_boss && game.session.score == 10'000);
}

#endif

} // namespace

int main() {
#ifdef SML_MODERN_TEST_ROM
    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::string error;
    expect(sml::content::load_rom(SML_MODERN_TEST_ROM, rom, error));
    expect(sml::content::extract_catalog(rom, catalog, error));
    const sml::GameResources resources = sml::content::make_game_resources(catalog);

    // Ground bosses retain their encoded health wave and award their $C0
    // score class only on the terminal replacement.
    test_ground_boss(resources, 0x08);
    test_ground_boss(resources, 0x32);

    // Marine Pop and Sky Pop bosses use hit table index four but share the
    // same immutable actor definitions and terminal score class.
    test_vehicle_boss(resources, 0x1A, 0x4F);
    test_final_boss_chain(resources);

    // Every boss family executes its decoded child allocation command. These
    // are ordinary parented entities, not bespoke boss projectile arrays.
    test_boss_child(resources, 0x08, 0x1B);
    test_boss_child(resources, 0x1A, 0x1F);
    test_boss_child(resources, 0x32, 0x33);
    test_boss_child(resources, 0x61, 0x53);
    test_boss_child(resources, 0x60, 0x5C);

    // Boss-health materialization publishes the original music request.
    sml::GameResources music_resources = resources;
    music_resources.levels.clear();
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(40);
    level.spawns.push_back({
        .id = {0, 0},
        .actor = sml::ActorKind::king_totomesu,
        .position = {16, 114},
    });
    music_resources.levels.push_back(std::move(level));
    sml::GameState music;
    sml::start_game(music, std::move(music_resources));
    expect(sml::start_level(music, 0));
    sml::step_game(music);
    expect(has_event(music, sml::EventType::actor_music_requested, 0x0B));
#endif
    return 0;
}
