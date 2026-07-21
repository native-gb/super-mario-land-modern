#pragma once

#include "game/state.hpp"
#include "video/frame.hpp"

namespace sml {

struct DebugOverlays {
    bool tile_grid{};
    bool tile_roles{};
    bool block_contents{};
    bool spawn_points{};
    bool triggers{};
    bool territories{};
    bool lifecycles{};
    bool collisions{};
    bool player_contacts{};
    bool terrain_probes{};
    bool rooms{};
    bool cameras{};
};

void draw_debug_overlays(const DebugOverlays& overlays, const GameState& game,
                         const video::FrameLayout& layout);

} // namespace sml
