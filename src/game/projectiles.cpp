#include "game/projectiles.hpp"

#include "game/actors.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <optional>

namespace sml {
namespace {

void remove(Superball& ball) {
    ball.active = false;
    ball.status = 0;
    ball.y = 0;
}

int actor_width(const Entity& entity) {
    return std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
}

int actor_height(const Entity& entity) {
    return std::max(8, static_cast<int>(entity.dimensions & 0x0FU) * 8);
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
    const std::uint8_t tile = tile_at(game.world, column, row);
    if (tile == 0xF4) {
        (void)set_tile(game.world, column, row, 0x2C);
        game.pending_coin_award = 1;
    }
    return tile >= 0x60 ? std::optional<std::size_t>(column * level_rows + row) : std::nullopt;
}

bool hit_actor(GameState& game, Superball& ball) {
    const int projectile_left = ball.world_x - 8;
    const int projectile_right = projectile_left + 4;
    const int projectile_top = ball.y - 16;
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
        ball.world_x = static_cast<int>(game.camera.stream_x);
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

    const bool moving_right = (ball.status & 1U) != 0;
    ball.world_x += moving_right ? 2 : -2;
    if (game.rules.world == WorldPolicy::original_streaming) {
        const int screen_x = ball.world_x - static_cast<int>(game.camera.stream_x);
        if ((moving_right && screen_x >= 0xA2) || (!moving_right && screen_x < 4)) {
            remove(ball);
            return;
        }
    }
    const int horizontal_x = ball.world_x + (moving_right ? 3 : -2);
    const std::optional<std::size_t> horizontal = touch_tile(game, horizontal_x, ball.y);

    std::optional<std::size_t> vertical;
    const bool moving_up = (ball.status & 4U) != 0;
    if (moving_up) {
        ball.y -= 2;
        if (ball.y < 0x10) {
            remove(ball);
            return;
        }
        vertical = touch_tile(game, ball.world_x, ball.y - 1);
    } else {
        ball.y += 2;
        if (ball.y >= 0xA8) {
            remove(ball);
            return;
        }
        vertical = touch_tile(game, ball.world_x, ball.y + 4);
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
    if (reverse_horizontal) {
        ball.status = static_cast<std::uint8_t>((ball.status & 0xFCU) | (moving_right ? 2U : 1U));
    }
    if (reverse_vertical) {
        ball.status = static_cast<std::uint8_t>((ball.status & 0xF3U) | (moving_up ? 8U : 4U));
    }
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
            .status = static_cast<std::uint8_t>(game.player.facing_left ? 0x0A : 0x09),
            .ttl = 0xFF,
            .world_x = anchor_x + (game.player.facing_left ? -8 : 2),
            .y = game.player.position.y + 20,
        };
        game.events.items.push_back({EventType::superball_fired});
    }
    for (Superball& ball : game.projectiles.superballs) {
        if (ball.active)
            step_superball(game, ball);
    }
}

} // namespace sml
