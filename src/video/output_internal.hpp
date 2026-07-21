#pragma once

#include "video/output.hpp"

#include <array>
#include <cstdint>

namespace sml::video::output_detail {

inline constexpr std::array<std::array<std::uint8_t, 4>, 4> palette{{
    {{224, 248, 208, 255}},
    {{136, 192, 112, 255}},
    {{52, 104, 86, 255}},
    {{8, 24, 32, 255}},
}};

void destroy_atlas(Output& output);
bool draw_gpu_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                     const RenderFrame& frame, const content::Catalog& content);
bool draw_cpu_output(Output& output, SDL_Renderer* renderer, SDL_Texture* render_target,
                     const RenderFrame& frame, const content::Catalog& content);

} // namespace sml::video::output_detail
