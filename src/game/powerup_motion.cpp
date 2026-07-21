#include "game/powerup_motion_internal.hpp"

#include "game/state.hpp"

namespace sml::powerup_detail {

bool item_solid_at(const GameState& game, int x, int y) {
    // Original actors can only probe the 27 columns currently represented by
    // the streamed tile map. Expanded mode owns the complete decoded world.
    if (game.rules.world == WorldPolicy::original_streaming &&
        game.world.location == WorldLocation::overworld) {
        const int loaded_column = static_cast<int>(game.camera.stream_x) / tile_size + 27;
        if (x >= loaded_column * tile_size)
            return false;
    }
    return blocks_actor(game.world, {x, y});
}

void set_motion(PowerUp& item, Vec2i speed, std::uint8_t phase, std::uint8_t interval) {
    item.speed = speed;
    item.motion_phase = phase;
    item.motion_interval = interval;
}

void set_cadence(PowerUp& item, std::uint8_t phase, std::uint8_t interval) {
    item.motion_phase = phase;
    item.motion_interval = interval;
}

void tick_power_up(GameState& game) {
    PowerUp& item = game.power_up;
    if (!item.active)
        return;

    ++item.age;
    if (item.kind == star_emerging || item.kind == star)
        tick_star(game);
    else if (item.kind == flower_growing || item.kind == flower)
        tick_flower(game);
    else if (item.kind == mushroom || item.kind == heart)
        tick_walking_item(game);
    else
        tick_emerging_item(game);
}

} // namespace sml::powerup_detail
