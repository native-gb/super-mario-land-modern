#include "debug_overlay_internal.hpp"

#include <algorithm>

namespace sml {
namespace {

debug_overlay_detail::OverlayTransform transform(const GameState& game,
                                                 const video::FrameLayout& layout) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    return {
        .game = game,
        .layout = layout,
        .display_x = display.x / static_cast<float>(std::max(layout.host_width, 1)),
        .display_y = display.y / static_cast<float>(std::max(layout.host_height, 1)),
    };
}

} // namespace

void draw_debug_overlays(const DebugOverlays& overlays, const GameState& game,
                         const video::FrameLayout& layout) {
    if (!overlays.triggers && !overlays.territories && !overlays.lifecycles &&
        !overlays.collisions && !overlays.rooms && !overlays.cameras && !overlays.tile_grid &&
        !overlays.tile_roles && !overlays.block_contents && !overlays.spawn_points &&
        !overlays.player_contacts && !overlays.terrain_probes) {
        return;
    }

    // SDL has already drawn gameplay. The background list puts diagnostics
    // above it while leaving ordinary tool windows readable.
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const debug_overlay_detail::OverlayTransform view = transform(game, layout);
    debug_overlay_detail::draw_terrain(draw, overlays, game, view);
    debug_overlay_detail::draw_authored_content(draw, overlays, game, view);
    debug_overlay_detail::draw_entities(draw, overlays, game, view);
    if (overlays.player_contacts || overlays.terrain_probes)
        debug_overlay_detail::draw_player_contacts(draw, overlays, game, view);
    if (overlays.rooms)
        debug_overlay_detail::draw_room(draw, game, view);
    if (overlays.cameras)
        debug_overlay_detail::draw_cameras(draw, game, view);
}

} // namespace sml
