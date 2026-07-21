#include "debug_overlay.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>

namespace sml {
namespace {

struct OverlayTransform {
    const GameState& game;
    const video::FrameLayout& layout;
    float display_x{1.0F};
    float display_y{1.0F};

    ImVec2 world(float x, float y) const {
        return {
            (static_cast<float>(layout.origin.x) + (x - game.camera.x) * layout.scale) * display_x,
            (static_cast<float>(layout.origin.y) + (y - game.camera.y) * layout.scale) * display_y,
        };
    }
};

OverlayTransform transform(const GameState& game, const video::FrameLayout& layout) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    return {
        .game = game,
        .layout = layout,
        .display_x = display.x / static_cast<float>(std::max(layout.host_width, 1)),
        .display_y = display.y / static_cast<float>(std::max(layout.host_height, 1)),
    };
}

ImU32 lifecycle_color(EntityLifecycle lifecycle) {
    switch (lifecycle) {
    case EntityLifecycle::waiting: return IM_COL32(140, 140, 140, 220);
    case EntityLifecycle::entering: return IM_COL32(80, 180, 255, 240);
    case EntityLifecycle::active: return IM_COL32(80, 255, 120, 240);
    case EntityLifecycle::defeated: return IM_COL32(255, 80, 80, 220);
    case EntityLifecycle::consumed: return IM_COL32(255, 180, 60, 220);
    case EntityLifecycle::completed: return IM_COL32(180, 80, 220, 200);
    }
    return IM_COL32_WHITE;
}

const char* block_content_name(std::uint8_t content) {
    switch (content) {
    case 0x28: return "power";
    case 0x2A: return "life";
    case 0x2C: return "star";
    case 0xC0: return "coins";
    case 0xF0: return "empty";
    case 0x07: return "actor";
    default: return "?";
    }
}

const char* tile_role(std::uint8_t tile) {
    if (tile == 0x2C)
        return "air";
    if (tile == 0xF4)
        return "coin";
    if (tile == 0x5F)
        return "hidden";
    if (tile == 0x70 || tile == 0x77)
        return "pipe";
    if (tile >= 0x60)
        return "solid";
    return "decor";
}

void terrain_overlay(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                     const OverlayTransform& view) {
    const int first_column = std::clamp(static_cast<int>(game.camera.x) / tile_size, 0,
                                        static_cast<int>(game.world.columns.size()));
    const int last_column =
        std::clamp(static_cast<int>(game.camera.x + static_cast<float>(game.camera.logical_width)) /
                           tile_size +
                       1,
                   0, static_cast<int>(game.world.columns.size()));
    const int first_row =
        std::clamp((static_cast<int>(game.camera.y) - level_top) / tile_size, 0, level_rows);
    const int last_row = std::clamp(
        (static_cast<int>(game.camera.y + static_cast<float>(game.camera.logical_height)) -
         level_top) /
                tile_size +
            1,
        0, level_rows);

    if (overlays.tile_grid) {
        for (int column = first_column; column <= last_column; ++column) {
            const float x = static_cast<float>(column * tile_size);
            draw.AddLine(view.world(x, static_cast<float>(level_top)),
                         view.world(x, static_cast<float>(level_top + level_rows * tile_size)),
                         IM_COL32(100, 180, 255, 90));
        }
        for (int row = first_row; row <= last_row; ++row) {
            const float y = static_cast<float>(level_top + row * tile_size);
            draw.AddLine(view.world(static_cast<float>(first_column * tile_size), y),
                         view.world(static_cast<float>(last_column * tile_size), y),
                         IM_COL32(100, 180, 255, 90));
        }
    }
    if (!overlays.tile_roles)
        return;
    for (int column = first_column; column < last_column; ++column) {
        for (int row = first_row; row < last_row; ++row) {
            const std::uint8_t tile = tile_at(game.world, static_cast<std::size_t>(column),
                                              static_cast<std::size_t>(row));
            if (tile == 0x2C)
                continue;
            char label[24];
            std::snprintf(label, sizeof(label), "%02X %s", tile, tile_role(tile));
            draw.AddText(view.world(static_cast<float>(column * tile_size),
                                    static_cast<float>(level_top + row * tile_size)),
                         IM_COL32(240, 240, 100, 235), label);
        }
    }
}

void authored_overlays(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                       const OverlayTransform& view) {
    if (overlays.block_contents) {
        for (const BlockState& block : game.world.blocks) {
            const float x = static_cast<float>(block.authored.column * tile_size);
            const float y = static_cast<float>(level_top + block.authored.row * tile_size);
            char label[32];
            std::snprintf(label, sizeof(label), "%s %02X%s",
                          block_content_name(block.authored.content), block.authored.content,
                          block.consumed ? " used" : "");
            draw.AddText(view.world(x, y), IM_COL32(255, 120, 220, 255), label);
        }
    }
    if (!overlays.spawn_points)
        return;
    for (std::size_t index = 0;
         index < game.entities.authored_count && index < game.entities.entities.size(); ++index) {
        const Entity& entity = game.entities.entities[index];
        const ImVec2 center = view.world(static_cast<float>(entity.authored_position.x),
                                         static_cast<float>(entity.authored_position.y));
        draw.AddLine({center.x - 5.0F, center.y}, {center.x + 5.0F, center.y},
                     IM_COL32(255, 170, 40, 255), 2.0F);
        draw.AddLine({center.x, center.y - 5.0F}, {center.x, center.y + 5.0F},
                     IM_COL32(255, 170, 40, 255), 2.0F);
        char label[48];
        std::snprintf(label, sizeof(label), "W%u-%u:R%u E%u %02X",
                      static_cast<unsigned>(entity.spawn.level / 3U + 1U),
                      static_cast<unsigned>(entity.spawn.level % 3U + 1U), entity.spawn.record,
                      entity.id.value, entity.authored_actor);
        draw.AddText({center.x + 5.0F, center.y}, IM_COL32(255, 170, 40, 255), label);
    }
}

void entity_overlays(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                     const OverlayTransform& view) {
    for (const Entity& entity : game.entities.entities) {
        if (overlays.triggers && entity.lifecycle == EntityLifecycle::waiting) {
            const float activation =
                static_cast<float>(entity.trigger_x - entity.activation_before);
            const ImVec2 top = view.world(activation, game.camera.y);
            const ImVec2 bottom = view.world(
                activation, game.camera.y + static_cast<float>(game.camera.logical_height));
            draw.AddLine(top, bottom, IM_COL32(255, 220, 70, 170), 1.0F);
        }
        if (overlays.territories && entity.territory.response != TerritoryResponse::none) {
            const ImVec2 left = view.world(static_cast<float>(entity.territory.left),
                                           static_cast<float>(entity.position.y + 8));
            const ImVec2 right = view.world(static_cast<float>(entity.territory.right),
                                            static_cast<float>(entity.position.y + 8));
            draw.AddLine(left, right, IM_COL32(255, 140, 50, 220), 2.0F);
            draw.AddCircleFilled(left, 3.0F, IM_COL32(255, 140, 50, 220));
            draw.AddCircleFilled(right, 3.0F, IM_COL32(255, 140, 50, 220));
        }
        if (!overlays.lifecycles && !overlays.collisions)
            continue;
        const int width = std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
        const int height = std::max(8, static_cast<int>(entity.dimensions & 0x0FU) * 8);
        const ImVec2 left = view.world(static_cast<float>(entity.position.x),
                                       static_cast<float>(entity.position.y + 8 - height));
        const ImVec2 right = view.world(static_cast<float>(entity.position.x + width),
                                        static_cast<float>(entity.position.y + 8));
        if (overlays.collisions)
            draw.AddRect(left, right, IM_COL32(255, 70, 180, 230), 0.0F, 0, 1.5F);
        if (overlays.lifecycles) {
            char label[64];
            if ((entity.id.value & 0x8000'0000U) == 0) {
                std::snprintf(label, sizeof(label), "W%u-%u:R%u E%u %02X/%d",
                              static_cast<unsigned>(entity.spawn.level / 3U + 1U),
                              static_cast<unsigned>(entity.spawn.level % 3U + 1U),
                              entity.spawn.record, entity.id.value, entity.actor,
                              static_cast<int>(entity.lifecycle));
            } else {
                std::snprintf(label, sizeof(label), "dyn E%u %02X/%d", entity.id.value,
                              entity.actor, static_cast<int>(entity.lifecycle));
            }
            draw.AddText(left, lifecycle_color(entity.lifecycle), label);
        }
    }
}

void player_contacts(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                     const OverlayTransform& view) {
    const int height = game.player.form == PlayerForm::small || game.player.crouched ? 16 : 24;
    const ImVec2 left = view.world(static_cast<float>(game.player.position.x + 5),
                                   static_cast<float>(game.player.position.y + 22 - height));
    const ImVec2 right = view.world(static_cast<float>(game.player.position.x + 17),
                                    static_cast<float>(game.player.position.y + 22));
    if (overlays.player_contacts)
        draw.AddRect(left, right, IM_COL32(70, 220, 255, 255), 0.0F, 0, 2.0F);
    if (!overlays.terrain_probes)
        return;

    const int side_top = game.player.form != PlayerForm::small && !game.player.crouched ? 2 : 13;
    const int second_foot =
        game.player.movement == MovementMode::running && game.player.jump == JumpPhase::none ? 14
                                                                                             : 10;
    const std::array<Vec2i, 10> probes{{
        {game.player.position.x + 6, game.player.position.y + 3},
        {game.player.position.x + 10, game.player.position.y + 3},
        {game.player.position.x + 2, game.player.position.y + side_top},
        {game.player.position.x + 14, game.player.position.y + side_top},
        {game.player.position.x + 2, game.player.position.y + 13},
        {game.player.position.x + 14, game.player.position.y + 13},
        {game.player.position.x + 6, game.player.position.y + 17},
        {game.player.position.x + second_foot, game.player.position.y + 17},
        {game.player.position.x + 6, game.player.position.y + 22},
        {game.player.position.x + 10, game.player.position.y + 22},
    }};
    for (const Vec2i probe : probes) {
        const ImU32 color = solid_at_pixel(game.world, probe, true) ? IM_COL32(255, 70, 70, 255)
                                                                    : IM_COL32(70, 255, 120, 255);
        draw.AddCircleFilled(view.world(static_cast<float>(probe.x), static_cast<float>(probe.y)),
                             3.0F, color);
    }
}

void room_overlay(ImDrawList& draw, const GameState& game, const OverlayTransform& view) {
    for (const PipeRoute& pipe : game.world.pipes) {
        const float x = static_cast<float>(pipe.column * tile_size);
        const float y = static_cast<float>(level_top + pipe.row * tile_size);
        draw.AddRect(view.world(x, y), view.world(x + tile_size, y + tile_size),
                     IM_COL32(80, 150, 255, 240), 0.0F, 0, 2.0F);
    }
    char location[48];
    std::snprintf(location, sizeof(location), "location %s  room %u",
                  game.world.location == WorldLocation::overworld ? "overworld" : "auxiliary",
                  game.world.room);
    draw.AddText(view.world(game.camera.x + 8.0F, game.camera.y + 24.0F),
                 IM_COL32(80, 150, 255, 255), location);
}

void camera_overlay(ImDrawList& draw, const GameState& game, const OverlayTransform& view) {
    draw.AddRect(view.world(game.camera.x, game.camera.y),
                 view.world(game.camera.x + static_cast<float>(game.camera.logical_width),
                            game.camera.y + static_cast<float>(game.camera.logical_height)),
                 IM_COL32(255, 255, 255, 180), 0.0F, 0, 1.0F);
    draw.AddRect(view.world(game.camera.stream_x, 0.0F),
                 view.world(game.camera.stream_x + original_view_width,
                            static_cast<float>(original_view_height)),
                 IM_COL32(80, 255, 255, 220), 0.0F, 0, 2.0F);
}

} // namespace

void draw_debug_overlays(const DebugOverlays& overlays, const GameState& game,
                         const video::FrameLayout& layout) {
    if (!overlays.triggers && !overlays.territories && !overlays.lifecycles &&
        !overlays.collisions && !overlays.rooms && !overlays.cameras && !overlays.tile_grid &&
        !overlays.tile_roles && !overlays.block_contents && !overlays.spawn_points &&
        !overlays.player_contacts && !overlays.terrain_probes) {
        return;
    }
    // The game has already been drawn by SDL. ImGui's background list keeps
    // diagnostics above gameplay while ordinary tool windows remain legible.
    ImDrawList& draw = *ImGui::GetBackgroundDrawList();
    const OverlayTransform view = transform(game, layout);
    terrain_overlay(draw, overlays, game, view);
    authored_overlays(draw, overlays, game, view);
    entity_overlays(draw, overlays, game, view);
    if (overlays.player_contacts || overlays.terrain_probes)
        player_contacts(draw, overlays, game, view);
    if (overlays.rooms)
        room_overlay(draw, game, view);
    if (overlays.cameras)
        camera_overlay(draw, game, view);
}

} // namespace sml
