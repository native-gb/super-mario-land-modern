#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {
namespace {

constexpr int original_retirement_right = 224;
constexpr int actor_retirement_bottom = 176;
constexpr int actor_retirement_top = -16;

} // namespace

void constrain_expanded_vertical_cycle(Entity& entity) {
    // These decoded cycles were originally bounded by screen retirement.
    // Persistent actors instead rebound inside an authored vertical lane.
    if (entity.parent && entity.actor == ActorKind::chicken)
        return;
    int radius = 0;
    switch (entity.actor) {
    case ActorKind::yurarin: radius = 40; break;
    case ActorKind::gunion: radius = 24; break;
    case ActorKind::yurarin_boo: radius = 80; break;
    case ActorKind::roketon:
    case ActorKind::chicken: radius = 64; break;
    default: return;
    }
    const int top = std::max(entity.authored_position.y - radius, -16);
    const int bottom = std::min(entity.authored_position.y + radius, 175);
    if (entity.position.y < top) {
        entity.position.y = top;
        entity.moving_down = true;
    } else if (entity.position.y > bottom) {
        entity.position.y = bottom;
        entity.moving_down = false;
    }
}

bool uses_complete_stage_envelope(const Entity& entity) {
    // Horizontal shooter rounds remain real world-space actors throughout the
    // stage. The source encounter envelope must not behave like the original
    // 160x144 clipping edge.
    return entity.actor == ActorKind::fireball || entity.actor == ActorKind::ganchan ||
           entity.actor == ActorKind::pipe_cannon_shot || entity.actor == ActorKind::gira;
}

bool retire_expanded_child(const GameState& game, Entity& entity) {
    // Horizontal children can remain within stage Y forever. Source-relative
    // X retirement keeps their owner firing without a global camera test.
    if (!entity.parent)
        return false;
    if (uses_complete_stage_envelope(entity)) {
        const int stage_width = world_width(game.world);
        const bool outside = entity.position.x + actor_width(entity) < -child_retirement_margin ||
                             entity.position.x > stage_width + child_retirement_margin;
        if (!outside)
            return false;
        entity.lifecycle = EntityLifecycle::completed;
        entity.visible = false;
        return true;
    }
    const bool outside =
        entity.position.x + actor_width(entity) < entity.territory.left - child_retirement_margin ||
        entity.position.x > entity.territory.right + child_retirement_margin;
    if (!outside)
        return false;
    entity.lifecycle = EntityLifecycle::completed;
    entity.visible = false;
    return true;
}

void release_original_slot(EntityWorld& world, Entity& entity) {
    if (!entity.original_slot)
        return;
    world.original.slots[*entity.original_slot].reset();
    entity.original_slot.reset();
}

} // namespace sml::actor_detail

namespace sml {

using namespace actor_detail;

void step_actors_after_contacts(GameState& game, bool settle_support) {
    const ActorWorldRules policy = world_rules(game);
    std::vector<std::size_t> deferred_retirements;
    const auto step_entity = [&game, &deferred_retirements, policy](std::size_t index) {
        if (index >= game.entities.entities.size())
            return;
        Entity& entity = game.entities.entities[index];
        entity.consumed_support_this_tick = false;
        if (entity.lifecycle == EntityLifecycle::entering) {
            step_entity_entrance(entity);
            return;
        }
        if (entity.lifecycle != EntityLifecycle::active)
            return;
        if (policy.persistent_entities && entity.actor == ActorKind::ganchan &&
            entity.lifetime_ticks != 0 && --entity.lifetime_ticks == 0) {
            spawn_block_fragments(game, {entity.position.x + 8, entity.position.y});
            entity.lifecycle = EntityLifecycle::completed;
            entity.visible = false;
            return;
        }
        tick_actor(game, entity);
        if (entity.lifecycle != EntityLifecycle::active) {
            release_original_slot(game.entities, entity);
            return;
        }
        if (policy.persistent_entities) {
            constrain_expanded_vertical_cycle(entity);
            if (retire_expanded_child(game, entity))
                return;
            if (entity.position.y >= 176 || entity.position.y < -32) {
                if (entity.territory.response == TerritoryResponse::relaunch) {
                    entity.lifecycle = EntityLifecycle::waiting;
                    entity.position = entity.authored_position;
                    entity.command = 0;
                    entity.duration = 0;
                    entity.visible = false;
                } else if (entity.expanded_lifetime == ExpandedLifetime::transient ||
                           entity.expanded_lifetime == ExpandedLifetime::parented) {
                    entity.lifecycle = EntityLifecycle::completed;
                    entity.visible = false;
                } else {
                    entity.position.y = std::clamp(entity.position.y, -16, 175);
                    entity.moving_down = !entity.moving_down;
                }
            }
            return;
        }
        const int screen_x = entity.position.x - static_cast<int>(game.camera.stream_x) + 8;
        if (screen_x < 0 || screen_x >= original_retirement_right ||
            entity.position.y >= actor_retirement_bottom ||
            entity.position.y < actor_retirement_top) {
            entity.lifecycle = EntityLifecycle::completed;
            deferred_retirements.push_back(index);
        }
    };

    if (policy.streaming_slots) {
        // The cartridge dispatches physical slots in order. A parent can put
        // a child in an earlier free slot, in which case that child does not
        // receive its first interpreter tick until the next game step.
        for (std::size_t slot = 0; slot < game.entities.original.slots.size(); ++slot) {
            const std::optional<std::size_t> index = game.entities.original.slots[slot];
            if (index)
                step_entity(*index);
        }
        // The dedicated block-item actor and explicit test/debug fixtures do
        // not occupy one of the nine ordinary slots.
        const std::size_t count = game.entities.entities.size();
        for (std::size_t index = 0; index < count; ++index) {
            const Entity& entity = game.entities.entities[index];
            if (!entity.original_slot && (entity.lifecycle == EntityLifecycle::active ||
                                          entity.lifecycle == EntityLifecycle::entering)) {
                step_entity(index);
            }
        }
        for (const std::size_t index : deferred_retirements) {
            Entity& entity = game.entities.entities[index];
            release_original_slot(game.entities, entity);
            game.events.items.push_back(
                actor_event(EventType::entity_retired, entity.id, entity.actor));
        }
    } else {
        for (std::size_t index = 0; index < game.entities.entities.size(); ++index)
            step_entity(index);
    }
    if (settle_support)
        settle_player_on_platform(game, false);
}

void settle_player_on_actor(GameState& game, bool include_moved_actors) {
    settle_player_on_platform(game, include_moved_actors);
}

void step_actors(GameState& game) {
    (void)resolve_actor_contacts(game);
    step_actors_after_contacts(game);
}

} // namespace sml
