#include "debug_panels.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>

namespace sml::debug_ui {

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
                ImGui::Text("%02X %s", actor_id(entity.actor), name(entity.actor));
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
                const BlockContent& content = block.authored.content;
                const unsigned content_code = content.kind == BlockContentKind::actor
                                                  ? actor_id(content.actor)
                                              : content.kind == BlockContentKind::multi_coin ? 0xC0U
                                              : content.kind == BlockContentKind::empty      ? 0xF0U
                                                                                             : 0U;
                ImGui::BulletText("%zu,%zu  tile %02X  content %02X  hits %u  %s%s",
                                  block.authored.column, block.authored.row, block.authored.tile,
                                  content_code, block.hits,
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

} // namespace sml::debug_ui
