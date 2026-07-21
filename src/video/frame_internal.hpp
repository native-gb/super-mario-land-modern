#pragma once

#include "video/frame.hpp"

namespace sml::video {

FrameLayout frame_layout(const GameState& game, const MotionView& motion);
void draw_tile_layout(RenderFrame& frame, const content::TileLayout& layout, TileBank bank,
                      DrawLayer layer, int x, int y);
void draw_bonus(RenderFrame& frame, const GameState& game, const content::Catalog& catalog);
void center_authored_frame(RenderFrame& frame);

void draw_entities(RenderFrame& frame, const GameState& game, const content::Catalog& catalog,
                   const MotionView& motion);

} // namespace sml::video
