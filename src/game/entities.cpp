#include "game/entities.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr int first_spawn_progress = 12;

const ActorResource* actor_resource(const std::vector<ActorResource>& actors, ActorKind kind) {
    const std::size_t index = actor_index(kind);
    if (index >= actors.size() || actors[index].kind != kind)
        return nullptr;
    return &actors[index];
}

} // namespace

void initialize_entity(Entity& entity, const std::vector<ActorResource>& actors, bool preview) {
    const ActorResource* actor = actor_resource(actors, entity.actor);
    if (actor == nullptr)
        return;

    entity.movement = actor->movement;
    entity.bounds = actor->bounds;
    entity.health = actor->hit_points;
    entity.reward = actor->reward;
    entity.speed = {};
    entity.moving_right = false;
    entity.moving_down = false;
    entity.frame = preview ? actor->preview_frame : ActorFrameId{};
    entity.command = 0;
    entity.duration = 0;
    entity.motion_phase = 0;
    entity.motion_interval = 0;
    entity.jump_patrol_step = 0;
    entity.behavior_timer = 0;
    entity.lifetime_ticks = 0;
    entity.facing_right = false;
    entity.carrying_player = false;
    entity.defeat_sequence = false;
    entity.respawn_guarded = false;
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
            .reward = ScoreKind::none,
            .movement = {},
            .bounds = {},
            .speed = {},
            .frame = {},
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
    if (policy != WorldPolicy::original_streaming)
        return;
    const int checkpoint_progress = first_spawn_progress + checkpoint_x / 16;
    while (world.original.next_spawn < world.authored_count) {
        const Entity& entity = world.entities[world.original.next_spawn];
        const bool discard = entity.progress != 0 ? entity.progress < checkpoint_progress
                                                  : entity.authored_position.x + 16 < checkpoint_x;
        if (!discard)
            break;
        ++world.original.next_spawn;
    }
}

} // namespace sml
