#pragma once

#include "debug_overlay.hpp"

#include <imgui.h>

namespace sml::debug_overlay_detail {

struct OverlayTransform {
    const GameState& game;
    const video::FrameLayout& layout;
    float display_x{1.0F};
    float display_y{1.0F};

    ImVec2 world(float x, float y) const {
        return {
            (static_cast<float>(layout.origin.x) + (x - game.camera.x) * layout.scale) * display_x,
            (static_cast<float>(layout.origin.y) + (y - game.camera.y) * layout.scale) * display_y,
        };
    }
};

void draw_terrain(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                  const OverlayTransform& view);
void draw_authored_content(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                           const OverlayTransform& view);
void draw_entities(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                   const OverlayTransform& view);
void draw_player_contacts(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                          const OverlayTransform& view);
void draw_room(ImDrawList& draw, const GameState& game, const OverlayTransform& view);
void draw_cameras(ImDrawList& draw, const GameState& game, const OverlayTransform& view);

} // namespace sml::debug_overlay_detail
