#include "game/entities.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr ActorPolicy policy(EntrancePolicy entrance = EntrancePolicy::already_present,
                             TerritoryResponse territory = TerritoryResponse::none,
                             ExpandedLifetime lifetime = ExpandedLifetime::authored_persistent,
                             int before = 160, int after = 160, int activation = 256) {
    return {entrance, territory, lifetime, before, after, activation};
}

constexpr std::array<ActorPolicy, 0x63> actor_policies{{
    policy({}, TerritoryResponse::reverse, {}, 128, 176), // 00
    policy({}, {}, ExpandedLifetime::transient),          // 01
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                       // 02
    policy({}, {}, ExpandedLifetime::parented),           // 03
    policy({}, TerritoryResponse::reverse, {}, 128, 176), // 04
    policy({}, {}, ExpandedLifetime::transient),          // 05
    policy(EntrancePolicy::emerge_from_pipe, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24), // 06
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           32, 32), // 07
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // 08
    policy(EntrancePolicy::launch_from_perch, TerritoryResponse::perch, ExpandedLifetime::fixture,
           48, 48),                                                                   // 09
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 160, 160),      // 0A
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96),        // 0B
    policy(EntrancePolicy::fall_from_above, {}, ExpandedLifetime::transient, 48, 48), // 0C
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::relaunch,
           ExpandedLifetime::authored_persistent, 48, 48),                     // 0D
    policy({}, TerritoryResponse::return_to_center, {}, 104, 0),               // 0E
    policy({}, {}, ExpandedLifetime::transient),                               // 0F
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // 10
    policy({}, {}, ExpandedLifetime::parented),                                // 11
    policy({}, {}, ExpandedLifetime::parented),                                // 12
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96), // 13
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96), // 14
    policy({}, {}, ExpandedLifetime::parented),                                // 15
    policy({}, TerritoryResponse::reverse, {}, 128, 176),                      // 16
    policy({}, {}, ExpandedLifetime::parented),                                // 17
    policy({}, {}, ExpandedLifetime::parented),                                // 18
    policy({}, {}, ExpandedLifetime::parented),                                // 19
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320),                                                               // 1A
    policy({}, {}, ExpandedLifetime::parented),                                // 1B
    policy({}, {}, ExpandedLifetime::transient),                               // 1C
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // 1D
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 1E
    policy({}, {}, ExpandedLifetime::parented),                                // 1F
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // 20
    policy({}, {}, ExpandedLifetime::transient),                               // 21
    policy({}, {}, ExpandedLifetime::parented),                                // 22
    policy({}, {}, ExpandedLifetime::parented),                                // 23
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // 24
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::perch, ExpandedLifetime::fixture, 48,
           48),                                                                   // 25
    policy({}, {}, ExpandedLifetime::parented),                                   // 26
    policy({}, {}, ExpandedLifetime::transient),                                  // 27
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // 28
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // 29
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // 2A
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // 2B
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // 2C
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // 2D
    policy({}, TerritoryResponse::perch, ExpandedLifetime::parented, 16, 16),     // 2E
    policy({}, TerritoryResponse::perch, ExpandedLifetime::fixture, 32, 32),      // 2F
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented),    // 30
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::reverse,
           ExpandedLifetime::authored_persistent, 128, 176, 184), // 31
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320),                                                                  // 32
    policy({}, {}, ExpandedLifetime::parented),                                   // 33
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // 34
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::relaunch,
           ExpandedLifetime::authored_persistent, 40, 40),                       // 35
    policy({}, TerritoryResponse::perch, ExpandedLifetime::fixture, 16, 16),     // 36
    policy(EntrancePolicy::fall_from_above, {}, ExpandedLifetime::parented),     // 37
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 112, 112), // 38
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 112, 112), // 39
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96),   // 3A
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96),   // 3B
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::reverse,
           ExpandedLifetime::authored_persistent, 144, 192, 184),                 // 3C
    policy({}, {}, ExpandedLifetime::transient),                                  // 3D
    policy({}, {}, ExpandedLifetime::parented),                                   // 3E
    policy({}, TerritoryResponse::reverse, {}, 128, 176),                         // 3F
    policy({}, {}, ExpandedLifetime::transient),                                  // 40
    policy({}, {}, ExpandedLifetime::parented),                                   // 41
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),                // 42
    policy({}, {}, ExpandedLifetime::transient),                                  // 43
    policy({}, {}, ExpandedLifetime::parented),                                   // 44
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented),    // 45
    policy({}, {}, ExpandedLifetime::parented),                                   // 46
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 112, 112), // 47
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::encounter, 176, 176,
           320), // 48
    policy(EntrancePolicy::emerge_from_pipe, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                                            // 49
    policy({}, {}, ExpandedLifetime::parented),                                // 4A
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 4B
    policy({}, {}, ExpandedLifetime::parented),                                // 4C
    policy({}, {}, ExpandedLifetime::parented),                                // 4D
    policy({}, {}, ExpandedLifetime::parented),                                // 4E
    policy({}, {}, ExpandedLifetime::parented),                                // 4F
    policy({}, {}, ExpandedLifetime::parented),                                // 50
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 51
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // 52
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // 53
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::fixture, 48, 48),   // 54
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                                            // 55
    policy({}, TerritoryResponse::reverse, {}, 128, 176),                      // 56
    policy({}, {}, ExpandedLifetime::transient),                               // 57
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 58
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::fixture, 48, 48),   // 59
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 5A
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::return_to_center,
           ExpandedLifetime::parented, 176, 176, 320),                         // 5B
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // 5C
    policy({}, {}, ExpandedLifetime::parented),                                // 5D
    policy({}, {}, ExpandedLifetime::parented),                                // 5E
    policy({}, {}, ExpandedLifetime::parented),                                // 5F
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // 60
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // 61
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::parented, 176, 176,
           320), // 62
}};

