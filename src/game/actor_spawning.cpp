#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {

std::optional<std::size_t> free_original_slot(const EntityWorld& world) {
    for (std::size_t slot = 0; slot < world.original.slots.size(); ++slot) {
        if (!world.original.slots[slot])
            return slot;
    }
    return std::nullopt;
}

std::optional<std::size_t> reusable_dynamic_record(const EntityWorld& world) {
    for (std::size_t index = world.authored_count; index < world.entities.size(); ++index) {
        if (world.entities[index].lifecycle == EntityLifecycle::completed)
            return index;
    }
    return std::nullopt;
}

bool expanded_attack_is_nearby(const GameState& game, const Entity& source) {
    // Global visibility must not turn every horizontal shooter in the stage
    // into an active attacker. These retain their script cadence while far.
    if (!world_rules(game).persistent_entities)
        return true;
    switch (source.actor) {
    case ActorKind::yurarin_boo:
    case ActorKind::gao_or_nyololin:
    case ActorKind::pipe_cannon:
    case ActorKind::roketon: return horizontally_near(game, source, flyer_aggro_range);
    default: return true;
    }
}

void spawn_child(GameState& game, const Entity& source, ActorKind actor) {
    const ActorWorldRules policy = world_rules(game);
    if (definition(game, actor) == nullptr || !expanded_attack_is_nearby(game, source) ||
        (policy.persistent_entities && source.actor == ActorKind::roketon && source.moving_right)) {
        return;
    }
    std::optional<std::size_t> slot;
    std::optional<std::size_t> reusable;
    const ActorPolicy child_policy = actor_policy(actor);
    if (policy.streaming_slots) {
        slot = free_original_slot(game.entities);
        if (!slot)
            return;
    } else {
        const auto children =
            std::ranges::count_if(game.entities.entities, [&source](const Entity& entity) {
                return entity.parent == source.id && entity.lifecycle == EntityLifecycle::active;
            });
        if (children >= 16)
            return;
        reusable = reusable_dynamic_record(game.entities);
    }
    if (!reusable && game.entities.entities.size() >= 1'024U)
        return;

    // Children inherit only the source envelope, never its patrol response.
    // They may cross the boundary and retire beyond the safety margin.
    Territory child_territory = source.territory;
    if (child_territory.right <= child_territory.left) {
        const ActorPolicy source_policy = actor_policy(source.actor);
        child_territory.left = source.authored_position.x - source_policy.territory_before;
        child_territory.right = source.authored_position.x + source_policy.territory_after;
    }
    child_territory.response = TerritoryResponse::none;
    const std::size_t index = reusable.value_or(game.entities.entities.size());
    Entity child{
        .id = {game.entities.next_dynamic_id++},
        .spawn = source.spawn,
        .actor = actor,
        .authored_actor = actor,
        .lifecycle = EntityLifecycle::active,
        .entrance = child_policy.entrance,
        .expanded_lifetime =
            policy.persistent_entities ? ExpandedLifetime::parented : child_policy.lifetime,
        .territory = child_territory,
        .authored_position = source.position,
        .position = source.position,
        .velocity = {},
        .trigger_x = source.trigger_x,
        .activation_before = child_policy.activation_before,
        .progress = source.progress,
        .health = 0,
        .reward = ScoreKind::none,
        .movement = {},
        .bounds = {},
        .speed = source.speed,
        .moving_right = source.moving_right,
        .moving_down = source.moving_down,
        .frame = source.frame,
        .original_slot = slot,
        .parent = source.id,
    };
    if (policy.persistent_entities && actor == ActorKind::ganchan)
        child.lifetime_ticks = boulder_lifetime_ticks;
    initialize_actor(game, child, false);
    if (reusable)
        game.entities.entities[index] = child;
    else
        game.entities.entities.push_back(child);
    if (slot)
        game.entities.original.slots[*slot] = index;
    game.events.items.push_back(actor_event(EventType::actor_spawned, child.id, actor));
}

void explode_all(GameState& game) {
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        entity.actor = ActorKind::explosion;
        entity.command = 0;
        entity.motion_phase = 0;
        entity.motion_interval = 0;
        entity.carrying_player = false;
    }
    game.events.items.push_back({EventType::explosion_requested});
}

} // namespace sml::actor_detail

namespace sml {

using namespace actor_detail;

void spawn_block_actor(GameState& game, ActorKind actor, Vec2i position) {
    if (definition(game, actor) == nullptr)
        return;

    std::optional<std::size_t> reusable;
    const bool shared_content_slot = actor_detail::world_rules(game).streaming_slots &&
                                     !game.rules.enhancements.independent_block_actors;
    if (shared_content_slot) {
        for (std::size_t index = game.entities.authored_count;
             index < game.entities.entities.size(); ++index) {
            const Entity& entity = game.entities.entities[index];
            if (!entity.parent &&
                (entity.actor == ActorKind::platform_source || entity.actor == ActorKind::lift ||
                 entity.actor == ActorKind::ascending_lift)) {
                reusable = index;
                break;
            }
        }
        game.power_up.active = false;
    } else {
        reusable = reusable_dynamic_record(game.entities);
    }
    if (!reusable && game.entities.entities.size() >= 1'024U)
        return;

    const ActorPolicy policy = actor_policy(actor);
    const std::size_t index = reusable.value_or(game.entities.entities.size());
    Entity entity{
        .id = {game.entities.next_dynamic_id++},
        .spawn = {},
        .actor = actor,
        .authored_actor = actor,
        .lifecycle = EntityLifecycle::active,
        .entrance = EntrancePolicy::already_present,
        .expanded_lifetime = policy.lifetime,
        .territory =
            {
                .left = position.x - policy.territory_before,
                .right = position.x + policy.territory_after,
                .response = policy.territory,
            },
        .authored_position = position,
        .position = position,
        .velocity = {},
        .activation_before = policy.activation_before,
        .health = 0,
        .reward = ScoreKind::none,
        .movement = {},
        .bounds = {},
        .speed = {},
        .frame = {},
        .original_slot = std::nullopt,
        .parent = std::nullopt,
    };
    if (shared_content_slot && reusable) {
        entity.speed = game.entities.entities[index].speed;
        entity.moving_right = game.entities.entities[index].moving_right;
        entity.moving_down = game.entities.entities[index].moving_down;
        entity.frame = game.entities.entities[index].frame;
    }
    initialize_actor(game, entity, !shared_content_slot);
    if (reusable)
        game.entities.entities[index] = entity;
    else
        game.entities.entities.push_back(entity);
    game.events.items.push_back(actor_event(EventType::actor_spawned, entity.id, actor));
    game.events.items.push_back(pulse_request(entity.id, pulse_cues::scripted_lift));
}

} // namespace sml
