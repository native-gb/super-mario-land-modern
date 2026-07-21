#include "video/output.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace sml::video {
namespace {

constexpr std::array<std::array<std::uint8_t, 4>, 4> palette{{
    {{224, 248, 208, 255}},
    {{136, 192, 112, 255}},
    {{52, 104, 86, 255}},
    {{8, 24, 32, 255}},
}};
constexpr int atlas_columns = 256;
constexpr int atlas_rows = 5;
constexpr int atlas_width = atlas_columns * tile_size;
constexpr int atlas_height = atlas_rows * tile_size;
constexpr int world_background_row = 0;
constexpr int world_sprite_row = 1;
constexpr int title_row = 2;
constexpr int title_cursor_row = 3;
constexpr int animated_background_row = 4;

const content::WorldGraphics* world_graphics(const content::Catalog& content, std::uint8_t world) {
    const auto found = std::ranges::find_if(
        content.graphics.worlds,
        [world](const content::WorldGraphics& graphics) { return graphics.world == world; });
    return found == content.graphics.worlds.end() ? nullptr : &*found;
}

void destroy_atlas(Output& output) {
    if (output.opaque_atlas != nullptr)
        SDL_DestroyTexture(output.opaque_atlas);
    if (output.transparent_atlas != nullptr)
        SDL_DestroyTexture(output.transparent_atlas);
    output.opaque_atlas = nullptr;
    output.transparent_atlas = nullptr;
    output.atlas_renderer = nullptr;
    output.atlas_ready = false;
}

void copy_tile(const content::Tile& tile, int column, int row, std::vector<std::uint8_t>& opaque,
               std::vector<std::uint8_t>& transparent) {
    for (int y = 0; y < tile_size; ++y) {
        for (int x = 0; x < tile_size; ++x) {
            const std::uint8_t shade =
                tile.pixels[static_cast<std::size_t>(y * tile_size + x)] & 3U;
            const std::size_t pixel = static_cast<std::size_t>((row * tile_size + y) * atlas_width +
                                                               column * tile_size + x);
            const std::size_t target = pixel * 4U;
            for (std::size_t channel = 0; channel < 4U; ++channel) {
                opaque[target + channel] = palette[shade][channel];
                transparent[target + channel] = palette[shade][channel];
            }
            if (shade == 0)
                transparent[target + 3U] = 0;
        }
    }
}

bool prepare_atlas(Output& output, SDL_Renderer* renderer, const content::Catalog& content,
                   std::uint8_t world) {
    if (output.atlas_ready && output.atlas_renderer == renderer && output.atlas_world == world)
        return true;
    if (output.atlas_failed && output.atlas_renderer == renderer && output.atlas_world == world)
        return false;

    destroy_atlas(output);
    output.atlas_renderer = renderer;
    output.atlas_world = world;
    output.atlas_failed = false;
    std::vector<std::uint8_t> opaque(static_cast<std::size_t>(atlas_width * atlas_height) * 4U);
    std::vector<std::uint8_t> transparent = opaque;

    const content::WorldGraphics* graphics = world_graphics(content, world);
    if (graphics != nullptr) {
        for (int tile = 0; tile < atlas_columns; ++tile) {
            copy_tile(graphics->background.tiles[static_cast<std::size_t>(tile)], tile,
                      world_background_row, opaque, transparent);
            copy_tile(graphics->sprites.tiles[static_cast<std::size_t>(tile)], tile,
                      world_sprite_row, opaque, transparent);
        }
        copy_tile(graphics->animated_background, 0, animated_background_row, opaque, transparent);
    }
    for (int tile = 0; tile < atlas_columns; ++tile) {
        copy_tile(content.graphics.title.tiles[static_cast<std::size_t>(tile)], tile, title_row,
                  opaque, transparent);
    }
    copy_tile(content.graphics.title_expert_cursor, 0, title_cursor_row, opaque, transparent);

    output.opaque_atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                            SDL_TEXTUREACCESS_STATIC, atlas_width, atlas_height);
    output.transparent_atlas = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, atlas_width, atlas_height);
    if (output.opaque_atlas == nullptr || output.transparent_atlas == nullptr ||
        !SDL_UpdateTexture(output.opaque_atlas, nullptr, opaque.data(), atlas_width * 4) ||
        !SDL_UpdateTexture(output.transparent_atlas, nullptr, transparent.data(),
                           atlas_width * 4)) {
        destroy_atlas(output);
        output.atlas_renderer = renderer;
        output.atlas_world = world;
        output.atlas_failed = true;
        return false;
    }
    (void)SDL_SetTextureScaleMode(output.opaque_atlas, SDL_SCALEMODE_NEAREST);
    (void)SDL_SetTextureScaleMode(output.transparent_atlas, SDL_SCALEMODE_NEAREST);
    (void)SDL_SetTextureBlendMode(output.opaque_atlas, SDL_BLENDMODE_NONE);
    (void)SDL_SetTextureBlendMode(output.transparent_atlas, SDL_BLENDMODE_BLEND);
    output.atlas_ready = true;
    return true;
}

