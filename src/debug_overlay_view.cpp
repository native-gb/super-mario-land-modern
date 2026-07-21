#include "debug_overlay_internal.hpp"

#include <cstdio>

namespace sml::debug_overlay_detail {

void draw_room(ImDrawList& draw, const GameState& game, const OverlayTransform& view) {
    for (const PipeRoute& pipe : game.world.pipes) {
        const float x = static_cast<float>(pipe.column * tile_size);
        const float y = static_cast<float>(level_top + pipe.row * tile_size);
        draw.AddRect(view.world(x, y), view.world(x + tile_size, y + tile_size),
                     IM_COL32(80, 150, 255, 240), 0.0F, 0, 2.0F);
    }
    char location[48];
    std::snprintf(location, sizeof(location), "location %s  room %u",
                  game.world.location == WorldLocation::overworld ? "overworld" : "auxiliary",
                  game.world.room);
    draw.AddText(view.world(game.camera.x + 8.0F, game.camera.y + 24.0F),
                 IM_COL32(80, 150, 255, 255), location);
}

void draw_cameras(ImDrawList& draw, const GameState& game, const OverlayTransform& view) {
    draw.AddRect(view.world(game.camera.x, game.camera.y),
                 view.world(game.camera.x + static_cast<float>(game.camera.logical_width),
                            game.camera.y + static_cast<float>(game.camera.logical_height)),
                 IM_COL32(255, 255, 255, 180), 0.0F, 0, 1.0F);
    draw.AddRect(view.world(game.camera.stream_x, 0.0F),
                 view.world(game.camera.stream_x + original_view_width,
                            static_cast<float>(original_view_height)),
                 IM_COL32(80, 255, 255, 220), 0.0F, 0, 2.0F);
}

} // namespace sml::debug_overlay_detail