const ActorResource* actor_resource(const std::vector<ActorResource>& actors, std::uint8_t id) {
    if (id >= actors.size() || actors[id].id != id)
        return nullptr;
    return &actors[id];
}

bool resident_from_level_start(const Entity& entity) {
    const bool persistent_home =
        entity.expanded_lifetime == ExpandedLifetime::authored_persistent ||
        entity.expanded_lifetime == ExpandedLifetime::fixture;
    const bool visible_home = entity.entrance == EntrancePolicy::already_present ||
                              (entity.expanded_lifetime == ExpandedLifetime::fixture &&
                               entity.entrance == EntrancePolicy::launch_from_perch);
    return persistent_home && visible_home;
}

} // namespace

void initialize_entity(Entity& entity, const std::vector<ActorResource>& actors, bool preview) {
    const ActorResource* actor = actor_resource(actors, entity.actor);
    if (actor == nullptr)
        return;
    entity.flags = actor->flags;
    entity.dimensions = actor->dimensions;
    entity.health = actor->health;
    entity.speed = 0;
    entity.orientation = 0;
    entity.sprite = preview ? actor->preview_sprite : 0;
    entity.command = 0;
    entity.duration = 0;
    entity.subcounter = 0;
    entity.jump_patrol_step = 0;
    entity.behavior_timer = 0;
    entity.lifetime_ticks = 0;
    entity.facing_right = false;
    entity.carrying_player = false;
    entity.defeat_sequence = false;
    entity.respawn_guarded = false;
}

