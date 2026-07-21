#include "game/player_internal.hpp"

#include <algorithm>
#include <cstddef>

namespace sml::player_detail {
namespace {

constexpr int large_floor_alignment_mask = ~3;
constexpr int large_floor_alignment_offset = 6;

} // namespace

std::optional<TilePosition> tile_position_at(const World& world, Vec2i point) {
    if (point.x < 0 || point.y < level_top || point.x >= world_width(world))
        return std::nullopt;
    const auto column = static_cast<std::size_t>(point.x / tile_size);
    const auto row = static_cast<std::size_t>((point.y - level_top) / tile_size);
    if (row >= level_rows)
        return std::nullopt;
    return TilePosition{column, row};
}

void record_coin(PlayerContacts& contacts, const World& world, Vec2i point) {
    // FFEE is one serialized collision object in the original. Finding a
    // second coin while that object is occupied blocks side motion; claiming
    // the first side coin remains passable.
    if (terrain_at_pixel(world, point) != TerrainRole::coin)
        return;
    if (contacts.coin_count != 0) {
        contacts.movement_blocked_by_coin = true;
        return;
    }
    const std::optional<TilePosition> position = tile_position_at(world, point);
    const auto coin_end = contacts.coins.begin() + static_cast<std::ptrdiff_t>(contacts.coin_count);
    if (!position || std::find(contacts.coins.begin(), coin_end, *position) != coin_end) {
        return;
    }
    if (contacts.coin_count != contacts.coins.size())
        contacts.coins[contacts.coin_count++] = *position;
}

void check_head(Player& player, const World& world, bool collision_owned,
                PlayerContacts& contacts) {
    if (player.jump != JumpPhase::rising)
        return;
    const int y = player.position.y + 3;
    const std::array<int, 2> probes{{player.position.x + 10, player.position.x + 6}};
    for (const int x : probes) {
        const Vec2i point{x, y};
        if (terrain_at_pixel(world, point) == TerrainRole::coin) {
            record_coin(contacts, world, point);
            return;
        }

        const std::optional<TilePosition> position = tile_position_at(world, point);
        const TerrainRole terrain = terrain_at_pixel(world, point);
        const BlockState* block =
            position ? block_at(world, position->column, position->row) : nullptr;
        const bool live_hidden =
            terrain == TerrainRole::hidden_block && block != nullptr && !block->consumed;
        if (!solid_at_pixel(world, point, true) && !live_hidden)
            continue;
        if (collision_owned)
            return;
        if (position &&
            (terrain == TerrainRole::breakable_block || terrain == TerrainRole::question_block ||
             terrain == TerrainRole::reusable_block || live_hidden)) {
            contacts.head_block = *position;
            return;
        }
        player.jump = JumpPhase::falling;
        return;
    }
}

bool floor_collision(const Player& player, const World& world) {
    const int right_probe =
        player.movement == MovementMode::running && player.jump == JumpPhase::none ? 14 : 10;
    const int y = player.position.y + 17;
    return solid_at_pixel(world, {player.position.x + 6, y}) ||
           solid_at_pixel(world, {player.position.x + right_probe, y});
}

void settle_floor(Player& player, const World& world, const Enhancements& enhancements,
                  PlayerContacts& contacts) {
    if (player.jump == JumpPhase::rising)
        return;
    const bool was_grounded = player.grounded;
    const int foot_y = player.position.y + 17;
    const int second_probe =
        player.movement == MovementMode::running && player.jump == JumpPhase::none ? 14 : 10;
    const Vec2i first_foot{player.position.x + 6, foot_y};
    if (terrain_at_pixel(world, first_foot) == TerrainRole::coin)
        record_coin(contacts, world, first_foot);
    else if (!solid_at_pixel(world, first_foot))
        record_coin(contacts, world, {player.position.x + second_probe, foot_y});

    if (floor_collision(player, world)) {
        const int anchor_y = player.position.y + 22;
        player.position.y =
            (((anchor_y - 2) & large_floor_alignment_mask) | large_floor_alignment_offset) - 22;
        player.jump = JumpPhase::none;
        player.jump_curve = 0;
        player.jump_restore = 0;
        player.grounded = true;
        player.coyote_ticks = 0;
        player.smooth_fall = false;
        if (player.momentum >= 7)
            player.momentum = 6;
        return;
    }
    if (player.jump == JumpPhase::falling) {
        player.grounded = false;
        player.coyote_ticks = 0;
        player.smooth_fall = false;
        return;
    }

    player.grounded = false;
    if (enhancements.coyote_time && was_grounded)
        player.coyote_ticks = 3;
    else if (player.coyote_ticks > 0)
        --player.coyote_ticks;

    if (!enhancements.smooth_ledge_fall) {
        player.smooth_fall = false;
        player.position.y += 3;
    } else {
        if (!player.smooth_fall) {
            player.smooth_fall = true;
            player.smooth_fall_curve = static_cast<std::uint8_t>(jump_distances.size() - 2U);
        }
        if (player.smooth_fall_curve == smooth_fall_terminal) {
            player.position.y += 3;
        } else {
            player.position.y += jump_distances[player.smooth_fall_curve];
            player.smooth_fall_curve =
                player.smooth_fall_curve == 0
                    ? smooth_fall_terminal
                    : static_cast<std::uint8_t>(player.smooth_fall_curve - 1U);
        }
    }
    if (player.movement == MovementMode::stopped)
        player.movement = MovementMode::walking;
}

} // namespace sml::player_detail
