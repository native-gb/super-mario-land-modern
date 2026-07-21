#include "game/vehicle_internal.hpp"

#include "game/actors.hpp"
#include "game/items.hpp"

#include <algorithm>
#include <cstddef>

namespace sml::vehicle_detail {

int actor_width(const Entity& entity) {
    return entity.bounds.width;
}

int actor_height(const Entity& entity) {
    return entity.bounds.height;
}

bool projectile_hits_actor(GameState& game, VehicleProjectile& projectile) {
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        const int left = entity.position.x - stream_x(game) + 8;
        const int top = entity.position.y + 24 - actor_height(entity);
        if (projectile.screen_x + 4 < left || projectile.screen_x >= left + actor_width(entity) ||
            projectile.y + 3 < top || projectile.y >= top + actor_height(entity)) {
            continue;
        }
        const VehicleHit result = hit_actor_with_vehicle(
            game, entity, Vec2i{stream_x(game) + projectile.screen_x - 8, projectile.y - 24});
        if (result == VehicleHit::immune)
            continue;
        if (result == VehicleHit::final_boss_defeated)
            game.vehicle.final_boss_defeated = true;
        projectile = {};
        return true;
    }
    return false;
}

void step_projectiles(GameState& game) {
    for (std::size_t slot = 0; slot < game.vehicle.projectiles.size(); ++slot) {
        VehicleProjectile& projectile = game.vehicle.projectiles[slot];
        if (!game.rules.enhancements.extended_vehicle_projectiles && slot >= 3U) {
            projectile = {};
            continue;
        }
        if (!projectile.active)
            continue;
        projectile.screen_x += 2;
        if (projectile.screen_x >= projectile_right_bound(game)) {
            projectile = {};
            continue;
        }

        const int x = stream_x(game) + projectile.screen_x - 6;
        const int y = projectile.y - 10;
        const TerrainRole terrain = terrain_at_pixel(game.world, {x, y});
        if (terrain == TerrainRole::breakable_block || terrain == TerrainRole::reusable_block) {
            const std::optional<TilePosition> position = tile_position(game, x, y);
            if (position)
                break_block_with_projectile(
                    game, *position, {stream_x(game) + projectile.screen_x, projectile.y + 6});
        }
        if (blocks_vehicle(terrain)) {
            projectile = {};
            continue;
        }
        (void)projectile_hits_actor(game, projectile);
    }
}

void fire_projectile(GameState& game, const StepInput& input) {
    if (game.vehicle.fire_timer != 0)
        --game.vehicle.fire_timer;
    const bool new_shot = input.pressed.jump || input.pressed.powerball;
    const bool held_marine_trigger = input.held.jump;
    if (game.vehicle.fire_timer != 0 || (!new_shot && !held_marine_trigger))
        return;
    auto last = game.vehicle.projectiles.begin() +
                (game.rules.enhancements.extended_vehicle_projectiles
                     ? static_cast<std::ptrdiff_t>(game.vehicle.projectiles.size())
                     : 3);
    const auto free = std::find_if(game.vehicle.projectiles.begin(), last,
                                   [](const VehicleProjectile& shot) { return !shot.active; });
    if (free == last)
        return;
    const bool firing_left = input.held.left;
    const int anchor_x = player_screen_x(game) + 16;
    *free = {
        .active = true,
        .facing_left = firing_left,
        .screen_x = anchor_x + (firing_left ? -8 : 2),
        .y = game.player.position.y + 20,
    };
    game.vehicle.fire_timer = 13;
    game.events.items.push_back({EventType::vehicle_shot_fired});
}

} // namespace sml::vehicle_detail
