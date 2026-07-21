#include "debug_panels.hpp"

#include <imgui.h>

#include <array>

namespace sml::debug_ui {
namespace {

const char* phase_name(GamePhase phase) {
    constexpr std::array names{
        "Boot",         "Title",          "Level start", "Playing",
        "Player dying", "Level complete", "Game over",   "Ending",
    };
    return names[static_cast<std::size_t>(phase)];
}

} // namespace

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

} // namespace sml::debug_ui
