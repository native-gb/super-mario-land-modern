#include "view_commands.hpp"

#include "game/camera.hpp"
#include "game/state.hpp"
#include "window.hpp"

namespace sml {

void apply_view_commands(GameState& game, const WindowInput& input, bool captured) {
    if (captured)
        return;

    // Wheel zoom uses integer scaling in player-facing expanded views. The
    // free debug camera retains quarter-step inspection zoom.
    if (input.zoom_steps != 0 && game.rules.view != ViewLayout::original_frame) {
        const float step = game.rules.view == ViewLayout::free_debug ? 0.25F : 1.0F;
        const float zoom = game.rules.zoom + static_cast<float>(input.zoom_steps) * step;
        if (valid_zoom(zoom))
            game.rules.zoom = zoom;
    }

    if (game.rules.view == ViewLayout::free_debug && (input.pan_x != 0.0F || input.pan_y != 0.0F)) {
        pan_camera(game.camera, -input.pan_x / game.camera.zoom, -input.pan_y / game.camera.zoom,
                   world_width(game.world));
    }
}

} // namespace sml
