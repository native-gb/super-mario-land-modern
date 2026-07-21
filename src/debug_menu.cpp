#include "debug_menu.hpp"

#include "controls_menu.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace sml {
namespace {

const char* phase_name(GamePhase phase) {
    constexpr std::array names{
        "Boot",         "Title",          "Level start", "Playing",
        "Player dying", "Level complete", "Game over",   "Ending",
    };
    return names[static_cast<std::size_t>(phase)];
}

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

void draw_state(DebugUi& ui, const GameState& game) {
    if (!ui.state_window)
        return;
    place_tool_window(ui, ToolWindow::state);
    if (ImGui::Begin("SML State", &ui.state_window)) {
        if (ImGui::Button(ui.paused ? "Resume simulation" : "Pause simulation"))
            ui.paused = !ui.paused;
        ImGui::SameLine();
        if (ImGui::Button("Step once"))
            ui.step = true;
        ImGui::Text("Phase: %s  Tick: %llu", phase_name(game.phase),
                    static_cast<unsigned long long>(game.tick));
        ImGui::Text("Level: %u  World: %u  Room: %u", game.session.level, game.world.world,
                    game.world.room);
        ImGui::Text("Lives: %u  Coins: %u  Score: %u  Time: %d", game.session.lives,
                    game.session.coins, game.session.score, game.session.time);
        ImGui::Text("Player: (%d,%d)  Form: %d  Jump: %d", game.player.position.x,
                    game.player.position.y, static_cast<int>(game.player.form),
                    static_cast<int>(game.player.jump));
        ImGui::Text("Velocity: %d,%d  Grounded: %s  Facing: %s", game.player.velocity.x,
                    game.player.velocity.y, game.player.grounded ? "yes" : "no",
                    game.player.facing_left ? "left" : "right");
        ImGui::Text("Movement: %d  Direction: %d  Momentum: %u  Phase: %u",
                    static_cast<int>(game.player.movement), static_cast<int>(game.player.direction),
                    game.player.momentum, game.player.movement_phase);
        ImGui::Text("Jump curve: %u  Restore: %u  Smooth fall: %s/%u  Coyote: %u",
                    game.player.jump_curve, game.player.jump_restore,
                    game.player.smooth_fall ? "active" : "off", game.player.smooth_fall_curve,
                    game.player.coyote_ticks);
        ImGui::Text("Vehicle: %d  Fire: %u  Scroll: %u  Boss defeated: %s",
                    static_cast<int>(game.vehicle.mode), game.vehicle.fire_timer,
                    game.vehicle.scroll_phase, game.vehicle.final_boss_defeated ? "yes" : "no");
        ImGui::Text("Flow: death %d  completion %d  pipe %d  paused %s",
                    static_cast<int>(game.death.stage), static_cast<int>(game.completion.stage),
                    static_cast<int>(game.pipe.transition), game.paused ? "yes" : "no");
        ImGui::Text("Camera: %.1f,%.1f  Stream: %.1f  View: %dx%d", game.camera.x, game.camera.y,
                    game.camera.stream_x, game.camera.viewport_width, game.camera.viewport_height);
        ImGui::Text("Timing: cadence %u  timer divider %u  start delay %u", game.frame_cadence,
                    game.session.timer_divider, game.session.timer_start_delay);
        ImGui::Text("Events this step: %zu", game.events.items.size());
        for (const GameEvent& event : game.events.items)
            ImGui::BulletText("type %d  entity %u  value %d", static_cast<int>(event.type),
                              event.entity.value, event.value);
    }
    ImGui::End();
}

void draw_entities(DebugUi& ui, const GameState& game) {
    if (!ui.entities_window)
        return;
    place_tool_window(ui, ToolWindow::entities);
    if (ImGui::Begin("Level, Actors, and Collision", &ui.entities_window)) {
        const auto active = std::ranges::count_if(game.entities.entities, [](const Entity& entity) {
            return entity.lifecycle == EntityLifecycle::active ||
                   entity.lifecycle == EntityLifecycle::entering;
        });
        ImGui::Text("Policy: %s  Authored/runtime: %zu/%zu  Active: %zu",
                    settings::name(game.rules.world), game.entities.authored_count,
                    game.entities.entities.size(), static_cast<std::size_t>(active));
        ImGui::Text("Terrain: %zu columns  Mutations: %zu  Blocks: %zu  Pipes: %zu",
                    game.world.columns.size(), game.world.mutations.size(),
                    game.world.blocks.size(), game.world.pipes.size());
        if (ImGui::BeginTable("entities", 12,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_ScrollY)) {
            constexpr std::array headers{
                "ID", "Actor",   "Life",       "Entrance",  "Lifetime", "X",
                "Y",  "Visible", "Activation", "Territory", "Response", "Parent",
            };
            for (const char* header : headers)
                ImGui::TableSetupColumn(header);
            ImGui::TableHeadersRow();
            for (const Entity& entity : game.entities.entities) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%u", entity.id.value);
                ImGui::TableNextColumn();
                ImGui::Text("%02X", entity.actor);
                ImGui::TableNextColumn();
                ImGui::Text("%d", static_cast<int>(entity.lifecycle));
                ImGui::TableNextColumn();
                ImGui::Text("%d", static_cast<int>(entity.entrance));
                ImGui::TableNextColumn();
                ImGui::Text("%d", static_cast<int>(entity.expanded_lifetime));
                ImGui::TableNextColumn();
                ImGui::Text("%d", entity.position.x);
                ImGui::TableNextColumn();
                ImGui::Text("%d", entity.position.y);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(entity.visible ? "yes" : "no");
                ImGui::TableNextColumn();
                ImGui::Text("%d (-%d)", entity.trigger_x, entity.activation_before);
                ImGui::TableNextColumn();
                ImGui::Text("%d..%d", entity.territory.left, entity.territory.right);
                ImGui::TableNextColumn();
                ImGui::Text("%d", static_cast<int>(entity.territory.response));
                ImGui::TableNextColumn();
                ImGui::Text("%u", entity.parent ? entity.parent->value : 0U);
            }
            ImGui::EndTable();
        }
        if (ImGui::CollapsingHeader("Blocks")) {
            for (const BlockState& block : game.world.blocks) {
                ImGui::BulletText("%zu,%zu  tile %02X  content %02X  hits %u  %s%s",
                                  block.authored.column, block.authored.row, block.authored.tile,
                                  block.authored.content, block.hits,
                                  block.consumed ? "consumed" : "available",
                                  block.activated ? "  activated" : "");
            }
        }
        if (ImGui::CollapsingHeader("Pipe routes")) {
            for (std::size_t index = 0; index < game.world.pipes.size(); ++index) {
                const PipeRoute& pipe = game.world.pipes[index];
                ImGui::BulletText("%zu: tile %zu,%zu -> room %u -> player %d,%d / camera %d", index,
                                  pipe.column, pipe.row, pipe.room, pipe.exit_player.x,
                                  pipe.exit_player.y, pipe.exit_camera_x);
            }
        }
    }
    ImGui::End();
}

