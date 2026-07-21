#include "video/frame.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sml::video {
namespace {

const content::WorldGraphics* world_graphics(const content::Catalog& catalog, std::uint8_t world) {
    const auto found = std::ranges::find_if(
        catalog.graphics.worlds,
        [world](const content::WorldGraphics& graphics) { return graphics.world == world; });
    return found == catalog.graphics.worlds.end() ? nullptr : &*found;
}

const content::Tile* tile_for(const RenderFrame& frame, const content::Catalog& catalog,
                              const DrawTile& command) {
    if (command.bank == TileBank::title)
        return &catalog.graphics.title.tiles[command.tile];
    if (command.bank == TileBank::title_expert_cursor)
        return &catalog.graphics.title_expert_cursor;
    const content::WorldGraphics* graphics = world_graphics(catalog, frame.world);
    if (graphics == nullptr)
        return nullptr;
    if (command.bank == TileBank::world_sprite)
        return &graphics->sprites.tiles[command.tile];
    if (frame.animated_background && command.tile == 0x5D)
        return &graphics->animated_background;
    return &graphics->background.tiles[command.tile];
}

void raster_tile(PixelFrame& pixels, std::vector<std::uint8_t>& terrain, const FrameLayout& layout,
                 const DrawTile& command, const content::Tile& tile) {
    const float left = static_cast<float>(layout.origin.x) + command.x * layout.scale;
    const float top = static_cast<float>(layout.origin.y) + command.y * layout.scale;
    const int first_x = static_cast<int>(std::floor(left));
    const int first_y = static_cast<int>(std::floor(top));
    const int last_x = static_cast<int>(std::ceil(left + tile_size * layout.scale));
    const int last_y = static_cast<int>(std::ceil(top + tile_size * layout.scale));

    // At native size and above, expand each of the 64 source texels into its
    // destination rectangle. This preserves nearest sampling without doing a
    // floating-point divide for every host pixel in the CPU fallback.
    if (layout.scale >= 1.0F) {
        for (int source_y = 0; source_y < tile_size; ++source_y) {
            const int y_begin =
                source_y == 0 ? first_y
                              : static_cast<int>(
                                    std::ceil(top + static_cast<float>(source_y) * layout.scale));
            const int y_end = source_y == tile_size - 1
                                  ? last_y
                                  : static_cast<int>(std::ceil(
                                        top + static_cast<float>(source_y + 1) * layout.scale));
            for (int source_x = 0; source_x < tile_size; ++source_x) {
                const int x_begin = source_x == 0
                                        ? first_x
                                        : static_cast<int>(std::ceil(
                                              left + static_cast<float>(source_x) * layout.scale));
                const int x_end =
                    source_x == tile_size - 1
                        ? last_x
                        : static_cast<int>(
                              std::ceil(left + static_cast<float>(source_x + 1) * layout.scale));
                const int tile_x = command.flip_x ? tile_size - 1 - source_x : source_x;
                const int tile_y = command.flip_y ? tile_size - 1 - source_y : source_y;
                const std::uint8_t shade =
                    tile.pixels[static_cast<std::size_t>(tile_y * tile_size + tile_x)];
                if (command.layer == DrawLayer::sprite && shade == 0)
                    continue;
                for (int y = std::max(y_begin, 0); y < std::min(y_end, pixels.height); ++y) {
                    for (int x = std::max(x_begin, 0); x < std::min(x_end, pixels.width); ++x) {
                        const std::size_t target = static_cast<std::size_t>(y * pixels.width + x);
                        if (command.terrain_mask)
                            terrain[target] = 1;
                        if (command.behind_terrain && terrain[target] != 0)
                            continue;
                        if (!command.behind_background || pixels.shades[target] == 0)
                            pixels.shades[target] = shade;
                    }
                }
            }
        }
        return;
    }

    // Sub-native zooms sample fewer destination pixels than source texels, so
    // walk those destination pixels directly and select the nearest source.
    for (int y = std::max(first_y, 0); y < std::min(last_y, pixels.height); ++y) {
        for (int x = std::max(first_x, 0); x < std::min(last_x, pixels.width); ++x) {
            int tile_x = std::clamp(
                static_cast<int>(std::floor((static_cast<float>(x) - left) / layout.scale)), 0,
                tile_size - 1);
            int tile_y = std::clamp(
                static_cast<int>(std::floor((static_cast<float>(y) - top) / layout.scale)), 0,
                tile_size - 1);
            if (command.flip_x)
                tile_x = tile_size - 1 - tile_x;
            if (command.flip_y)
                tile_y = tile_size - 1 - tile_y;
            const std::uint8_t shade =
                tile.pixels[static_cast<std::size_t>(tile_y * tile_size + tile_x)];
            const std::size_t target = static_cast<std::size_t>(y * pixels.width + x);
            if (command.terrain_mask)
                terrain[target] = 1;
            if (command.layer == DrawLayer::sprite && shade == 0)
                continue;
            if (command.behind_terrain && terrain[target] != 0)
                continue;
            if (command.behind_background && pixels.shades[target] != 0)
                continue;
            pixels.shades[target] = shade;
        }
    }
}

} // namespace

