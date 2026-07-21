#include "game/entities.hpp"
#include "test_assert.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace {

bool listed(std::uint8_t id, std::initializer_list<std::uint8_t> values) {
    return std::ranges::find(values, id) != values.end();
}

sml::ExpandedLifetime expected_lifetime(std::uint8_t id) {
    if (listed(id, {0x00, 0x04, 0x0D, 0x0E, 0x10, 0x16, 0x1D, 0x20, 0x24, 0x31, 0x35, 0x3C, 0x3F,
                    0x42, 0x52, 0x53, 0x56}))
        return sml::ExpandedLifetime::authored_persistent;
    if (listed(id, {0x02, 0x06, 0x07, 0x09, 0x0A, 0x0B, 0x13, 0x14, 0x25, 0x2F, 0x36, 0x38, 0x39,
                    0x3A, 0x3B, 0x49, 0x54, 0x55, 0x59}))
        return sml::ExpandedLifetime::fixture;
    if (listed(id, {0x08, 0x1A, 0x32, 0x48, 0x60, 0x61}))
        return sml::ExpandedLifetime::encounter;
    if (listed(id, {0x01, 0x05, 0x0C, 0x0F, 0x1C, 0x21, 0x27, 0x3D, 0x40, 0x43, 0x57}))
        return sml::ExpandedLifetime::transient;
    return sml::ExpandedLifetime::parented;
}

sml::EntrancePolicy expected_entrance(std::uint8_t id) {
    if (listed(id, {0x0C, 0x0D, 0x25, 0x31, 0x35, 0x37, 0x3C}))
        return sml::EntrancePolicy::fall_from_above;
    if (listed(id, {0x02, 0x07, 0x28, 0x2A, 0x2C, 0x2D, 0x55, 0x5B}))
        return sml::EntrancePolicy::rise_from_terrain;
    if (listed(id, {0x06, 0x49}))
        return sml::EntrancePolicy::emerge_from_pipe;
    if (listed(id, {0x09, 0x1E, 0x30, 0x45, 0x4B, 0x51, 0x58, 0x5A, 0x5C}))
        return sml::EntrancePolicy::launch_from_perch;
    return sml::EntrancePolicy::already_present;
}

sml::TerritoryResponse expected_territory(std::uint8_t id) {
    if (listed(id, {0x00, 0x04, 0x0A, 0x0B, 0x13, 0x14, 0x16, 0x1D, 0x20, 0x24, 0x29,
                    0x2B, 0x31, 0x34, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3F, 0x47, 0x56}))
        return sml::TerritoryResponse::reverse;
    if (listed(id, {0x08, 0x0E, 0x10, 0x1A, 0x32, 0x42, 0x52, 0x53, 0x5B, 0x60, 0x61, 0x62}))
        return sml::TerritoryResponse::return_to_center;
    if (listed(id, {0x02, 0x06, 0x07, 0x09, 0x25, 0x2E, 0x2F, 0x36, 0x49, 0x55}))
        return sml::TerritoryResponse::perch;
    if (listed(id, {0x48, 0x54, 0x59}))
        return sml::TerritoryResponse::orbit;
    if (listed(id, {0x0D, 0x35}))
        return sml::TerritoryResponse::relaunch;
    return sml::TerritoryResponse::none;
}

bool resident_from_level_start(const sml::ActorPolicy& policy) {
    const bool persistent_home = policy.lifetime == sml::ExpandedLifetime::authored_persistent ||
                                 policy.lifetime == sml::ExpandedLifetime::fixture;
    const bool visible_home = policy.entrance == sml::EntrancePolicy::already_present ||
                              (policy.lifetime == sml::ExpandedLifetime::fixture &&
                               policy.entrance == sml::EntrancePolicy::launch_from_perch);
    return persistent_home && visible_home;
}

std::vector<sml::ActorResource> actors() {
    std::vector<sml::ActorResource> result(0x63);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index].kind = sml::actor_kind(static_cast<std::uint8_t>(index));
        result[index].preview_frame = {static_cast<std::uint8_t>(index)};
    }
    return result;
}

void every_actor_has_the_reviewed_policy() {
    for (std::uint8_t id = 0; id < 0x63; ++id) {
        const sml::ActorPolicy policy = sml::actor_policy(sml::actor_kind(id));
        assert(policy.lifetime == expected_lifetime(id));
        assert(policy.entrance == expected_entrance(id));
        assert(policy.territory == expected_territory(id));
        if (id == 0x0E)
            assert(policy.territory_before == 104 && policy.territory_after == 0);
        const bool original_edge_threshold = listed(id, {0x31, 0x3C});
        const bool arena_threshold = listed(id, {0x08, 0x1A, 0x32, 0x48, 0x5B, 0x60, 0x61, 0x62});
        assert(policy.activation_before == (original_edge_threshold ? 184
                                            : arena_threshold       ? 320
                                                                    : 256));
    }
}