SDL_FRect source_rect(const RenderFrame& frame, const DrawTile& command) {
    int column = command.tile;
    int row = world_background_row;
    if (command.bank == TileBank::world_sprite) {
        row = world_sprite_row;
    } else if (command.bank == TileBank::title) {
        row = title_row;
    } else if (command.bank == TileBank::title_expert_cursor) {
        column = 0;
        row = title_cursor_row;
    } else if (frame.animated_background && command.tile == 0x5D) {
        column = 0;
        row = animated_background_row;
    }
    return {
        static_cast<float>(column * tile_size),
        static_cast<float>(row * tile_size),
        static_cast<float>(tile_size),
        static_cast<float>(tile_size),
    };
}

SDL_FlipMode flip_mode(const DrawTile& command) {
    int flip = SDL_FLIP_NONE;
    if (command.flip_x)
        flip |= SDL_FLIP_HORIZONTAL;
    if (command.flip_y)
        flip |= SDL_FLIP_VERTICAL;
    return static_cast<SDL_FlipMode>(flip);
}

bool overlaps(const DrawTile& first, const DrawTile& second) {
    return first.x < second.x + static_cast<float>(tile_size) &&
           first.x + static_cast<float>(tile_size) > second.x &&
           first.y < second.y + static_cast<float>(tile_size) &&
           first.y + static_cast<float>(tile_size) > second.y;
}

bool draw_atlas_tile(Output& output, SDL_Renderer* renderer, const RenderFrame& frame,
                     const DrawTile& command, bool transparent) {
    SDL_Texture* atlas = transparent ? output.transparent_atlas : output.opaque_atlas;
    const SDL_FRect source = source_rect(frame, command);
    const SDL_FRect destination{
        static_cast<float>(frame.layout.origin.x) + command.x * frame.layout.scale,
        static_cast<float>(frame.layout.origin.y) + command.y * frame.layout.scale,
        static_cast<float>(tile_size) * frame.layout.scale,
        static_cast<float>(tile_size) * frame.layout.scale,
    };
    return SDL_RenderTextureRotated(renderer, atlas, &source, &destination, 0.0, nullptr,
                                    flip_mode(command));
}

bool apply_disintegration(SDL_Renderer* renderer, const RenderFrame& frame) {
    if (frame.disintegration_step == 0)
        return true;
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
    (void)SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    (void)SDL_SetRenderDrawColor(renderer, palette[0][0], palette[0][1], palette[0][2], 255);
    for (int y = frame.disintegration_view.y;
         y < frame.disintegration_view.y + frame.disintegration_view.height; ++y) {
        int x = frame.disintegration_view.x;
        const int end = x + frame.disintegration_view.width;
        while (x < end) {
            while (x < end && (mask & (1U << ((x + y / tile_size) & 7))) != 0)
                ++x;
            const int first = x;
            while (x < end && (mask & (1U << ((x + y / tile_size) & 7))) == 0)
                ++x;
            if (first == x)
                continue;
            const float left = std::floor(static_cast<float>(frame.layout.origin.x) +
                                          static_cast<float>(first) * frame.layout.scale);
            const float top = std::floor(static_cast<float>(frame.layout.origin.y) +
                                         static_cast<float>(y) * frame.layout.scale);
            const float right = std::ceil(static_cast<float>(frame.layout.origin.x) +
                                          static_cast<float>(x) * frame.layout.scale);
            const float bottom = std::ceil(static_cast<float>(frame.layout.origin.y) +
                                           static_cast<float>(y + 1) * frame.layout.scale);
            const SDL_FRect destination{left, top, right - left, bottom - top};
            if (!SDL_RenderFillRect(renderer, &destination))
                return false;
        }
    }
    return true;
}

