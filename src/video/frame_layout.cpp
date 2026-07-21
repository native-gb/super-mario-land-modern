#include "video/frame_internal.hpp"

#include <algorithm>
#include <cmath>

namespace sml::video {

FrameLayout frame_layout(const GameState& game, const MotionView& motion) {
    FrameLayout layout{
        .host_width = game.camera.viewport_width,
        .host_height = game.camera.viewport_height,
        .world_view =
            {
                .x = static_cast<int>(std::floor(camera_x(motion))),
                .y = static_cast<int>(std::floor(camera_y(motion))),
                .width = game.camera.logical_width,
                .height = game.camera.logical_height,
            },
        .origin = {},
    };
    if (game.rules.view != ViewLayout::original_frame) {
        layout.scale = game.camera.zoom;
        return layout;
    }
    const int available = std::min(layout.host_width / original_view_width,
                                   layout.host_height / original_view_height);
    const int integer_scale = std::max(available, 1);
    layout.scale = static_cast<float>(integer_scale);
    layout.origin = {
        (layout.host_width - original_view_width * integer_scale) / 2,
        (layout.host_height - original_view_height * integer_scale) / 2,
    };
    layout.integer_scaled = true;
    return layout;
}

void draw_tile_layout(RenderFrame& frame, const content::TileLayout& layout, TileBank bank,
                      DrawLayer layer, int x, int y) {
    for (std::size_t row = 0; row < layout.height; ++row) {
        for (std::size_t column = 0; column < layout.width; ++column) {
            frame.tiles.push_back({
                .bank = bank,
                .layer = layer,
                .tile = layout.at(column, row),
                .x = static_cast<float>(x + static_cast<int>(column * tile_size)),
                .y = static_cast<float>(y + static_cast<int>(row * tile_size)),
                .entity = {},
            });
        }
    }
}

void center_authored_frame(RenderFrame& frame) {
    const int offset_x = std::max((frame.layout.world_view.width - original_view_width) / 2, 0);
    const int offset_y = std::max((frame.layout.world_view.height - original_view_height) / 2, 0);
    for (DrawTile& tile : frame.tiles) {
        tile.x += static_cast<float>(offset_x);
        tile.y += static_cast<float>(offset_y);
    }
}

} // namespace sml::video