void draw_content(DebugUi& ui, const content::Catalog& content) {
    if (!ui.content_window)
        return;
    if (ImGui::Begin("SML ROM Content", &ui.content_window)) {
        ImGui::Text("SHA-1: %s", content.rom_sha1.c_str());
        ImGui::Text("SHA-256: %s", content.rom_sha256.c_str());
        ImGui::Text("Levels: %zu  Actors: %zu  Demos: %zu", content.levels.size(),
                    content.actors.size(), content.demos.size());
        ImGui::Text("Songs: %zu  Square/noise effects: %zu/%zu", content.audio.songs.size(),
                    content.audio.square_effects.size(), content.audio.noise_effects.size());
        ImGui::Text("Graphics worlds: %zu", content.graphics.worlds.size());
        ImGui::Text("Actor provenance: %zu spans, %zu bytes (%s)",
                    content.actor_source.spans.size(), content.actor_source.byte_count(),
                    content.actor_source.decoder.c_str());
        for (const content::Level& level : content.levels) {
            const std::size_t source_bytes =
                level.terrain_source.byte_count() + level.spawn_source.byte_count() +
                level.item_source.byte_count() + level.warp_source.byte_count() +
                level.navigation_source.byte_count();
            ImGui::BulletText("Level %u: %zu columns, %zu spawns, %zu rooms, %zu source bytes",
                              level.index, level.columns.size(), level.spawns.size(),
                              level.rooms.size(), source_bytes);
        }
    }
    ImGui::End();
}

