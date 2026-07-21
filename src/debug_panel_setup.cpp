#include "debug_panels.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>

namespace sml::debug_ui {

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

} // namespace sml::debug_ui
