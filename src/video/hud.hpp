#pragma once

#include "video/frame.hpp"

namespace sml::video {

void draw_title(RenderFrame& frame, const GameState& game, const content::Catalog& catalog);
void draw_gameplay_hud(RenderFrame& frame, const GameState& game, const content::Catalog& catalog);
void draw_bonus_lives(RenderFrame& frame, const GameState& game);

} // namespace sml::video
