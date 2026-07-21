#include "game/player_internal.hpp"

namespace sml::player_detail {

void advance_vertical(Player& player, const Enhancements& enhancements) {
    if (player.jump_restore != 0 && player.jump_curve < early_release_curve) {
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
        } else if (jump_distances[index] == jump_apex_marker) {
            player.jump = JumpPhase::falling;
            --index;
        } else {
            player.position.y -= jump_distances[index];
            player.jump_curve = static_cast<std::uint8_t>(index + 1U);
            return;
        }
    }
    if (index == completed_jump_curve) {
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
    if (jump_distances[index] == jump_apex_marker)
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

    if (!input.held.jump && player.jump == JumpPhase::rising &&
        player.jump_curve < early_release_curve) {
        player.jump_restore = static_cast<std::uint8_t>(player.jump_curve - 1U);
        player.jump_curve = early_release_curve;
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
                player.momentum = jump_momentum;
            }
            player.pose = PlayerPose::jumping;
        }
        player.jump = JumpPhase::rising;
    }
    if (input.pressed.down)
        player.momentum = crouch_braking_momentum;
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
        player.pose = PlayerPose::crouching;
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
                player.pose = PlayerPose::walk_one;
            }
        } else {
            player.crouched = false;
            player.pose = PlayerPose::standing;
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
                player.pose = PlayerPose::standing;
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
                player.pose = PlayerPose::standing;
                player.animation_counter = 1;
            }
            return;
        }
        player.movement = MovementMode::stopped;
        if (player.direction != DirectionState::right && player.direction != DirectionState::left) {
            player.momentum = 0;
            player.direction = DirectionState::none;
            if (player.jump == JumpPhase::none) {
                player.pose = PlayerPose::standing;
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
                player.pose = PlayerPose::skidding;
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

} // namespace sml::player_detail
