#include "tools/scenario_observation_internal.hpp"

namespace sml::scenario::observation_detail {
namespace {

bool entity_alive(const Entity& entity) {
    return entity.lifecycle == EntityLifecycle::entering ||
           entity.lifecycle == EntityLifecycle::active;
}

std::uint8_t packed_speed(const Entity& entity) {
    return static_cast<std::uint8_t>((entity.speed.y << 4) | entity.speed.x);
}

std::uint8_t packed_speed(const PowerUp& item) {
    return static_cast<std::uint8_t>((item.speed.y << 4) | item.speed.x);
}

std::uint8_t packed_orientation(const Entity& entity) {
    return static_cast<std::uint8_t>((entity.moving_right ? 1U : 0U) |
                                     (entity.moving_down ? 2U : 0U));
}

std::uint8_t packed_orientation(const PowerUp& item) {
    return static_cast<std::uint8_t>((item.moving_right ? 1U : 0U) | (item.moving_down ? 2U : 0U));
}

std::uint8_t packed_power_up_frame(PowerUpFrame frame) {
    switch (frame) {
    case PowerUpFrame::none: return 0;
    case PowerUpFrame::mushroom: return 0x16;
    case PowerUpFrame::heart: return 0x17;
    case PowerUpFrame::star: return 0x19;
    case PowerUpFrame::flower_one: return 0x1A;
    case PowerUpFrame::flower_two: return 0x1B;
    }
    return 0;
}

std::uint8_t packed_flags(const ActorMovementRules& movement) {
    const auto vertical = [](VerticalCollision collision, std::uint8_t reverse,
                             std::uint8_t restart) {
        return collision == VerticalCollision::reverse          ? reverse
               : collision == VerticalCollision::restart_script ? restart
               : collision == VerticalCollision::ignore_contact ? reverse * 2U
                                                                : std::uint8_t{0};
    };
    return static_cast<std::uint8_t>(
        (movement.avoids_edges ? 1U : 0U) | (movement.waits_for_ground ? 2U : 0U) |
        (movement.horizontal_collision == HorizontalCollision::reverse          ? 4U
         : movement.horizontal_collision == HorizontalCollision::restart_script ? 12U
         : movement.horizontal_collision == HorizontalCollision::ignore_contact ? 8U
                                                                                : 0U) |
        vertical(movement.downward_collision, 0x10U, 0x30U) |
        vertical(movement.upward_collision, 0x40U, 0xC0U));
}

std::uint8_t packed_flags(const Entity& entity) {
    return packed_flags(entity.movement);
}

std::uint8_t packed_flags(const PowerUp& item) {
    return packed_flags(item.movement);
}

std::uint8_t packed_dimensions(const Entity& entity) {
    // The cartridge's shared defeat actor stores zero in its packed collision
    // byte; decoded gameplay correctly sees the effective 8x8 bounds.
    if (entity.actor == ActorKind::unknown_0d)
        return 0;
    return static_cast<std::uint8_t>((entity.bounds.supports_player ? 0x80U : 0U) |
                                     ((entity.bounds.width * 2) & 0x70) |
                                     ((entity.bounds.height / 8) & 0x0F));
}

std::uint8_t packed_subcounter(const Entity& entity) {
    return static_cast<std::uint8_t>((entity.motion_phase << 4U) | entity.motion_interval);
}

std::uint8_t packed_subcounter(const PowerUp& item) {
    return static_cast<std::uint8_t>((item.motion_phase << 4U) | item.motion_interval);
}

std::uint8_t packed_health(const Entity& entity) {
    const std::uint8_t reward = entity.reward == ScoreKind::points_400    ? 0x40U
                                : entity.reward == ScoreKind::points_800  ? 0x80U
                                : entity.reward == ScoreKind::points_5000 ? 0xC0U
                                                                          : 0U;
    return static_cast<std::uint8_t>(reward | static_cast<std::uint8_t>(entity.health));
}

std::uint8_t entity_script(const GameState& game, const Entity& entity) {
    const std::size_t index = actor_index(entity.actor);
    if (index >= game.resources.actors.size())
        return 0;
    const ActorResource& actor = game.resources.actors[index];
    if (entity.command >= actor.commands.size())
        return 0;
    return actor.commands[entity.command].script_offset;
}

Json enemy_json(const GameState& game, const Entity& entity, std::size_t slot) {
    return {
        {"slot", slot},
        {"id", actor_id(entity.actor)},
        {"speed", packed_speed(entity)},
        {"y", entity.position.y + 16},
        {"x",
         static_cast<std::uint8_t>(entity.position.x - static_cast<int>(game.camera.stream_x) + 8)},
        {"script", entity_script(game, entity)},
        {"orientation", packed_orientation(entity)},
        {"sprite", entity.frame.index},
        {"flags", packed_flags(entity)},
        {"duration", entity.duration},
        {"subcounter", packed_subcounter(entity)},
        {"dimensions", packed_dimensions(entity)},
        {"carrying", entity.carrying_player ? 1 : 0},
        {"health", packed_health(entity)},
    };
}

const Entity* reserved_actor(const GameState& game) {
    if (game.entities.entities.size() <= original_actor_slots)
        return nullptr;
    const Entity& entity = game.entities.entities[original_actor_slots];
    return entity_alive(entity) && !entity.original_slot ? &entity : nullptr;
}

} // namespace

Json enemy_slots(const GameState& game) {
    Json result = Json::array();
    for (std::size_t slot = 0; slot < game.entities.original.slots.size(); ++slot) {
        const std::optional<std::size_t> index = game.entities.original.slots[slot];
        if (!index || *index >= game.entities.entities.size())
            continue;
        const Entity& entity = game.entities.entities[*index];
        if (entity_alive(entity))
            result.push_back(enemy_json(game, entity, slot));
    }
    return result;
}

Json actor_observation(const GameState& game, ObservationMemory& memory) {
    const Entity* reserved = reserved_actor(game);
    const PowerUp& item = game.power_up;
    if (item.active) {
        memory.power_up = item;
        memory.have_power_up = true;
    }
    const PowerUp& values = memory.have_power_up ? memory.power_up : item;
    const bool active = reserved != nullptr || item.active;
    const int camera = observed_camera(game);

    Json superballs = Json::array();
    for (const Superball& ball : game.projectiles.superballs) {
        if (!ball.active)
            continue;
        const std::uint8_t status = static_cast<std::uint8_t>((ball.moving_right ? 0x01U : 0x02U) |
                                                              (ball.moving_up ? 0x04U : 0x08U));
        superballs.push_back({{"status", status},
                              {"cooldown", 12},
                              {"ttl", ball.ttl},
                              {"x", static_cast<std::uint8_t>(ball.position.x - camera)},
                              {"y", ball.position.y},
                              {"tile", 0x60}});
    }

    const Superball& first = game.projectiles.superballs.front();
    Json fragments = Json::array();
    for (const BlockFragment& fragment : game.item_effects.block_fragments) {
        const int status = !fragment.active                               ? 0
                           : fragment.phase == BlockFragmentPhase::rising ? 1
                                                                          : 2;
        fragments.push_back(
            {{"active", fragment.active},
             {"status", status},
             {"curve", fragment.active && fragment.phase == BlockFragmentPhase::finished
                           ? 0xFF
                           : fragment.trajectory_step},
             {"x", static_cast<std::uint8_t>(fragment.position.x)},
             {"y", fragment.position.y},
             {"moving_left", fragment.moving_left}});
    }

    Json vehicle = Json::array();
    for (const VehicleProjectile& projectile : game.vehicle.projectiles) {
        vehicle.push_back(
            {{"active", projectile.active},
             {"status", projectile.active ? (projectile.facing_left ? 0x0A : 0x09) : 0},
             {"x", projectile.active ? projectile.screen_x : 0},
             {"y", projectile.active ? projectile.y : 0}});
    }

    return {
        {"power_up",
         {{"active", active},
          {"id", reserved != nullptr ? actor_id(reserved->actor)
                 : item.active       ? actor_id(item.kind)
                                     : invalid_actor_id},
          {"speed", reserved != nullptr ? packed_speed(*reserved) : packed_speed(values)},
          {"x", static_cast<std::uint8_t>(reserved != nullptr ? reserved->position.x - camera + 8
                                                              : values.position.x - camera)},
          {"y", reserved != nullptr ? reserved->position.y + 16 : values.position.y},
          {"script", reserved != nullptr ? entity_script(game, *reserved) : values.command_offset},
          {"orientation",
           reserved != nullptr ? packed_orientation(*reserved) : packed_orientation(values)},
          {"sprite", reserved != nullptr    ? reserved->frame.index
                     : memory.have_power_up ? packed_power_up_frame(values.frame)
                                            : 0},
          {"flags", reserved != nullptr ? packed_flags(*reserved) : packed_flags(values)},
          {"duration", reserved != nullptr ? reserved->duration : values.duration},
          {"subcounter",
           reserved != nullptr ? packed_subcounter(*reserved) : packed_subcounter(values)},
          {"dimensions", reserved != nullptr ? packed_dimensions(*reserved)
                                             : (memory.have_power_up ? 0x11 : 0)}}},
        {"superball",
         {{"active", first.active},
          {"status", first.active ? static_cast<std::uint8_t>((first.moving_right ? 0x01U : 0x02U) |
                                                              (first.moving_up ? 0x04U : 0x08U))
                                  : 0},
          {"cooldown", 12},
          {"ttl", first.ttl},
          {"x", static_cast<std::uint8_t>(first.position.x - camera)},
          {"y", first.position.y},
          {"tile", 0x60}}},
        {"superballs", superballs},
        {"block_fragments", fragments},
        {"vehicle_projectiles", vehicle},
    };
}

std::uint8_t last_event_value(const GameState& game, EventType type) {
    for (auto event = game.events.items.rbegin(); event != game.events.items.rend(); ++event) {
        if (event->type != type)
            continue;
        if (type == EventType::actor_noise_requested)
            return event->noise_cue.value;
        if (type == EventType::actor_pulse_requested)
            return event->pulse_cue.value;
        return static_cast<std::uint8_t>(event->value);
    }
    return 0;
}

} // namespace sml::scenario::observation_detail
