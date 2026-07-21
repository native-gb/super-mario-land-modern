#pragma once

#include "video/backend.hpp"
#include "video/frame.hpp"
#include "video/interpolation.hpp"
#include "video/output.hpp"

struct SDL_Renderer;
struct SDL_Texture;

namespace sml::video {

// Presentation owns only host-facing, replaceable render state. Gameplay and
// decoded content remain independently owned and are observed for one draw.
struct Presentation {
    MotionHistory motion;
    RenderFrame frame;
    Output output;
};

struct PresentationConfig {
    bool interpolate{};
    float alpha{1.0F};
    RenderBackend backend{RenderBackend::gpu_atlas};
};

void capture_before_step(Presentation& presentation, const GameState& game);
bool draw_presentation(Presentation& presentation, SDL_Renderer* renderer,
                       SDL_Texture* render_target, const GameState& game,
                       const content::Catalog& content, const PresentationConfig& config);
void reset_presentation(Presentation& presentation);
void shutdown_presentation(Presentation& presentation);

} // namespace sml::video
