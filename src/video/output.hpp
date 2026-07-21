#pragma once

#include "video/backend.hpp"
#include "video/frame.hpp"

#include <cstdint>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace sml::video {

struct Output {
    SDL_Texture* cpu_texture{};
    SDL_Texture* opaque_atlas{};
    SDL_Texture* transparent_atlas{};
    SDL_Renderer* atlas_renderer{};
    std::uint8_t atlas_world{};
    bool atlas_ready{};
    bool atlas_failed{};
    bool force_cpu_fallback{};
    RenderBackend active_backend{RenderBackend::cpu_raster};
    int width{};
    int height{};
    std::vector<std::uint8_t> rgba;
};

bool draw_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                 const RenderFrame& frame, const content::Catalog& content, RenderBackend backend);
void shutdown_output(Output& output);

} // namespace sml::video
