#include "video/output_internal.hpp"

#include <SDL3/SDL.h>

#include <cstddef>

namespace sml::video::output_detail {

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

} // namespace sml::video::output_detail
