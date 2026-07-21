#include "game/player.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace sml {
namespace {

constexpr std::array<std::uint8_t, 27> jump_distances{{
    4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0x7F,
}};
constexpr std::array<int, 6> movement_distances{{0, 1, 1, 1, 1, 2}};
constexpr std::uint8_t smooth_fall_terminal = 0xFF;
constexpr std::uint8_t hidden_block_tile = 0x5F;
constexpr std::uint8_t coin_tile = 0xF4;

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
    if (tile_at_pixel(world, point) != coin_tile)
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

bool semisolid(std::uint8_t world, std::uint8_t tile) {
    switch (world) {
    case 1: return tile == 0x68 || tile == 0x69 || tile == 0x6A || tile == 0x7C;
    case 2: return tile == 0x60 || tile == 0x61 || tile == 0x63 || tile == 0x7C;
    case 3:
    case 4: return tile == 0x7C;
    default: return false;
    }
}

void advance_vertical(Player& player, const Enhancements& enhancements) {
    if (player.jump_restore != 0 && player.jump_curve < 0x0F) {
        player.jump_curve = player.jump_restore;
        player.jump_restore = 0;
    }
    if (player.jump == JumpPhase::none)
        return;

    std::uint8_t index = player.jump_curve;
    if (player.jump == JumpPhase::rising) {
        if (index >= jump_distances.size()) {
            player.jump = JumpPhase::falling;
            index = static_cast<std::uint8_t>(jump_distances.size() - 2U);
        } else if (jump_distances[index] == 0x7F) {
            player.jump = JumpPhase::falling;
            --index;
        } else {
            player.position.y -= jump_distances[index];
            player.jump_curve = static_cast<std::uint8_t>(index + 1U);
            return;
        }
    }
    if (index == 0xFF) {
        player.jump = JumpPhase::none;
        player.jump_curve = 0;
        if (enhancements.smooth_ledge_fall) {
            // A completed ordinary descent is already at terminal gravity.
            // Starting the ledge curve here would reset vertical acceleration
            // and create a visible midair stop after the five-block fall.
            player.smooth_fall = true;
            player.smooth_fall_curve = smooth_fall_terminal;
        }
        return;
    }
    if (index >= jump_distances.size())
        index = static_cast<std::uint8_t>(jump_distances.size() - 1U);
    if (jump_distances[index] == 0x7F)
        --index;
    player.position.y += jump_distances[index];
    player.jump_curve = static_cast<std::uint8_t>(index - 1U);
}

void update_actions(Player& player, const StepInput& input, const Enhancements& enhancements) {
    if (input.held.run) {
        if (player.jump == JumpPhase::none || enhancements.airborne_run_acceleration) {
            player.movement = player.momentum < 3 ? MovementMode::walking : MovementMode::running;
        }
    } else if (player.movement == MovementMode::running) {
        player.movement = MovementMode::walking;
    }
    if (input.held.run && input.pressed.run && player.momentum == 6)
        player.momentum = 0;

    if (!input.held.jump && player.jump == JumpPhase::rising && player.jump_curve < 0x0F) {
        player.jump_restore = static_cast<std::uint8_t>(player.jump_curve - 1U);
        player.jump_curve = 0x0F;
    }
    const bool coyote_jump = enhancements.coyote_time && player.coyote_ticks != 0;
    if (input.held.jump && input.pressed.jump && player.jump == JumpPhase::none &&
        (player.grounded || coyote_jump)) {
        player.grounded = false;
        player.coyote_ticks = 0;
        player.smooth_fall = false;
        if (!player.crouched) {
            if (player.movement != MovementMode::running) {
                player.movement = MovementMode::walking;
                player.jump_curve = 2;
            }
            if (player.direction != DirectionState::reversing || !enhancements.reversal_jump_fix) {
                player.momentum = 0x30;
            }
            player.animation = static_cast<std::uint8_t>((player.animation & 0xF0U) | 4U);
        }
        player.jump = JumpPhase::rising;
    }
    if (input.pressed.down)
        player.momentum = 0x20;
}

bool side_collision(const Player& player, const World& world, int direction) {
    const int probe_x = player.position.x + (direction < 0 ? 2 : 14);
    if (solid_at_pixel(world, {probe_x, player.position.y + 13}, true))
        return true;
    return player.form != PlayerForm::small && !player.crouched &&
           solid_at_pixel(world, {probe_x, player.position.y + 2}, true);
}

int movement_distance(Player& player) {
    player.movement_phase ^= 1U;
    const std::size_t index =
        static_cast<std::size_t>(player.movement) + static_cast<std::size_t>(player.movement_phase);
    return movement_distances[index];
}

void update_horizontal(Player& player, const World& world, const StepInput& input,
                       const Enhancements& enhancements) {
    if (input.held.down && player.form != PlayerForm::small && player.jump == JumpPhase::none &&
        player.grounded && !input.pressed.down) {
        player.crouched = true;
        player.animation = 0x18;
        player.momentum = 0;
        player.movement = MovementMode::stopped;
        return;
    }
    if (player.crouched) {
        if (player.jump != JumpPhase::none) {
            if (!input.held.right && !input.held.left)
                return;
            if (!enhancements.crouched_air_steering) {
                player.crouched = false;
                player.animation = static_cast<std::uint8_t>((player.animation & 0xF0U) | 1U);
            }
        } else {
            player.crouched = false;
            player.animation = static_cast<std::uint8_t>(player.animation & 0xF0U);
        }
    }

    bool right = input.held.right;
    bool left = input.held.left;
    if (player.direction == DirectionState::reversing) {
        const bool responsive = enhancements.airborne_reversal && player.jump != JumpPhase::none &&
                                player.momentum <= 8 && (right || left);
        if (responsive) {
            player.direction = DirectionState::none;
            player.momentum = 0;
        } else {
            if (player.momentum != 0) {
                --player.momentum;
                return;
            }
            player.direction = DirectionState::none;
            if (player.jump == JumpPhase::none) {
                player.movement = MovementMode::stopped;
                player.animation = static_cast<std::uint8_t>(player.animation & 0xF0U);
                player.animation_counter = 1;
            }
            return;
        }
    }

    if (player.momentum == 6 && player.movement == MovementMode::stopped)
        player.movement = MovementMode::walking;
    bool accelerating = right || left;
    if (!right && !left) {
        if (player.momentum == 0) {
            player.direction = DirectionState::none;
            if (player.jump == JumpPhase::none) {
                player.movement = MovementMode::stopped;
                player.animation = static_cast<std::uint8_t>(player.animation & 0xF0U);
                player.animation_counter = 1;
            }
            return;
        }
        player.movement = MovementMode::stopped;
        if (player.direction != DirectionState::right && player.direction != DirectionState::left) {
            player.momentum = 0;
            player.direction = DirectionState::none;
            if (player.jump == JumpPhase::none) {
                player.animation = static_cast<std::uint8_t>(player.animation & 0xF0U);
                player.animation_counter = 1;
            }
            return;
        }
        --player.momentum;
        right = player.direction == DirectionState::right;
        left = player.direction == DirectionState::left;
        accelerating = false;
    }

    const DirectionState requested = right ? DirectionState::right : DirectionState::left;
    const DirectionState opposite = right ? DirectionState::left : DirectionState::right;
    if (player.direction == opposite) {
        if (enhancements.airborne_reversal && player.jump != JumpPhase::none) {
            player.direction = DirectionState::none;
            player.momentum = 0;
        } else {
            player.direction = DirectionState::reversing;
            player.momentum = 8;
            if (player.jump == JumpPhase::none) {
                player.animation = static_cast<std::uint8_t>((player.animation & 0xF0U) | 5U);
                player.animation_counter = 1;
            }
            return;
        }
    }

    player.facing_left = left && !right;
    const int direction = right ? 1 : -1;
    if (side_collision(player, world, direction)) {
        ++player.animation_counter;
        player.movement = MovementMode::walking;
        return;
    }
    if (accelerating && player.momentum != 6)
        ++player.momentum;
    player.direction = requested;
    player.position.x += movement_distance(player) * direction;
    if (right)
        ++player.animation_counter;
    else
        --player.animation_counter;
}

void check_head(Player& player, const World& world, bool collision_owned,
                PlayerContacts& contacts) {
    if (player.jump != JumpPhase::rising)
        return;
    const int y = player.position.y + 3;
    const std::array<int, 2> probes{{player.position.x + 10, player.position.x + 6}};
    for (const int x : probes) {
        const Vec2i point{x, y};
        if (tile_at_pixel(world, point) == coin_tile) {
            record_coin(contacts, world, point);
            return;
        }

        const std::optional<TilePosition> position = tile_position_at(world, point);
        const std::uint8_t tile = tile_at_pixel(world, point);
        const BlockState* block =
            position ? block_at(world, position->column, position->row) : nullptr;
        const bool live_hidden = tile == hidden_block_tile && block != nullptr && !block->consumed;
        if (!solid_at_pixel(world, point, true) && !live_hidden)
            continue;
        if (collision_owned)
            return;
        if (position && (tile == 0x80 || tile == 0x81 || tile == 0x82 || live_hidden)) {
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
    if (tile_at_pixel(world, first_foot) == coin_tile)
        record_coin(contacts, world, first_foot);
    else if (!solid_at_pixel(world, first_foot))
        record_coin(contacts, world, {player.position.x + second_probe, foot_y});

    if (floor_collision(player, world)) {
        const int anchor_y = player.position.y + 22;
        player.position.y = (((anchor_y - 2) & 0xFC) | 0x06) - 22;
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

} // namespace

bool solid_at_pixel(const World& world, Vec2i point, bool pass_semisolids) {
    if (point.x < 0)
        return true;
    const std::uint8_t tile = tile_at_pixel(world, point);
    if (tile == hidden_block_tile)
        return false;
    if (pass_semisolids && semisolid(world.world, tile))
        return false;
    return tile >= 0x60 && tile != 0xF4;
}

PlayerContacts step_player(Player& player, const World& world, const StepInput& input,
                           const Enhancements& enhancements, bool head_collision_owned) {
    PlayerContacts contacts;

    // Preserve the original dispatcher order: vertical curve, actions, head,
    // horizontal motion, and finally floor support or ledge gravity.
    advance_player_vertical(player, enhancements);
    update_player_actions(player, input, enhancements);
    advance_player_animation(player);
    resolve_player_head(player, world, head_collision_owned, contacts);
    move_player_horizontal(player, world, input, enhancements, contacts);
    settle_player_on_floor(player, world, enhancements, contacts);
    return contacts;
}

void advance_player_vertical(Player& player, const Enhancements& enhancements) {
    advance_vertical(player, enhancements);
}

void update_player_actions(Player& player, const StepInput& input,
                           const Enhancements& enhancements) {
    update_actions(player, input, enhancements);
}

void resolve_player_head(Player& player, const World& world, bool collision_owned,
                         PlayerContacts& contacts) {
    check_head(player, world, collision_owned, contacts);
}

void move_player_horizontal(Player& player, const World& world, const StepInput& input,
                            const Enhancements& enhancements, PlayerContacts& contacts) {
    const int side_direction = input.held.right ? 1 : input.held.left ? -1 : 0;
    if (side_direction != 0) {
        const int side_x = player.position.x + (side_direction < 0 ? 2 : 14);
        const std::size_t coins_before = contacts.coin_count;
        record_coin(contacts, world, {side_x, player.position.y + 13});
        if (player.form != PlayerForm::small && !player.crouched &&
            contacts.coin_count == coins_before) {
            record_coin(contacts, world, {side_x, player.position.y + 2});
        }
    }
    if (!contacts.movement_blocked_by_coin)
        update_horizontal(player, world, input, enhancements);
}

void settle_player_on_floor(Player& player, const World& world, const Enhancements& enhancements,
                            PlayerContacts& contacts) {
    settle_floor(player, world, enhancements, contacts);
}

void advance_player_animation(Player& player) {
    if (!player.grounded || player.crouched || (player.animation & 0x0FU) >= 0x0AU ||
        (player.animation_counter & 3U) != 0) {
        return;
    }
    ++player.animation;
    if ((player.animation & 0x0FU) >= 4U)
        player.animation = static_cast<std::uint8_t>((player.animation & 0xF0U) | 1U);
}

} // namespace sml
