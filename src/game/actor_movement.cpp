#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {

bool territory_blocks(Entity& entity, int next_x) {
    if (entity.territory.response == TerritoryResponse::none ||
        (next_x >= entity.territory.left && next_x <= entity.territory.right)) {
        return false;
    }
    switch (entity.territory.response) {
    case TerritoryResponse::reverse:
    case TerritoryResponse::return_to_center:
    case TerritoryResponse::orbit:
    case TerritoryResponse::relaunch:
        entity.moving_right = !entity.moving_right;
        entity.facing_right = entity.moving_right;
        break;
    case TerritoryResponse::idle:
    case TerritoryResponse::perch:
    case TerritoryResponse::sleep: entity.speed.x = 0; break;
    case TerritoryResponse::none: break;
    }
    return true;
}

void move_actor(GameState& game, Entity& entity) {
    const ActorWorldRules policy = world_rules(game);
    const bool carrying_player = entity.carrying_player;
    entity.carrying_player = false;
    entity.consumed_support_this_tick = true;
    const int x_speed = entity.speed.x;
    if (x_speed != 0) {
        const int direction = entity.moving_right ? 1 : -1;
        const int next_x = entity.position.x + direction * x_speed;
        const int width = actor_width(entity);
        const int wall_x = direction > 0 ? entity.position.x + width : entity.position.x;
        const int edge_x = direction > 0 ? entity.position.x + width - 3 : entity.position.x + 3;
        const bool wall = actor_solid_at(game, wall_x, entity.position.y);
        const bool edge =
            entity.movement.avoids_edges && !actor_solid_at(game, edge_x, entity.position.y + 8);
        const bool territory = policy.territory_limits &&
                               !direction_belongs_to_cycle(entity.actor) &&
                               territory_blocks(entity, next_x);
        const bool reverses =
            entity.movement.horizontal_collision == HorizontalCollision::reverse ||
            entity.movement.horizontal_collision == HorizontalCollision::restart_script;
        if (!territory && (wall || edge) && reverses) {
            entity.moving_right = !entity.moving_right;
            entity.facing_right = entity.moving_right;
        } else if (!territory) {
            entity.position.x = next_x;
            if (carrying_player) {
                const int player_probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
                const bool lower_wall =
                    solid_at_pixel(game.world, {player_probe_x, game.player.position.y + 13}, true);
                const bool upper_wall =
                    game.player.form != PlayerForm::small && !game.player.crouched &&
                    solid_at_pixel(game.world, {player_probe_x, game.player.position.y + 2}, true);
                if (!lower_wall && !upper_wall) {
                    game.player.position.x += direction * x_speed;
                    if (policy.streaming_slots) {
                        if (direction < 0) {
                            game.player.position.x = std::max(
                                game.player.position.x, static_cast<int>(game.camera.stream_x) - 1);
                        } else {
                            const int overflow = game.player.position.x -
                                                 static_cast<int>(game.camera.stream_x) - 64;
                            const int maximum =
                                std::max(world_width(game.world) - original_view_width, 0);
                            game.camera.stream_x = std::min(
                                game.camera.stream_x + static_cast<float>(std::max(overflow, 0)),
                                static_cast<float>(maximum));
                            if (game.rules.view == ViewLayout::original_frame)
                                game.camera.x = game.camera.stream_x;
                        }
                    }
                }
            }
        }
    }

    const int y_speed = entity.speed.y;
    if (y_speed == 0)
        return;
    const int direction = entity.moving_down ? 1 : -1;
    const int height = entity.bounds.movement_height / tile_size;
    const int probe_y =
        direction > 0 ? entity.position.y + 8 : entity.position.y - (height - 1) * 8;
    const int collision_probe_y =
        policy.predictive_floor_probe && direction > 0 ? probe_y + y_speed : probe_y;
    const bool wall = actor_solid_at(game, entity.position.x + 4, collision_probe_y);
    const VerticalCollision response =
        direction > 0 ? entity.movement.downward_collision : entity.movement.upward_collision;
    if (wall && response == VerticalCollision::reverse) {
        entity.moving_down = !entity.moving_down;
        return;
    }
    if (wall && response == VerticalCollision::restart_script) {
        if (policy.predictive_floor_probe && direction > 0) {
            const int tile_top =
                level_top + ((collision_probe_y - level_top) / tile_size) * tile_size;
            entity.position.y = tile_top - 8;
        }
        entity.command = 0;
        entity.duration = 0;
        return;
    }
    entity.position.y += direction * y_speed;
    if (carrying_player)
        game.player.position.y += direction * y_speed;
}

} // namespace sml::actor_detail
