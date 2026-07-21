#include "video/presentation.hpp"

namespace sml::video {

void capture_before_step(Presentation& presentation, const GameState& game) {
    capture_motion(presentation.motion, game);
}

bool draw_presentation(Presentation& presentation, SDL_Renderer* renderer,
                       SDL_Texture* render_target, const GameState& game,
                       const content::Catalog& content, const PresentationConfig& config) {
    const MotionHistory empty_motion;
    const MotionHistory& motion = config.interpolate ? presentation.motion : empty_motion;
    presentation.frame = compose_frame(game, content, motion, config.alpha);
    return draw_output(presentation.output, renderer, render_target, presentation.frame, content,
                       config.backend);
}

void reset_presentation(Presentation& presentation) {
    presentation.motion.valid = false;
}

void shutdown_presentation(Presentation& presentation) {
    shutdown_output(presentation.output);
}

} // namespace sml::video
