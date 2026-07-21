#pragma once

#include "game/input.hpp"

#include <cstdint>

class GubsyRuntime;
struct GubsyFrame;

namespace sml {

namespace audio {
class Output;
}

namespace content {
struct Catalog;
}

namespace settings {
struct Settings;
}

namespace video {
struct MotionHistory;
struct Output;
}

struct ControlsMenu;
struct DebugUi;
struct GameState;
struct Replay;

enum class HostFrameStatus { ready, suspended, quit };

struct FrameClock {
    std::uint64_t previous_time{};
    std::uint64_t frame_started{};
    double elapsed{};
    double accumulator{};
    int rendered{};
    int render_limit{};
    int render_rate_cap{60};
};

struct FrameInput {
    ButtonBuffer game;
};

void start_clock(FrameClock& clock);
void update_clock(FrameClock& clock);
bool sample_host_input(GubsyRuntime& runtime, ControlsMenu& controls, FrameInput& input);
bool step_due(FrameClock& clock);
float interpolation_alpha(const FrameClock& clock);
void pace(const FrameClock& clock);

HostFrameStatus begin_host_frame(GubsyRuntime& runtime, const GubsyFrame& frame,
                                 bool automated, bool& host_active, FrameClock& clock,
                                 const settings::Settings& settings, ControlsMenu& controls,
                                 DebugUi& debug, FrameInput& input, GameState& game);
void apply_debug_requests(GubsyRuntime& runtime, DebugUi& debug, Replay& replay,
                          GameState& game, const content::Catalog& content,
                          audio::Output& audio, FrameInput& input,
                          video::MotionHistory& motion);
void advance_game_frame(FrameClock& clock, DebugUi& debug, Replay& replay, GameState& game,
                        FrameInput& input, video::MotionHistory& motion, audio::Output& audio,
                        bool play_audio);
bool render_host_frame(GubsyRuntime& runtime, GubsyFrame& frame, FrameClock& clock,
                       GameState& game, const content::Catalog& content,
                       settings::Settings& settings, video::Output& output,
                       video::MotionHistory& motion, ControlsMenu& controls, DebugUi& debug,
                       Replay& replay, audio::Output& audio, bool& applied_vsync);

} // namespace sml
