#include "game/projectiles.hpp"

#include "game/actors.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <optional>

namespace sml {
namespace {

constexpr int original_right_edge = 162;
constexpr int original_left_edge = 4;
constexpr int stage_projectile_top = 16;
constexpr int stage_projectile_bottom = 168;
constexpr std::uint8_t projectile_lifetime = 255;

void remove(Superball& ball) {
    // Retirement clears gameplay direction and the vertical anchor. Preserve
    // the last horizontal position/lifetime exactly as the public baseline;
    // neither participates again until the slot is replaced by a new shot.
    ball.active = false;
    ball.moving_right = false;
    ball.moving_up = false;
    ball.position.y = 0;
}

int actor_width(const Entity& entity) {
    return entity.bounds.width;
}

int actor_height(const Entity& entity) {
    return entity.bounds.height;
}

std::optional<std::size_t> touch_tile(GameState& game, int raw_x, int raw_y) {
    // Superballs retain their hardware-biased X/Y anchors. Converting them at
    // this boundary preserves the ROM's top-row exclusion and exact probe cell.
    const int x = raw_x - 8;
    const int y = raw_y - level_top;
    if (x < 0 || y < level_top)
        return std::nullopt;
    const auto column = static_cast<std::size_t>(x / tile_size);
    const auto row = static_cast<std::size_t>((y - level_top) / tile_size);
    if (column >= game.world.columns.size() || row >= level_rows)
        return std::nullopt;
    const TerrainRole terrain = terrain_at(game.world, column, row);
    if (terrain == TerrainRole::coin) {
        (void)replace_terrain(game.world, column, row, TerrainReplacement::blank);
        game.pending_coin_award = 1;
    }
    return blocks_projectile(terrain) ? std::optional<std::size_t>(column * level_rows + row)
                                      : std::nullopt;
}

bool hit_actor(GameState& game, Superball& ball) {
    const int projectile_left = ball.position.x - 8;
    const int projectile_right = projectile_left + 4;
    const int projectile_top = ball.position.y - 16;
    const int projectile_bottom = projectile_top + 3;
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        const int enemy_left = entity.position.x;
        const int enemy_right = enemy_left + actor_width(entity);
        const int enemy_bottom = entity.position.y + 8;
        const int enemy_top = enemy_bottom - actor_height(entity);
        if (projectile_right < enemy_left || projectile_left >= enemy_right ||
            projectile_bottom < enemy_top || projectile_top >= enemy_bottom) {
            continue;
        }
        if (!hit_actor_with_superball(game, entity))
            continue;
        ball.position.x = static_cast<int>(game.camera.stream_x);
        remove(ball);
        return true;
    }
    return false;
}

void step_superball(GameState& game, Superball& ball) {
    if (ball.ttl == 0) {
        remove(ball);
        return;
    }
    --ball.ttl;

    ball.position.x += ball.moving_right ? 2 : -2;
    if (game.rules.world == WorldPolicy::original_streaming) {
        const int screen_x = ball.position.x - static_cast<int>(game.camera.stream_x);
        if ((ball.moving_right && screen_x >= original_right_edge) ||
            (!ball.moving_right && screen_x < original_left_edge)) {
            remove(ball);
            return;
        }
    }
    const int horizontal_x = ball.position.x + (ball.moving_right ? 3 : -2);
    const std::optional<std::size_t> horizontal = touch_tile(game, horizontal_x, ball.position.y);

    std::optional<std::size_t> vertical;
    if (ball.moving_up) {
        ball.position.y -= 2;
        if (ball.position.y < stage_projectile_top) {
            remove(ball);
            return;
        }
        vertical = touch_tile(game, ball.position.x, ball.position.y - 1);
    } else {
        ball.position.y += 2;
        if (ball.position.y >= stage_projectile_bottom) {
            remove(ball);
            return;
        }
        vertical = touch_tile(game, ball.position.x, ball.position.y + 4);
    }

    bool reverse_horizontal = horizontal.has_value();
    bool reverse_vertical = vertical.has_value();
    if (game.rules.enhancements.axis_separated_superball_reflection && horizontal && vertical) {
        const bool same_tile = horizontal == vertical;
        const bool same_row = (*horizontal % level_rows) == (*vertical % level_rows);
        const bool same_column = (*horizontal / level_rows) == (*vertical / level_rows);

        // One tile reported by both sequential probes is the cartridge bug
        // fixed by the reference implementation. Adjacent contacts along one
        // row or column are likewise one surface. Only contacts separated on
        // both axes describe two sides reached during this frame.
        if (same_tile || same_row)
            reverse_horizontal = false;
        else if (same_column)
            reverse_vertical = false;
    }
    if (reverse_horizontal)
        ball.moving_right = !ball.moving_right;
    if (reverse_vertical)
        ball.moving_up = !ball.moving_up;
    (void)hit_actor(game, ball);
}

} // namespace

void clear_superballs(GameState& game) {
    game.projectiles = {};
}

void step_superballs(GameState& game, const StepInput& input) {
    const bool active = std::ranges::any_of(game.projectiles.superballs,
                                            [](const Superball& ball) { return ball.active; });
    const bool can_fire = game.rules.enhancements.two_superballs || !active;
    const auto free = std::ranges::find_if(game.projectiles.superballs,
                                           [](const Superball& ball) { return !ball.active; });
    if (game.player.form == PlayerForm::fire && input.pressed.powerball && can_fire &&
        free != game.projectiles.superballs.end()) {
        const int anchor_x = game.player.position.x + 16;
        *free = {
            .active = true,
            .moving_right = !game.player.facing_left,
            .moving_up = false,
            .ttl = projectile_lifetime,
            .position = {anchor_x + (game.player.facing_left ? -8 : 2),
                         game.player.position.y + 20},
        };
        game.events.items.push_back({EventType::superball_fired});
    }
    for (Superball& ball : game.projectiles.superballs) {
        if (ball.active)
            step_superball(game, ball);
    }
}

} // namespace sml
