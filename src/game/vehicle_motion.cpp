#include "game/vehicle_internal.hpp"

#include <algorithm>
#include <cmath>

namespace sml::vehicle_detail {

int stream_x(const GameState& game) {
    return static_cast<int>(std::floor(game.camera.stream_x));
}

int player_screen_x(const GameState& game) {
    return game.player.position.x - stream_x(game);
}

bool expanded_vehicle_arena(const GameState& game) {
    return game.rules.world == WorldPolicy::expanded_persistent &&
           game.rules.view != ViewLayout::original_frame;
}

int visible_stage_left(const GameState& game) {
    return std::clamp(static_cast<int>(std::floor(game.camera.x)), 0, world_width(game.world));
}

int visible_stage_right(const GameState& game) {
    return std::clamp(static_cast<int>(std::ceil(game.camera.x)) + game.camera.logical_width, 0,
                      world_width(game.world));
}

int vehicle_left_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? visible_stage_left(game) - stream_x(game) + 16
                                        : vehicle_left;
}

int vehicle_right_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? visible_stage_right(game) - stream_x(game)
                                        : vehicle_right;
}

int projectile_right_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? vehicle_right_bound(game) + 9 : projectile_end;
}

std::optional<TilePosition> tile_position(const GameState& game, int x, int y) {
    if (x < 0 || y < level_top || x >= world_width(game.world))
        return std::nullopt;
    const auto column = static_cast<std::size_t>(x / tile_size);
    const auto row = static_cast<std::size_t>((y - level_top) / tile_size);
    if (row >= level_rows)
        return std::nullopt;
    return TilePosition{column, row};
}

ProbeResult probe(GameState& game, int raw_screen_x, int raw_y, bool accepts_exit) {
    const int world_x = stream_x(game) + raw_screen_x - 8;
    const int world_y = raw_y - 16;
    const TerrainRole terrain = terrain_at_pixel(game.world, {world_x, world_y});
    if (terrain == TerrainRole::coin) {
        const std::optional<TilePosition> position = tile_position(game, world_x, world_y);
        if (position && game.pending_coin_award == 0) {
            (void)replace_terrain(game.world, position->column, position->row,
                                  TerrainReplacement::blank);
            game.pending_coin_award = 1;
        }
        return ProbeResult::collected_coin;
    }
    if (accepts_exit &&
        (terrain == TerrainRole::boss_switch || terrain == TerrainRole::vehicle_exit))
        return ProbeResult::complete;
    return blocks_vehicle(terrain) ? ProbeResult::blocked : ProbeResult::passable;
}

bool permits(ProbeResult result) {
    return result == ProbeResult::passable || result == ProbeResult::collected_coin;
}

void advance_autoscroll(GameState& game, bool& completion_due) {
    game.vehicle.scroll_phase ^= 1U;
    if (game.vehicle.scroll_phase != 0)
        return;
    const int maximum = std::max(world_width(game.world) - original_view_width, 0);
    if (stream_x(game) >= maximum)
        return;

    game.camera.stream_x += 1.0F;
    const int anchor_x = player_screen_x(game) + 16;
    const int anchor_y = game.player.position.y + 22;
    const ProbeResult first = probe(game, anchor_x + 8, anchor_y + 5, true);
    const ProbeResult second =
        first == ProbeResult::passable ? probe(game, anchor_x + 8, anchor_y + 2, true) : first;
    completion_due = first == ProbeResult::complete || second == ProbeResult::complete;
    if (!completion_due && permits(first) && permits(second)) {
        ++game.player.position.x;
        if (expanded_vehicle_arena(game))
            game.player.position.x =
                std::min(game.player.position.x, visible_stage_right(game) - 16);
    }
}

void move_vehicle(GameState& game, const StepInput& input, bool& completion_due) {
    int anchor_x = player_screen_x(game) + 16;
    int anchor_y = game.player.position.y + 22;
    if (input.held.up) {
        const int y = anchor_y - 3;
        const ProbeResult first = probe(game, anchor_x + 2, y, false);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x - 4, y, false) : first;
        if (anchor_y >= vehicle_top && permits(first) && permits(second))
            --game.player.position.y;
    } else if (input.held.down) {
        const int y = anchor_y + 10;
        const ProbeResult first = probe(game, anchor_x - 2, y, false);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x + 2, y, true) : first;
        completion_due = second == ProbeResult::complete;
        if (!completion_due && anchor_y < vehicle_bottom && permits(first) && permits(second)) {
            ++game.player.position.y;
        }
    }

    anchor_y = game.player.position.y + 22;
    if (input.held.right) {
        const ProbeResult first = probe(game, anchor_x + 8, anchor_y + 5, true);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x + 8, anchor_y + 2, true) : first;
        completion_due =
            completion_due || first == ProbeResult::complete || second == ProbeResult::complete;
        if (!completion_due && anchor_x < vehicle_right_bound(game) && permits(first) &&
            permits(second)) {
            ++game.player.position.x;
            if (expanded_vehicle_arena(game))
                game.player.position.x =
                    std::min(game.player.position.x, visible_stage_right(game) - 16);
        }
    } else if (input.held.left) {
        const ProbeResult first = probe(game, anchor_x - 6, anchor_y + 5, true);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x - 6, anchor_y + 2, true) : first;
        completion_due =
            completion_due || first == ProbeResult::complete || second == ProbeResult::complete;
        if (!completion_due && anchor_x >= vehicle_left_bound(game) && permits(first) &&
            permits(second)) {
            game.player.position.x -= 2;
            if (expanded_vehicle_arena(game))
                game.player.position.x = std::max(game.player.position.x, visible_stage_left(game));
        }
    }
}

} // namespace sml::vehicle_detail