void draw_audio(DebugUi& ui, audio::Output& output) {
    if (!ui.audio_window)
        return;
    if (ImGui::Begin("SML Audio", &ui.audio_window)) {
        const audio::Director& director = output.director();
        ImGui::Text("Output: %s  Queued: %d", output.available() ? "available" : "unavailable",
                    output.queued_bytes());
        ImGui::Text("Song: %u  Stereo: %02X  SFX voices: %zu", director.driver.active_music,
                    director.driver.output.stereo_mask, output.polyphonic_voice_count());
        const auto music = output.music_meters();
        const auto effects = output.effect_meters();
        constexpr std::array labels{"Pulse 1", "Pulse 2", "Wave", "Noise"};
        for (std::size_t index = 0; index < labels.size(); ++index) {
            ImGui::Text("%s", labels[index]);
            ImGui::SameLine(70.0F);
            ImGui::ProgressBar(music[index], ImVec2(90, 0), "music");
            ImGui::SameLine();
            ImGui::ProgressBar(effects[index], ImVec2(90, 0), "sfx");
        }
        for (std::uint8_t song = 1; song <= 19; ++song) {
            ImGui::PushID(song);
            if (ImGui::SmallButton("music"))
                output.audition_music(song);
            ImGui::SameLine();
            ImGui::Text("%u", song);
            ImGui::PopID();
            if (song % 5U != 0)
                ImGui::SameLine();
        }
        ImGui::SeparatorText("Effects");
        for (std::uint8_t effect = 1; effect <= 11; ++effect) {
            ImGui::PushID(100 + effect);
            if (ImGui::SmallButton("square"))
                output.audition_square(effect);
            ImGui::SameLine();
            ImGui::Text("%u", effect);
            ImGui::PopID();
            if (effect % 4U != 0)
                ImGui::SameLine();
        }
        for (std::uint8_t effect = 1; effect <= 4; ++effect) {
            ImGui::PushID(200 + effect);
            if (ImGui::SmallButton("noise"))
                output.audition_noise(effect);
            ImGui::SameLine();
            ImGui::Text("%u", effect);
            ImGui::PopID();
            if (effect != 4)
                ImGui::SameLine();
        }
        if (ImGui::Button("Wave / boss hit"))
            output.audition_wave();
    }
    ImGui::End();
}

void draw_replay(DebugUi& ui, const Replay& replay) {
    if (!ui.replay_window)
        return;
    if (ImGui::Begin("SML Replay", &ui.replay_window)) {
        if (ImGui::Button("Record"))
            ui.replay_request = ReplayRequest::record;
        ImGui::SameLine();
        if (ImGui::Button("Stop"))
            ui.replay_request = ReplayRequest::stop;
        ImGui::SameLine();
        if (ImGui::Button("Play"))
            ui.replay_request = ReplayRequest::play;
        ImGui::SameLine();
        if (ImGui::Button("Clear"))
            ui.replay_request = ReplayRequest::clear;
        ImGui::Text("%s  %zu / %zu",
                    replay.recording ? "recording"
                    : replay.playing ? "playing"
                                     : "idle",
                    replay.position, replay.inputs.size());
        ImGui::Text("Identity schema: %u  ROM: %s", replay.identity.schema,
                    replay.identity.rom_sha1.c_str());
    }
    ImGui::End();
}