void every_entrance_materializes_without_camera_activation() {
    const std::vector<sml::ActorResource> definitions = actors();
    for (std::uint8_t id = 0; id < 0x63; ++id) {
        sml::LevelResource level;
        level.spawns.push_back({
            .id = {.level = 3, .record = id},
            .actor = sml::actor_kind(id),
            .position = {1'000, 80},
        });
        sml::EntityWorld world;
        sml::seed_entities(world, level, definitions);
        sml::Entity& entity = world.entities.front();
        const sml::ActorPolicy policy = sml::actor_policy(sml::actor_kind(id));
        assert(entity.frame.index == id);

        sml::update_entity_visibility(world, {0, 0, 2'000, 200},
                                      sml::WorldPolicy::expanded_persistent);
        assert(!entity.visible);

        sml::GameEvents events;
        sml::activate_entities(world, sml::WorldPolicy::expanded_persistent, false,
                               entity.trigger_x - policy.activation_before - 1, 10'000, definitions,
                               events);
        const bool resident = resident_from_level_start(policy);
        assert(entity.lifecycle ==
               (resident ? sml::EntityLifecycle::active : sml::EntityLifecycle::waiting));
        if (!resident) {
            sml::activate_entities(world, sml::WorldPolicy::expanded_persistent, false,
                                   entity.trigger_x - policy.activation_before, -10'000,
                                   definitions, events);
        }
        const bool animated = policy.entrance == sml::EntrancePolicy::fall_from_above ||
                              policy.entrance == sml::EntrancePolicy::rise_from_terrain ||
                              policy.entrance == sml::EntrancePolicy::emerge_from_pipe ||
                              policy.entrance == sml::EntrancePolicy::walk_from_territory_edge;
        assert(entity.lifecycle ==
               (animated ? sml::EntityLifecycle::entering : sml::EntityLifecycle::active));
        assert(entity.frame.index == id);
        assert(!events.items.empty());
        for (int step = 0; step < 128 && entity.lifecycle == sml::EntityLifecycle::entering;
             ++step) {
            sml::step_entity_entrance(entity);
        }
        assert(entity.lifecycle == sml::EntityLifecycle::active);
        assert(entity.position == entity.authored_position);
        sml::update_entity_visibility(world, {0, 0, 2'000, 200},
                                      sml::WorldPolicy::expanded_persistent);
        assert(entity.visible);
    }
}

void expanded_reset_preserves_terminal_results() {
    sml::LevelResource level;
    level.spawns.push_back(
        {.id = {.level = 1, .record = 7}, .actor = sml::ActorKind::chibibo, .position = {400, 80}});
    sml::EntityWorld world;
    sml::seed_entities(world, level);
    world.entities.front().lifecycle = sml::EntityLifecycle::defeated;
    sml::reset_entities(world, sml::WorldPolicy::expanded_persistent, 0);
    assert(world.entities.front().lifecycle == sml::EntityLifecycle::defeated);
    sml::reset_entities(world, sml::WorldPolicy::original_streaming, 0);
    assert(world.entities.front().lifecycle == sml::EntityLifecycle::waiting);
}

void visibility_separates_materialization_from_sprite_clipping() {
    sml::LevelResource level;
    level.spawns.push_back(
        {.id = {.level = 1, .record = 8}, .actor = sml::ActorKind::chibibo, .position = {40, 80}});
    sml::EntityWorld world;
    sml::seed_entities(world, level, actors());
    sml::update_entity_visibility(world, {0, 0, 100, 144}, sml::WorldPolicy::original_streaming);
    assert(!world.entities.front().visible);

    world.entities.front().lifecycle = sml::EntityLifecycle::active;
    world.entities.front().position.x = -31;
    sml::update_entity_visibility(world, {0, 0, 100, 144}, sml::WorldPolicy::original_streaming);
    assert(world.entities.front().visible);
    world.entities.front().position.x = -33;
    sml::update_entity_visibility(world, {0, 0, 100, 144}, sml::WorldPolicy::original_streaming);
    assert(!world.entities.front().visible);
}

} // namespace

int main() {
    every_actor_has_the_reviewed_policy();
    every_entrance_materializes_without_camera_activation();
    expanded_reset_preserves_terminal_results();
    visibility_separates_materialization_from_sprite_clipping();
    return 0;
}
