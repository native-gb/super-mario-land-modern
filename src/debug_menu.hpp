#pragma once

#include "audio/output.hpp"
#include "content/catalog.hpp"
#include "debug_layout.hpp"
#include "debug_overlay.hpp"
#include "game/replay.hpp"
#include "settings.hpp"

namespace sml {

struct ControlsMenu;

enum class ReplayRequest { none, record, stop, play, clear };
enum class DisplayRequest { none, window_960, window_1280, window_1920, toggle_fullscreen };

struct DebugUi {
    // Workspace visibility and deterministic simulation controls.
    ToolLayout layout{ToolLayout::deployed};
    bool arrange_requested{true};
    bool arranging{};
    bool visible{};
    bool debug_tools_window{};
    bool overlays_window{};
    bool overlays_visible{true};
    bool display_window{true};
    bool paused{};
    bool step{};

    // Independently placeable inspector windows.
    bool state_window{};
    bool entities_window{};
    bool content_window{};
    bool audio_window{};
    bool settings_window{true};
    bool replay_window{};
    bool setup_window{};

    // In-world diagnostics and host-facing requests.
    DebugOverlays overlays;
    ReplayRequest replay_request{ReplayRequest::none};
    DisplayRequest display_request{DisplayRequest::none};

    // Level/state setup is applied only at the next fixed-step boundary.
    StateSetup setup;
    int pipe_route{};
    bool pipe_route_requested{};
    bool setup_requested{};
};

bool draw_debug_ui(DebugUi& ui, ControlsMenu& controls, GameState& game,
                   settings::Settings& settings, const content::Catalog& content,
                   audio::Output& audio, const Replay& replay,
                   const video::FrameLayout& frame_layout, video::RenderBackend active_backend);

} // namespace sml