bool draw_gpu_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                     const RenderFrame& frame, const content::Catalog& content) {
    if (renderer == nullptr || render_target == nullptr ||
        !prepare_atlas(output, renderer, content, frame.world) ||
        !SDL_SetRenderTarget(renderer, render_target)) {
        return false;
    }
    (void)SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    (void)SDL_SetRenderDrawColor(renderer, palette[0][0], palette[0][1], palette[0][2], 255);
    bool drawn = SDL_RenderClear(renderer);
    bool effect_applied = false;
    for (std::size_t index = 0; drawn && index < frame.tiles.size(); ++index) {
        if (!effect_applied && frame.disintegration_step != 0 &&
            index == frame.disintegration_boundary) {
            drawn = apply_disintegration(renderer, frame);
            effect_applied = true;
        }
        const DrawTile& command = frame.tiles[index];
        const bool transparent = command.layer == DrawLayer::sprite;
        drawn = draw_atlas_tile(output, renderer, frame, command, transparent);
        if (!drawn || (!command.behind_background && !command.behind_terrain))
            continue;

        // Ordinary priority replays nonzero source pixels. Pipe-embedded
        // sprites additionally replay collision terrain as opaque tile
        // geometry, including shade-zero holes inside the pipe mouth.
        for (std::size_t previous = 0; drawn && previous < index; ++previous) {
            const DrawTile& prior = frame.tiles[previous];
            if (!overlaps(command, prior))
                continue;
            if (command.behind_terrain && prior.terrain_mask)
                drawn = draw_atlas_tile(output, renderer, frame, prior, false);
            else if (command.behind_background)
                drawn = draw_atlas_tile(output, renderer, frame, prior, true);
        }
        if (drawn && effect_applied)
            drawn = apply_disintegration(renderer, frame);
    }
    if (drawn && !effect_applied)
        drawn = apply_disintegration(renderer, frame);
    (void)SDL_SetRenderTarget(renderer, nullptr);
    return drawn;
}

bool prepare_cpu_texture(Output& output, SDL_Renderer* renderer, int width, int height) {
    if (output.cpu_texture != nullptr && output.width == width && output.height == height)
        return true;
    if (output.cpu_texture != nullptr)
        SDL_DestroyTexture(output.cpu_texture);
    output.cpu_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                           SDL_TEXTUREACCESS_STREAMING, width, height);
    if (output.cpu_texture == nullptr) {
        output.width = 0;
        output.height = 0;
        output.rgba.clear();
        return false;
    }
    output.width = width;
    output.height = height;
    output.rgba.resize(static_cast<std::size_t>(width * height) * 4U);
    (void)SDL_SetTextureScaleMode(output.cpu_texture, SDL_SCALEMODE_NEAREST);
    return true;
}

bool draw_cpu_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                     const RenderFrame& frame, const content::Catalog& content) {
    const PixelFrame pixels = rasterize(frame, content);
    if (renderer == nullptr || render_target == nullptr || pixels.width <= 0 ||
        pixels.height <= 0 ||
        pixels.shades.size() != static_cast<std::size_t>(pixels.width * pixels.height) ||
        !prepare_cpu_texture(output, renderer, pixels.width, pixels.height)) {
        return false;
    }
    for (std::size_t index = 0; index < pixels.shades.size(); ++index) {
        const auto& color = palette[pixels.shades[index] & 3U];
        const std::size_t target = index * 4U;
        for (std::size_t channel = 0; channel < color.size(); ++channel)
            output.rgba[target + channel] = color[channel];
    }
    if (!SDL_UpdateTexture(output.cpu_texture, nullptr, output.rgba.data(), pixels.width * 4) ||
        !SDL_SetRenderTarget(renderer, render_target)) {
        return false;
    }
    (void)SDL_SetRenderDrawColor(renderer, palette[3][0], palette[3][1], palette[3][2], 255);
    (void)SDL_RenderClear(renderer);
    const bool drawn = SDL_RenderTexture(renderer, output.cpu_texture, nullptr, nullptr);
    (void)SDL_SetRenderTarget(renderer, nullptr);
    return drawn;
}

} // namespace

bool draw_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                 const RenderFrame& frame, const content::Catalog& content, RenderBackend backend) {
    if (backend == RenderBackend::gpu_atlas && !output.force_cpu_fallback &&
        draw_gpu_output(output, renderer, render_target, frame, content)) {
        output.active_backend = RenderBackend::gpu_atlas;
        return true;
    }
    output.active_backend = RenderBackend::cpu_raster;
    return draw_cpu_output(output, renderer, render_target, frame, content);
}

void shutdown_output(Output& output) {
    if (output.cpu_texture != nullptr)
        SDL_DestroyTexture(output.cpu_texture);
    destroy_atlas(output);
    output = {};
}

} // namespace sml::video
