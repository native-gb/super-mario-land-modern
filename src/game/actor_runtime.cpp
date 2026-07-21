#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {

const ActorResource* definition(const GameState& game, ActorKind actor) {
    const std::size_t index = actor_index(actor);
    if (index >= game.resources.actors.size() || game.resources.actors[index].kind != actor) {
        return nullptr;
    }
    return &game.resources.actors[index];
}

bool actor_solid_at(const GameState& game, int x, int y) {
    const ActorWorldRules policy = world_rules(game);
    if (policy.streamed_collision_edge && game.world.location == WorldLocation::overworld) {
        const int loaded_column = static_cast<int>(game.camera.stream_x) / tile_size + 27;
        if (x >= loaded_column * tile_size)
            return false;
    }
    return blocks_actor(game.world, {x, y});
}

int actor_width(const Entity& entity) {
    return entity.bounds.width;
}

void initialize_actor(GameState& game, Entity& entity, bool new_spawn) {
    const ActorResource* actor = definition(game, entity.actor);
    if (actor == nullptr) {
        entity.lifecycle = EntityLifecycle::completed;
        return;
    }
    if (new_spawn) {
        entity.speed = {};
        entity.moving_right = false;
        entity.moving_down = false;
        entity.frame = {};
        entity.jump_patrol_step = 0;
        entity.behavior_timer = 0;
        entity.carrying_player = false;
    }
    entity.movement = actor->movement;
    entity.bounds = actor->bounds;
    entity.health = actor->hit_points;
    entity.reward = actor->reward;
    entity.command = 0;
    entity.duration = 0;
    entity.motion_phase = 0;
    entity.motion_interval = 0;
    entity.facing_right = entity.moving_right;
}

void transform_actor(GameState& game, Entity& entity, ActorKind actor) {
    if (definition(game, actor) == nullptr) {
        entity.lifecycle = EntityLifecycle::completed;
        return;
    }
    entity.actor = actor;
    const ActorWorldRules policy = world_rules(game);
    if (policy.persistent_entities && actor == ActorKind::ganchan)
        entity.lifetime_ticks = boulder_lifetime_ticks;
    if (policy.persistent_entities) {
        // A terminal replacement chain belongs to the defeated instance, not
        // to an authored actor which happens to share its final actor ID.
        // Recovering actors explicitly return to their own authored identity.
        if (entity.defeat_sequence && actor == entity.authored_actor)
            entity.defeat_sequence = false;
        if (entity.defeat_sequence) {
            entity.expanded_lifetime = ExpandedLifetime::transient;
            entity.territory.response = TerritoryResponse::none;
        } else {
            const ActorPolicy replacement = actor_policy(actor);
            entity.expanded_lifetime = replacement.lifetime;
            entity.territory.response = replacement.territory;
        }
    }
    initialize_actor(game, entity, false);
    game.events.items.push_back(actor_event(EventType::actor_transformed, entity.id, actor));
}

} // namespace sml::actor_detail
