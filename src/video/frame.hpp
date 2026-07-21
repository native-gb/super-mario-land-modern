#pragma once

#include "content/catalog.hpp"
#include "game/state.hpp"
#include "video/interpolation.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sml::video {

enum class TileBank : std::uint8_t {
    world_background,
    world_sprite,
    title,
    title_expert_cursor,
};
enum class DrawLayer : std::uint8_t { background, sprite, hud };

struct DrawTile {
    // Decoded asset selection and painter ordering.
    TileBank bank{TileBank::world_background};
    DrawLayer layer{DrawLayer::background};
    std::uint8_t tile{};

    // Logical frame placement and sprite transform.
    float x{};
    float y{};
    bool flip_x{};
    bool flip_y{};

    // Per-pixel priority facts consumed by both renderer backends.
    bool behind_background{};
    bool behind_terrain{};
    bool terrain_mask{};
    EntityId entity;
};

struct FrameLayout {
    int host_width{};
    int host_height{};
    Recti world_view;
    float scale{1.0F};
    Vec2i origin;
    bool integer_scaled{};
};

struct RenderFrame {
    // Host placement and decoded world graphics selection.
    FrameLayout layout;
    std::uint8_t world{};

    // Whole-frame presentation effects.
    bool animated_background{};
    std::uint8_t disintegration_step{};
    std::size_t disintegration_boundary{};
    Recti disintegration_view;

    // One backend-neutral stream shared by GPU and CPU output.
    std::vector<DrawTile> tiles;
};

struct PixelFrame {
    int width{};
    int height{};
    std::vector<std::uint8_t> shades;
};

RenderFrame compose_frame(const GameState& game, const content::Catalog& content);
RenderFrame compose_frame(const GameState& game, const content::Catalog& content,
                          const MotionHistory& history, float alpha);
PixelFrame rasterize(const RenderFrame& frame, const content::Catalog& content);

} // namespace sml::video