namespace {

void activate(Entity& entity, WorldPolicy world_policy, const std::vector<ActorResource>& actors,
              GameEvents& events) {
    initialize_entity(entity, actors, world_policy == WorldPolicy::expanded_persistent);
    entity.entrance_ticks = 0;
    if (world_policy == WorldPolicy::expanded_persistent && entity.actor == 0x47)
        entity.lifetime_ticks = 20U * 60U;
    if (world_policy == WorldPolicy::expanded_persistent) {
        switch (entity.entrance) {
        case EntrancePolicy::fall_from_above:
            entity.position.y = -16;
            entity.entrance_ticks =
                static_cast<std::uint16_t>(std::max((entity.authored_position.y + 16) / 2, 1));
            break;
        case EntrancePolicy::rise_from_terrain:
        case EntrancePolicy::emerge_from_pipe:
            entity.position.y = entity.authored_position.y + 16;
            entity.entrance_ticks = 8;
            break;
        case EntrancePolicy::walk_from_territory_edge:
            entity.position.x = entity.territory.left;
            entity.entrance_ticks = static_cast<std::uint16_t>(
                std::max(entity.authored_position.x - entity.territory.left, 1));
            break;
        case EntrancePolicy::already_present:
        case EntrancePolicy::launch_from_perch: break;
        }
    }
    entity.lifecycle =
        entity.entrance_ticks == 0 ? EntityLifecycle::active : EntityLifecycle::entering;
    events.items.push_back({EventType::entity_activated, entity.id, entity.actor});
    if (entity.health >= 0xC0)
        events.items.push_back({EventType::actor_music_requested, entity.id, 0x0B});
}

std::optional<std::size_t> free_slot(const OriginalEntityState& original) {
    for (std::size_t index = 0; index < original.slots.size(); ++index) {
        if (!original.slots[index])
            return index;
    }
    return std::nullopt;
}

} // namespace

ActorPolicy actor_policy(std::uint8_t actor) {
    return actor < actor_policies.size() ? actor_policies[actor] : ActorPolicy{};
}

