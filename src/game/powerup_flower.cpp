#include "game/powerup_motion_internal.hpp"

#include "game/state.hpp"

namespace sml::powerup_detail {

void tick_flower(GameState& game) {
    PowerUp& item = game.power_up;
    if (item.kind == flower) {
        if (item.duration != 0) {
            --item.duration;
            return;
        }
        if (item.command_offset == 3) {
            item.command_offset = 4;
            item.duration = 7;
        } else if (item.command_offset == 4) {
            item.command_offset = 7;
            item.frame = PowerUpFrame::flower_two;
            item.duration = 7;
        } else {
            item.command_offset = 3;
            item.frame = PowerUpFrame::flower_one;
        }
        return;
    }

    if (item.age == 1) {
        set_motion(item, {0, 1}, 1, 2);
        item.command_offset = 7;
        item.frame = PowerUpFrame::flower_one;
        item.duration = 1;
        return;
    }
    if (item.age == 2) {
        set_cadence(item, 2, 2);
        return;
    }
    if (item.age <= 21) {
        const std::uint8_t phase = static_cast<std::uint8_t>((item.age - 3U) % 9U);
        if (phase == 0 || phase == 3 || phase == 6) {
            --item.position.y;
            if (item.duration != 0)
                --item.duration;
            set_cadence(item, 0, 2);
        } else if (phase == 1) {
            item.command_offset = item.age < 13 ? 8 : 11;
            item.frame = item.age < 13 ? PowerUpFrame::flower_one : PowerUpFrame::flower_two;
            item.duration = 3;
            set_cadence(item, 1, 2);
        } else if (phase == 2 || phase == 5 || phase == 8) {
            set_cadence(item, 2, 2);
        } else {
            set_cadence(item, 1, 2);
        }
        return;
    }

    item.kind = flower;
    item.speed = {};
    item.command_offset = 3;
    item.frame = PowerUpFrame::flower_one;
    item.duration = 0;
    item.motion_phase = 0;
    item.motion_interval = 0;
}

} // namespace sml::powerup_detail
