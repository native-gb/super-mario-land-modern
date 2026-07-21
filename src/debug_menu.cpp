#include "debug_menu.hpp"
#include "debug_panels.hpp"

#include "controls_menu.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace sml {
namespace {

void mark_custom(settings::Settings& settings) {
    settings.rules.behavior = BehaviorPreset::custom_rules;
}

bool draw_enhancements(settings::Settings& settings) {
    bool changed = false;
    int behavior = static_cast<int>(settings.rules.behavior);
    if (ImGui::Combo("Behavior preset", &behavior, "Original\0Enhanced\0Custom\0")) {
        settings::apply_behavior(settings, static_cast<BehaviorPreset>(behavior));
        changed = true;
    }
    int world = static_cast<int>(settings.rules.world);
    if (ImGui::Combo("World policy", &world, "Original streaming\0Expanded persistent\0")) {
        settings.rules.world = static_cast<WorldPolicy>(world);
        changed = true;
    }
    Enhancements& e = settings.rules.enhancements;
    const auto toggle = [&](const char* label, bool& value) {
        if (!ImGui::Checkbox(label, &value))
            return false;
        mark_custom(settings);
        return true;
    };

    if (ImGui::CollapsingHeader("Controls", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= toggle("Airborne reversal", e.airborne_reversal);
        changed |= toggle("Airborne run acceleration", e.airborne_run_acceleration);
        changed |= toggle("Crouched air steering", e.crouched_air_steering);
        changed |= toggle("Three-tick coyote time", e.coyote_time);
        changed |= toggle("Smooth ledge fall", e.smooth_ledge_fall);
    }
    if (ImGui::CollapsingHeader("Bugfixes", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= toggle("Reversal jump lock fix", e.reversal_jump_fix);
        changed |= toggle("Vehicle damage recovery fix", e.vehicle_damage_fix);
        changed |= toggle("Star score feedback fix", e.star_score_feedback_fix);
        changed |= toggle("Axis-separated reflection", e.axis_separated_superball_reflection);
        changed |= toggle("Independent block-content actors", e.independent_block_actors);
    }
    if (ImGui::CollapsingHeader("Pacing", ImGuiTreeNodeFlags_DefaultOpen))
        changed |= toggle("Fast score conversion", e.fast_score_conversion);
    if (ImGui::CollapsingHeader("Presentation", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= toggle("Bonus ladder climb pose", e.bonus_climb_animation);
        changed |= ImGui::Checkbox("Motion interpolation", &settings.motion_interpolation);
        ImGui::TextDisabled("Blends presentation snapshots; simulation remains fixed-rate.");
    }
    if (ImGui::CollapsingHeader("Audio", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= toggle("Polyphonic effects", e.polyphonic_effects);
        changed |= ImGui::SliderFloat("Music volume", &settings.music_volume, 0.0F, 1.0F);
        changed |= ImGui::SliderFloat("Effects volume", &settings.effects_volume, 0.0F, 1.0F);
    }
    if (ImGui::CollapsingHeader("Gameplay and accessibility", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= toggle("Two Superballs", e.two_superballs);
        changed |= toggle("Duplicate bonus flower gives 1-UP", e.duplicate_bonus_flower_reward);
        changed |= toggle("Extended vehicle projectile pool", e.extended_vehicle_projectiles);
        changed |= toggle("Dragonzamasu rise/fire/return cycle", e.dragonzamasu_patrol_cycle);
        changed |= ImGui::Checkbox("Infinite lives", &settings.rules.infinite_lives);
        ImGui::TextDisabled("Independent from behavior presets and disabled by default.");
    }
    return changed;
}

bool draw_display(DebugUi& ui, settings::Settings& settings, const video::FrameLayout& frame_layout,
                  video::RenderBackend active_backend) {
    bool changed = false;
    ImGui::Text("Render target: %d x %d", frame_layout.host_width, frame_layout.host_height);
    if (ImGui::Button("960 x 720"))
        ui.display_request = DisplayRequest::window_960;
    ImGui::SameLine();
    if (ImGui::Button("1280 x 720"))
        ui.display_request = DisplayRequest::window_1280;
    ImGui::SameLine();
    if (ImGui::Button("1920 x 1080"))
        ui.display_request = DisplayRequest::window_1920;
    if (ImGui::Button(settings.fullscreen ? "Return to window" : "Borderless fullscreen"))
        ui.display_request = DisplayRequest::toggle_fullscreen;
    ImGui::SameLine();
    ImGui::TextDisabled("F11");

    int view = static_cast<int>(settings.rules.view);
    if (ImGui::Combo("View layout", &view,
                     "Original 160x144\0Expanded follow\0Fullscreen view\0Free debug\0")) {
        settings.rules.view = static_cast<ViewLayout>(view);
        changed = true;
    }
    if (settings.rules.view != ViewLayout::original_frame) {
        ImGui::TextUnformatted("Zoom");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-75.0F);
        if (settings.rules.view == ViewLayout::free_debug) {
            changed |= ImGui::SliderFloat("##zoom", &settings.rules.zoom, 0.125F, 8.0F, "%.3f");
        } else {
            int zoom = std::clamp(static_cast<int>(settings.rules.zoom + 0.5F), 1, 8);
            if (settings.rules.zoom != static_cast<float>(zoom)) {
                settings.rules.zoom = static_cast<float>(zoom);
                changed = true;
            }
            if (ImGui::SliderInt("##zoom", &zoom, 1, 8, "%dx")) {
                settings.rules.zoom = static_cast<float>(zoom);
                changed = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Default##zoom") && settings.rules.zoom != default_expanded_zoom) {
            settings.rules.zoom = default_expanded_zoom;
            changed = true;
        }
    }
    if (settings.rules.view != ViewLayout::original_frame &&
        settings.rules.view != ViewLayout::free_debug) {
        int follow = static_cast<int>(settings.rules.camera_follow);
        if (ImGui::Combo("Camera follow", &follow,
                         "Centered\0Forward biased (40%)\0SMW directional\0")) {
            settings.rules.camera_follow = static_cast<CameraFollow>(follow);
            changed = true;
        }
        int backtracking = static_cast<int>(settings.rules.backtracking);
        if (ImGui::Combo("Backtracking", &backtracking, "Allowed\0Forward stream lock\0")) {
            settings.rules.backtracking = static_cast<BacktrackingPolicy>(backtracking);
            changed = true;
        }
    }

    ImGui::SeparatorText("Renderer and pacing");
    int renderer = static_cast<int>(settings.renderer);
    if (ImGui::Combo("Renderer", &renderer, "GPU atlas\0CPU raster\0")) {
        settings.renderer = static_cast<video::RenderBackend>(renderer);
        changed = true;
    }
    ImGui::Text("Active backend: %s", settings::name(active_backend));
    if (active_backend != settings.renderer)
        ImGui::TextDisabled("Requested backend unavailable; using CPU fallback.");
    changed |= ImGui::Checkbox("Vsync", &settings.vsync);
    changed |= ImGui::Checkbox("Suspend when inactive", &settings.suspend_when_inactive);
    ImGui::TextDisabled("When disabled, unfocused simulation continues at the bounded frame rate.");
    if (settings.motion_interpolation) {
        int selected = 0;
        for (std::size_t index = 0; index < video::render_rate_limits.size(); ++index) {
            if (settings.render_rate_limit == video::render_rate_limits[index])
                selected = static_cast<int>(index);
        }
        if (ImGui::Combo("Frame limit", &selected,
                         "60 Hz\0"
                         "120 Hz\0"
                         "144 Hz\0"
                         "165 Hz\0"
                         "240 Hz\0")) {
            settings.render_rate_limit =
                video::render_rate_limits[static_cast<std::size_t>(selected)];
            changed = true;
        }
    } else {
        ImGui::Text("Frame limit: 60 Hz");
        ImGui::TextDisabled("Higher presentation rates require motion interpolation.");
    }
    return changed;
}

} // namespace

bool draw_debug_ui(DebugUi& ui, ControlsMenu& controls, GameState& game,
                   settings::Settings& settings, const content::Catalog& content,
                   audio::Output& audio, const Replay& replay,
                   const video::FrameLayout& frame_layout, video::RenderBackend active_backend) {
    if (!ui.visible)
        return false;
    begin_tool_layout_frame(ui);
    bool changed = false;
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Settings")) {
            ImGui::MenuItem("Enhancements", nullptr, &ui.settings_window);
            ImGui::MenuItem("Controls", nullptr, &controls.visible);
            ImGui::MenuItem("Display", nullptr, &ui.display_window);
            ImGui::EndMenu();
        }
        if (ui.layout == ToolLayout::tester && ImGui::BeginMenu("Debug")) {
            ImGui::MenuItem("Debug tools", nullptr, &ui.debug_tools_window);
            ImGui::Separator();
            if (ImGui::MenuItem("Deployed workspace"))
                apply_tool_layout(ui, controls, ToolLayout::deployed);
            if (ImGui::MenuItem("Tester workspace"))
                apply_tool_layout(ui, controls, ToolLayout::tester);
            if (ImGui::MenuItem("Re-arrange current workspace"))
                ui.arrange_requested = true;
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    place_tool_window(ui, ToolWindow::launcher);
    const char* launcher_title = ui.layout == ToolLayout::deployed
                                     ? "Native SML Modern Settings###SmlModernTools"
                                     : "Native SML Modern Tester###SmlModernTools";
    if (ImGui::Begin(launcher_title, &ui.visible)) {
        ImGui::TextDisabled("F1: settings  |  F2: tester tools  |  F3: overlays");
        if (ui.layout == ToolLayout::tester) {
            ImGui::SeparatorText("Workspace");
            if (ImGui::Button("Settings (F1)"))
                apply_tool_layout(ui, controls, ToolLayout::deployed);
            ImGui::SameLine();
            if (ImGui::SmallButton("Arrange"))
                ui.arrange_requested = true;
        }
        ImGui::SeparatorText("Settings");
        ImGui::Checkbox("Enhancements", &ui.settings_window);
        ImGui::Checkbox("Controls", &controls.visible);
        ImGui::Checkbox("Display", &ui.display_window);
        if (ui.layout == ToolLayout::tester && ImGui::CollapsingHeader("Debug"))
            ImGui::Checkbox("Debug tools", &ui.debug_tools_window);
    }
    ImGui::End();

    if (ui.debug_tools_window) {
        if (ImGui::Begin("Debug Tools", &ui.debug_tools_window,
                         ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Checkbox("Debug overlays", &ui.overlays_window);
            ImGui::Checkbox("Show selected overlays (F3)", &ui.overlays_visible);
            ImGui::Separator();
            ImGui::Checkbox("Game inspector", &ui.state_window);
            ImGui::Checkbox("Level, actors, and collision", &ui.entities_window);
            ImGui::Checkbox("ROM content", &ui.content_window);
            ImGui::Checkbox("Audio", &ui.audio_window);
            ImGui::Checkbox("Replay", &ui.replay_window);
            ImGui::Checkbox("Level select and state setup", &ui.setup_window);
        }
        ImGui::End();
    }
    if (ui.overlays_window) {
        place_tool_window(ui, ToolWindow::overlays);
        if (ImGui::Begin("Debug Overlays", &ui.overlays_window)) {
            ImGui::Checkbox("Tile grid", &ui.overlays.tile_grid);
            ImGui::Checkbox("Tile roles and IDs", &ui.overlays.tile_roles);
            ImGui::Checkbox("Block contents", &ui.overlays.block_contents);
            ImGui::Checkbox("Authored spawn points", &ui.overlays.spawn_points);
            ImGui::Checkbox("Activation triggers", &ui.overlays.triggers);
            ImGui::Checkbox("Territories", &ui.overlays.territories);
            ImGui::Checkbox("Lifecycles", &ui.overlays.lifecycles);
            ImGui::Checkbox("Active actor bounds", &ui.overlays.collisions);
            ImGui::Checkbox("Mario contact bounds", &ui.overlays.player_contacts);
            ImGui::Checkbox("Terrain probes", &ui.overlays.terrain_probes);
            ImGui::Checkbox("Rooms and pipes", &ui.overlays.rooms);
            ImGui::Checkbox("View and stream cameras", &ui.overlays.cameras);
        }
        ImGui::End();
    }
    if (ui.settings_window) {
        place_tool_window(ui, ToolWindow::enhancements);
        if (ImGui::Begin("Enhancements", &ui.settings_window))
            changed |= draw_enhancements(settings);
        ImGui::End();
    }
    if (ui.display_window) {
        place_tool_window(ui, ToolWindow::display);
        if (ImGui::Begin("Display", &ui.display_window))
            changed |= draw_display(ui, settings, frame_layout, active_backend);
        ImGui::End();
    }
    if (changed) {
        apply_runtime_rules(game, settings.rules);
        audio.set_volume(settings.music_volume, settings.effects_volume);
    }
    debug_ui::draw_state(ui, game);
    debug_ui::draw_entities(ui, game);
    debug_ui::draw_content(ui, content);
    debug_ui::draw_audio(ui, audio);
    debug_ui::draw_replay(ui, replay);
    debug_ui::draw_setup(ui, game);
    return changed;
}

} // namespace sml