void seed_entities(EntityWorld& world, const LevelResource& level,
                   const std::vector<ActorResource>& actors) {
    world = {};
    world.entities.reserve(std::max<std::size_t>(level.spawns.size(), 1'024U));
    for (const AuthoredSpawn& spawn : level.spawns) {
        const ActorPolicy policy = actor_policy(spawn.actor);
        world.entities.push_back({
            .id = entity_id(spawn.id),
            .spawn = spawn.id,
            .actor = spawn.actor,
            .authored_actor = spawn.actor,
            .lifecycle = EntityLifecycle::waiting,
            .entrance = policy.entrance,
            .expanded_lifetime = policy.lifetime,
            .territory =
                {
                    .left = spawn.position.x - policy.territory_before,
                    .right = spawn.position.x + policy.territory_after,
                    .response = policy.territory,
                },
            .authored_position = spawn.position,
            .position = spawn.position,
            .velocity = {},
            .trigger_x =
                spawn.progress != 0 ? static_cast<int>(spawn.progress) * 16 : spawn.position.x,
            .activation_before = policy.activation_before,
            .progress = spawn.progress,
            .health = 1,
            .original_slot = std::nullopt,
            .parent = std::nullopt,
            .expert_only = spawn.expert_only,
        });
        initialize_entity(world.entities.back(), actors, true);
    }
    world.authored_count = world.entities.size();
}

void reset_entities(EntityWorld& world, WorldPolicy policy, int checkpoint_x) {
    world.original = {};
    for (std::size_t index = 0; index < world.entities.size(); ++index) {
        Entity& entity = world.entities[index];
        if (index >= world.authored_count) {
            entity.lifecycle = EntityLifecycle::completed;
            entity.visible = false;
            continue;
        }
        if (policy == WorldPolicy::original_streaming ||
            entity.lifecycle == EntityLifecycle::active ||
            entity.lifecycle == EntityLifecycle::entering) {
            entity.lifecycle = EntityLifecycle::waiting;
            entity.visible = false;
            entity.velocity = {};
            entity.actor = entity.authored_actor;
            entity.position = entity.authored_position;
            entity.original_slot.reset();
            entity.parent.reset();
            entity.entrance_ticks = 0;
            entity.lifetime_ticks = 0;
            entity.defeat_sequence = false;
            entity.respawn_guarded = false;
        }
    }

    // Original GameState_02 reconstructs the stream cursor from the four-screen
    // checkpoint progress value $0C + camera / 16.
    if (policy == WorldPolicy::original_streaming) {
        const int checkpoint_progress = 0x0C + checkpoint_x / 16;
        while (world.original.next_spawn < world.authored_count) {
            const Entity& entity = world.entities[world.original.next_spawn];
            const bool discard = entity.progress != 0
                                     ? entity.progress < checkpoint_progress
                                     : entity.authored_position.x + 16 < checkpoint_x;
            if (!discard)
                break;
            ++world.original.next_spawn;
        }
    }
}

void activate_entities(EntityWorld& world, WorldPolicy policy, bool expert_mode, int player_x,
                       int original_camera_x, const std::vector<ActorResource>& actors,
                       GameEvents& events) {
    if (policy == WorldPolicy::expanded_persistent) {
        // Residents begin simulating from their authored home so a wide view
        // never exposes a frozen preview. Concealed and encounter actors keep
        // their player-progress entrance; camera geometry is never a trigger.
        for (std::size_t index = 0; index < world.authored_count; ++index) {
            Entity& entity = world.entities[index];
            if (entity.respawn_guarded) {
                const int player_left = player_x + 13;
                const int player_right = player_x + 18;
                const int actor_left = entity.authored_position.x + 8;
                const int actor_right =
                    actor_left + std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
                if (player_right >= actor_left && player_left < actor_right)
                    continue;
                entity.respawn_guarded = false;
            }
            if (entity.lifecycle != EntityLifecycle::waiting ||
                (entity.expert_only && !expert_mode) ||
                (!resident_from_level_start(entity) &&
                 player_x < entity.trigger_x - entity.activation_before)) {
                continue;
            }
            activate(entity, policy, actors, events);
        }
        return;
    }

    // Original streaming consumes ordered records at the 184-pixel activation
    // edge and stops when all nine ordinary slots are occupied.
    const int activation_edge = original_camera_x + 184;
    while (world.original.next_spawn < world.authored_count) {
        Entity& entity = world.entities[world.original.next_spawn];
        const int activation_x =
            entity.progress != 0 ? entity.trigger_x : entity.authored_position.x;
        if (activation_x > activation_edge)
            return;
        ++world.original.next_spawn;
        if (entity.expert_only && !expert_mode)
            continue;
        const std::optional<std::size_t> slot = free_slot(world.original);
        if (!slot)
            continue;
        world.original.slots[*slot] = world.original.next_spawn - 1U;
        entity.original_slot = *slot;
        if (entity.progress != 0) {
            const int quarter_tile_x = entity.authored_position.x - entity.trigger_x;
            entity.position.x = activation_edge + quarter_tile_x;
        }
        activate(entity, policy, actors, events);
    }
}

void step_entity_entrance(Entity& entity) {
    if (entity.lifecycle != EntityLifecycle::entering)
        return;
    switch (entity.entrance) {
    case EntrancePolicy::fall_from_above:
        entity.position.y = std::min(entity.position.y + 2, entity.authored_position.y);
        break;
    case EntrancePolicy::rise_from_terrain:
    case EntrancePolicy::emerge_from_pipe:
        entity.position.y = std::max(entity.position.y - 2, entity.authored_position.y);
        break;
    case EntrancePolicy::walk_from_territory_edge:
        entity.position.x = std::min(entity.position.x + 1, entity.authored_position.x);
        break;
    case EntrancePolicy::already_present:
    case EntrancePolicy::launch_from_perch: break;
    }
    if (entity.entrance_ticks != 0)
        --entity.entrance_ticks;
    if (entity.entrance_ticks == 0) {
        entity.position = entity.authored_position;
        entity.lifecycle = EntityLifecycle::active;
    }
}

void update_entity_visibility(EntityWorld& world, Recti view, WorldPolicy) {
    constexpr int render_margin = 32;
    const Recti padded_view{
        .x = view.x - render_margin,
        .y = view.y - render_margin,
        .width = view.width + render_margin * 2,
        .height = view.height + render_margin * 2,
    };
    for (Entity& entity : world.entities) {
        entity.visible = (entity.lifecycle == EntityLifecycle::active ||
                          entity.lifecycle == EntityLifecycle::entering) &&
                         padded_view.contains(entity.position);
    }
}

} // namespace sml
