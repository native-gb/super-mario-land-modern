#include "video/output_internal.hpp"

#include <SDL3/SDL.h>

namespace sml::video {

bool draw_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                 const RenderFrame& frame, const content::Catalog& content, RenderBackend backend) {
    if (backend == RenderBackend::gpu_atlas && !output.force_cpu_fallback &&
        output_detail::draw_gpu_output(output, renderer, render_target, frame, content)) {
        output.active_backend = RenderBackend::gpu_atlas;
        return true;
    }
    output.active_backend = RenderBackend::cpu_raster;
    return output_detail::draw_cpu_output(output, renderer, render_target, frame, content);
}

void shutdown_output(Output& output) {
    if (output.cpu_texture != nullptr)
        SDL_DestroyTexture(output.cpu_texture);
    output_detail::destroy_atlas(output);
    output = {};
}

} // namespace sml::video