void draw_setup(DebugUi& ui, const GameState& game) {
    if (!ui.setup_window)
        return;
    place_tool_window(ui, ToolWindow::setup);
    if (ImGui::Begin("Level Select and State Setup", &ui.setup_window)) {
        ImGui::SeparatorText("Campaign level");
        for (int level = 0; level < 12; ++level) {
            ImGui::PushID(level);
            char label[8];
            std::snprintf(label, sizeof(label), "%d-%d", level / 3 + 1, level % 3 + 1);
            if (ImGui::Button(label, ImVec2(52.0F, 0.0F)))
                ui.setup.level = static_cast<std::uint8_t>(level);
            ImGui::PopID();
            if (level % 3 != 2)
                ImGui::SameLine();
        }
        ImGui::Text("Selected: World %u-%u", ui.setup.level / 3U + 1U, ui.setup.level % 3U + 1U);
        if (ImGui::RadioButton("Normal", !ui.setup.expert))
            ui.setup.expert = false;
        ImGui::SameLine();
        if (ImGui::RadioButton("Expert", ui.setup.expert))
            ui.setup.expert = true;
        int checkpoint = ui.setup.checkpoint;
        if (ImGui::SliderInt("Checkpoint", &checkpoint, 0, 5))
            ui.setup.checkpoint = static_cast<std::uint8_t>(checkpoint);
        int form = static_cast<int>(ui.setup.form);
        if (ImGui::Combo("Player form", &form, "Small\0Super\0Fire\0"))
            ui.setup.form = static_cast<PlayerForm>(form);
        int lives = ui.setup.lives;
        if (ImGui::SliderInt("Lives", &lives, 0, 99))
            ui.setup.lives = static_cast<std::uint8_t>(lives);
        int coins = ui.setup.coins;
        if (ImGui::SliderInt("Coins", &coins, 0, 99))
            ui.setup.coins = static_cast<std::uint8_t>(coins);
        ImGui::SliderInt("Time", &ui.setup.time, 0, 999);
        ImGui::InputScalar("Score", ImGuiDataType_U32, &ui.setup.score);
        if (ImGui::Button("Start selected level")) {
            ui.pipe_route_requested = false;
            ui.setup_requested = true;
        }

        ImGui::SeparatorText("Authored pipe route");
        const auto level = std::ranges::find_if(game.resources.levels, [&ui](const auto& item) {
            return item.index == ui.setup.level;
        });
        if (level == game.resources.levels.end() || level->pipes.empty()) {
            ui.pipe_route = 0;
            ImGui::TextDisabled("This level has no auxiliary-room route.");
        } else {
            const int maximum = static_cast<int>(level->pipes.size() - 1U);
            ui.pipe_route = std::clamp(ui.pipe_route, 0, maximum);
            ImGui::SliderInt("Route", &ui.pipe_route, 0, maximum);
            const PipeRoute& pipe = level->pipes[static_cast<std::size_t>(ui.pipe_route)];
            ImGui::Text("Room %u | entry %zu,%zu | exit camera %d", pipe.room, pipe.column,
                        pipe.row, pipe.exit_camera_x);
            if (ImGui::Button("Start selected pipe route")) {
                ui.pipe_route_requested = true;
                ui.setup_requested = true;
            }
        }
        ImGui::TextDisabled("Applies before the next fixed step and clears session replay.");
    }
    ImGui::End();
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
    draw_state(ui, game);
    draw_entities(ui, game);
    draw_content(ui, content);
    draw_audio(ui, audio);
    draw_replay(ui, replay);
    draw_setup(ui, game);
    return changed;
}

} // namespace sml
