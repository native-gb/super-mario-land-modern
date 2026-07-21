#include "game/powerup_motion_internal.hpp"

#include "game/state.hpp"

#include <algorithm>
#include <array>

namespace sml::powerup_detail {
namespace {

constexpr std::array<int, 24> mushroom_emergence_y{{
    -1, -1, -1, -1, -1, -1, 0, -1, 0, -1, 0, 0, 0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1,
}};

std::uint8_t next_emergence_script(std::uint8_t script) {
    return script == 15 ? 18 : static_cast<std::uint8_t>(script + 1U);
}

Vec2i emergence_speed(std::uint8_t script) {
    switch (script) {
    case 10:
    case 12:
    case 14:
    case 15:
    case 18:
    case 19:
    case 21:
    case 23: return {1, 0};
    default: return {1, 1};
    }
}

} // namespace

void tick_walking_item(GameState& game) {
    PowerUp& item = game.power_up;
    const int ground_x = item.position.x - 4;
    if (!item_solid_at(game, std::max(0, ground_x), item.position.y - 8)) {
        ++item.position.y;
        return;
    }
    item.position.y &= ~7;
    if (item.duration == 0) {
        if (item.command_offset == 5) {
            item.duration = 15;
            item.command_offset = 6;
        } else {
            item.duration = 1;
            item.command_offset = 5;
        }
    }
    if (item.motion_phase != item.motion_interval) {
        ++item.motion_phase;
        return;
    }
    item.motion_phase = 0;
    --item.duration;
    const int direction = item.moving_right ? 1 : -1;
    const int wall_x = direction > 0 ? item.position.x : item.position.x - 8;
    if (wall_x >= 0 && item_solid_at(game, wall_x, item.position.y - 16))
        item.moving_right = !item.moving_right;
    else
        item.position.x += direction;
}

void tick_emerging_item(GameState& game) {
    PowerUp& item = game.power_up;
    const bool is_heart = item.kind == heart_emerging;
    if (item.age == 1) {
        set_motion(item, {0, 7}, 1, 1);
        item.command_offset = 7;
        item.moving_right = true;
        item.moving_down = false;
        item.frame = is_heart ? PowerUpFrame::heart : PowerUpFrame::mushroom;
        item.duration = 1;
        return;
    }
    if (item.age == 2) {
        item.position.y -= 7;
        item.duration = 0;
        set_cadence(item, 0, 1);
        return;
    }
    if (item.age == 3) {
        set_motion(item, {1, 1}, 1, 1);
        item.command_offset = 8;
        item.duration = 1;
        return;
    }
    if ((item.age & 1U) == 0) {
        const std::size_t movement = (item.age - 4U) / 2U;
        ++item.position.x;
        item.position.y += mushroom_emergence_y.at(movement);
        set_cadence(item, 0, 1);
        if (item.duration != 0)
            --item.duration;
        return;
    }
    if (item.duration != 0) {
        set_cadence(item, 1, 1);
        return;
    }
    if (item.command_offset == 25) {
        item.kind = is_heart ? heart : mushroom;
        set_motion(item, {1, 0}, 0, 1);
        ++item.position.y;
        item.command_offset = 5;
        item.movement.avoids_edges = false;
        item.movement.waits_for_ground = true;
        item.movement.horizontal_collision = HorizontalCollision::reverse;
        item.movement.downward_collision = VerticalCollision::pass;
        item.duration = 1;
        return;
    }
    item.command_offset = next_emergence_script(item.command_offset);
    item.speed = emergence_speed(item.command_offset);
    item.duration = item.command_offset == 9 || item.command_offset == 25 ? 5 : 1;
    set_cadence(item, 1, 1);
    if (item.command_offset == 18)
        item.moving_right = item.moving_down = true;
}

} // namespace sml::powerup_detail
