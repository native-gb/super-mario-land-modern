#include "game/entities.hpp"

#include <algorithm>

namespace sml {
namespace {

bool resident_from_level_start(const Entity& entity) {
    const bool persistent_home =
        entity.expanded_lifetime == ExpandedLifetime::authored_persistent ||
        entity.expanded_lifetime == ExpandedLifetime::fixture;
    const bool visible_home = entity.entrance == EntrancePolicy::already_present ||
                              (entity.expanded_lifetime == ExpandedLifetime::fixture &&
                               entity.entrance == EntrancePolicy::launch_from_perch);
    return persistent_home && visible_home;
}

void activate(Entity& entity, WorldPolicy policy, const std::vector<ActorResource>& actors,
              GameEvents& events) {
    initialize_entity(entity, actors, policy == WorldPolicy::expanded_persistent);
    entity.entrance_ticks = 0;
    if (policy == WorldPolicy::expanded_persistent && entity.actor == ActorKind::ganchan)
        entity.lifetime_ticks = 20U * 60U;

    if (policy == WorldPolicy::expanded_persistent) {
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
    events.items.push_back(actor_event(EventType::entity_activated, entity.id, entity.actor));
    if (entity.reward == ScoreKind::points_5000)
        events.items.push_back(music_request(entity.id, music_cues::scripted_boss));
}

std::optional<std::size_t> free_slot(const OriginalEntityState& original) {
    for (std::size_t index = 0; index < original.slots.size(); ++index) {
        if (!original.slots[index])
            return index;
    }
    return std::nullopt;
}

void activate_expanded(EntityWorld& world, bool expert_mode, int player_x,
                       const std::vector<ActorResource>& actors, GameEvents& events) {
    // Residents begin simulating from their authored home so a wide view never
    // exposes a frozen preview. Concealed actors retain progress entrances.
    for (std::size_t index = 0; index < world.authored_count; ++index) {
        Entity& entity = world.entities[index];
        if (entity.respawn_guarded) {
            const int player_left = player_x + 13;
            const int player_right = player_x + 18;
            const int actor_left = entity.authored_position.x + 8;
            const int actor_right = actor_left + entity.bounds.width;
            if (player_right >= actor_left && player_left < actor_right)
                continue;
            entity.respawn_guarded = false;
        }
        if (entity.lifecycle != EntityLifecycle::waiting || (entity.expert_only && !expert_mode) ||
            (!resident_from_level_start(entity) &&
             player_x < entity.trigger_x - entity.activation_before)) {
            continue;
        }
        activate(entity, WorldPolicy::expanded_persistent, actors, events);
    }
}

void activate_original(EntityWorld& world, bool expert_mode, int camera_x,
                       const std::vector<ActorResource>& actors, GameEvents& events) {
    // Original streaming consumes ordered records at the 184-pixel activation
    // edge and stops when all nine ordinary slots are occupied.
    const int activation_edge = camera_x + 184;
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
        activate(entity, WorldPolicy::original_streaming, actors, events);
    }
}

} // namespace

void activate_entities(EntityWorld& world, WorldPolicy policy, bool expert_mode, int player_x,
                       int original_camera_x, const std::vector<ActorResource>& actors,
                       GameEvents& events) {
    if (policy == WorldPolicy::expanded_persistent)
        activate_expanded(world, expert_mode, player_x, actors, events);
    else
        activate_original(world, expert_mode, original_camera_x, actors, events);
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
