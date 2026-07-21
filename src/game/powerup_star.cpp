#include "game/powerup_motion_internal.hpp"

#include "game/state.hpp"

#include <algorithm>

namespace sml::powerup_detail {
namespace {

void advance_star_wait(GameState& game) {
    PowerUp& item = game.power_up;
    if (item.motion_phase != item.motion_interval) {
        ++item.motion_phase;
        return;
    }
    item.motion_phase = 0;
    if (item.duration != 0)
        --item.duration;

    const int x_speed = item.speed.x;
    if (x_speed != 0) {
        const int direction = item.moving_right ? 1 : -1;
        const int wall_x = direction > 0 ? item.position.x : item.position.x - 8;
        const bool wall = item_solid_at(game, wall_x, item.position.y - 16);
        if (!wall || item.movement.horizontal_collision == HorizontalCollision::pass) {
            item.position.x += direction * x_speed;
        } else if (item.movement.horizontal_collision == HorizontalCollision::reverse) {
            item.moving_right = !item.moving_right;
        } else {
            item.command_offset = 0;
            item.duration = 0;
        }
    }
    item.position.y += item.moving_down ? item.speed.y : -item.speed.y;
}

void begin_star(PowerUp& item) {
    set_motion(item, {1, 3}, 1, 2);
    item.kind = star;
    item.command_offset = 7;
    item.moving_right = true;
    item.moving_down = false;
    item.frame = PowerUpFrame::star;
    item.movement.horizontal_collision = HorizontalCollision::restart_script;
    item.movement.downward_collision = VerticalCollision::pass;
    item.duration = 1;
}

bool step_star_emergence(PowerUp& item) {
    if (item.age == 1) {
        set_motion(item, {0, 4}, 1, 1);
        item.command_offset = 7;
        item.moving_right = true;
        item.moving_down = false;
        item.frame = PowerUpFrame::star;
        item.duration = 1;
        return true;
    }
    if (item.age == 2 || item.age == 4) {
        item.position.y -= 4;
        item.duration = 0;
        set_cadence(item, 0, 1);
        return true;
    }
    if (item.age == 3) {
        item.command_offset = 8;
        item.duration = 1;
        set_cadence(item, 1, 1);
        return true;
    }
    begin_star(item);
    return true;
}

} // namespace

void tick_star(GameState& game) {
    PowerUp& item = game.power_up;
    if (item.kind == star_emerging && step_star_emergence(item))
        return;
    if (item.duration != 0) {
        advance_star_wait(game);
        return;
    }
    if (game.resources.actors.size() <= actor_index(star))
        return;

    // The item slot consumes the same decoded command program as ordinary
    // entities, but stores only semantic movement and frame state.
    const ActorResource& actor = game.resources.actors[actor_index(star)];
    for (;;) {
        auto command =
            std::ranges::find(actor.commands, item.command_offset, &ActorCommand::script_offset);
        if (command == actor.commands.end()) {
            item.command_offset = 0;
            command = std::ranges::find(actor.commands, 0, &ActorCommand::script_offset);
            if (command == actor.commands.end())
                return;
        }
        const auto next = std::next(command);
        item.command_offset = next == actor.commands.end() ? 0 : next->script_offset;
        switch (command->type) {
        case ActorCommandType::end: item.command_offset = 0; continue;
        case ActorCommandType::sprite:
            // The dedicated item slot consumes the Star actor program, whose
            // sprite command selects the semantic Star presentation frame.
            item.frame = PowerUpFrame::star;
            continue;
        case ActorCommandType::fractional_timer:
            set_cadence(item, command->phase, command->interval);
            continue;
        case ActorCommandType::orientation:
            if (command->heading.set_vertical)
                item.moving_down = command->heading.down;
            if (command->heading.set_horizontal)
                item.moving_right = command->heading.right;
            continue;
        case ActorCommandType::flags: item.movement = command->movement; continue;
        case ActorCommandType::wait: item.duration = command->wait_ticks; break;
        case ActorCommandType::speed:
            item.speed = command->speed;
            item.duration = 1;
            break;
        default: continue;
        }
        advance_star_wait(game);
        return;
    }
}

} // namespace sml::powerup_detail