PixelFrame rasterize(const RenderFrame& frame, const content::Catalog& content) {
    PixelFrame pixels{
        .width = frame.layout.host_width,
        .height = frame.layout.host_height,
        .shades = std::vector<std::uint8_t>(
            static_cast<std::size_t>(frame.layout.host_width * frame.layout.host_height)),
    };
    std::vector<std::uint8_t> terrain(pixels.shades.size());
    const auto disintegrate = [&pixels, &frame]() {
        if (frame.disintegration_step == 0)
            return;
        constexpr std::array<std::uint8_t, 8> masks{{
            0xBF,
            0xE7,
            0xEC,
            0x8D,
            0xA1,
            0x24,
            0x84,
            0x80,
        }};
        const std::uint8_t mask =
            masks[std::min<std::size_t>(frame.disintegration_step, masks.size()) - 1U];
        const float scale = frame.layout.scale;
        const int first_x = std::max(
            static_cast<int>(std::floor(static_cast<float>(frame.layout.origin.x) +
                                        static_cast<float>(frame.disintegration_view.x) * scale)),
            0);
        const int first_y = std::max(
            static_cast<int>(std::floor(static_cast<float>(frame.layout.origin.y) +
                                        static_cast<float>(frame.disintegration_view.y) * scale)),
            0);
        const int last_x = std::min(
            static_cast<int>(std::ceil(
                static_cast<float>(frame.layout.origin.x) +
                static_cast<float>(frame.disintegration_view.x + frame.disintegration_view.width) *
                    scale)),
            pixels.width);
        const int last_y = std::min(
            static_cast<int>(std::ceil(
                static_cast<float>(frame.layout.origin.y) +
                static_cast<float>(frame.disintegration_view.y + frame.disintegration_view.height) *
                    scale)),
            pixels.height);
        for (int y = first_y; y < last_y; ++y) {
            for (int x = first_x; x < last_x; ++x) {
                const int logical_x = static_cast<int>(
                    std::floor(static_cast<float>(x - frame.layout.origin.x) / frame.layout.scale));
                const int logical_y = static_cast<int>(
                    std::floor(static_cast<float>(y - frame.layout.origin.y) / frame.layout.scale));
                const int bit = (logical_x + logical_y / tile_size) & 7;
                if ((mask & (1U << bit)) == 0) {
                    pixels.shades[static_cast<std::size_t>(y * pixels.width + x)] = 0;
                }
            }
        }
    };
    bool effect_applied = false;
    for (std::size_t index = 0; index < frame.tiles.size(); ++index) {
        if (!effect_applied && frame.disintegration_step != 0 &&
            index == frame.disintegration_boundary) {
            disintegrate();
            effect_applied = true;
        }
        const DrawTile& command = frame.tiles[index];
        const content::Tile* tile = tile_for(frame, content, command);
        if (tile != nullptr)
            raster_tile(pixels, terrain, frame.layout, command, *tile);
    }
    if (!effect_applied)
        disintegrate();
    return pixels;
}

} // namespace sml::video
