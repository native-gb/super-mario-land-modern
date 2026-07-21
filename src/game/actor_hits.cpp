#include "game/actors_internal.hpp"

#include "game/state.hpp"

namespace sml::actor_detail {

bool apply_hit(GameState& game, Entity& entity, ActorHit hit) {
    const ActorResource* actor = definition(game, entity.actor);
    const std::size_t index = static_cast<std::size_t>(hit);
    if (actor == nullptr || index >= actor->hit_responses.size())
        return false;

    const HitResponse response = actor->hit_responses[index];
    if (response.kind == HitResponseKind::none)
        return false;
    if (response.kind == HitResponseKind::defeat) {
        entity.lifecycle = EntityLifecycle::defeated;
        return true;
    }
    transform_actor(game, entity, response.actor);
    return entity.lifecycle == EntityLifecycle::active;
}

void prepare_defeat_animation(Entity& entity) {
    if (entity.lifecycle != EntityLifecycle::active)
        return;

    // Expanded roaming belongs to the living actor. A transformed defeat
    // sprite gets one authored death arc, then retires beyond the stage.
    entity.expanded_lifetime = ExpandedLifetime::transient;
    entity.territory.response = TerritoryResponse::none;
    entity.defeat_sequence = true;
}

} // namespace sml::actor_detail
