#include "debug_overlay_internal.hpp"

#include <algorithm>
#include <cstdio>

namespace sml::debug_overlay_detail {
namespace {

std::uint8_t block_content_code(const BlockContent& content) {
    switch (content.kind) {
    case BlockContentKind::none: return 0;
    case BlockContentKind::actor: return actor_id(content.actor);
    case BlockContentKind::multi_coin: return 0xC0;
    case BlockContentKind::empty: return 0xF0;
    }
    return 0;
}

const char* block_content_name(const BlockContent& content) {
    if (content.kind == BlockContentKind::multi_coin)
        return "coins";
    if (content.kind == BlockContentKind::empty)
        return "empty";
    if (content.kind != BlockContentKind::actor)
        return "none";
    switch (content.actor) {
    case ActorKind::mushroom_emerging: return "power";
    case ActorKind::heart_emerging: return "life";
    case ActorKind::star_emerging: return "star";
    default: return "actor";
    }
}

const char* terrain_name(TerrainRole terrain) {
    switch (terrain) {
    case TerrainRole::passable: return "decor";
    case TerrainRole::solid: return "solid";
    case TerrainRole::semisolid: return "ledge";
    case TerrainRole::hidden_block: return "hidden";
    case TerrainRole::coin: return "coin";
    case TerrainRole::spike: return "spike";
    case TerrainRole::downward_pipe:
    case TerrainRole::side_pipe: return "pipe";
    case TerrainRole::boss_switch: return "switch";
    case TerrainRole::vehicle_exit: return "exit";
    case TerrainRole::used_block: return "used";
    case TerrainRole::breakable_block: return "brick";
    case TerrainRole::question_block: return "question";
    case TerrainRole::reusable_block: return "reusable";
    }
    return "unknown";
}

} // namespace

void draw_terrain(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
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
            const auto source_column = static_cast<std::size_t>(column);
            const auto source_row = static_cast<std::size_t>(row);
            const std::uint8_t tile = tile_at(game.world, source_column, source_row);
            const TerrainRole terrain = terrain_at(game.world, source_column, source_row);
            if (terrain == TerrainRole::passable && tile == 0x2C)
                continue;
            char label[24];
            std::snprintf(label, sizeof(label), "%02X %s", tile, terrain_name(terrain));
            draw.AddText(view.world(static_cast<float>(column * tile_size),
                                    static_cast<float>(level_top + row * tile_size)),
                         IM_COL32(240, 240, 100, 235), label);
        }
    }
}

void draw_authored_content(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                           const OverlayTransform& view) {
    if (overlays.block_contents) {
        for (const BlockState& block : game.world.blocks) {
            const float x = static_cast<float>(block.authored.column * tile_size);
            const float y = static_cast<float>(level_top + block.authored.row * tile_size);
            char label[32];
            std::snprintf(
                label, sizeof(label), "%s %02X%s", block_content_name(block.authored.content),
                block_content_code(block.authored.content), block.consumed ? " used" : "");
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
                      entity.id.value, actor_id(entity.authored_actor));
        draw.AddText({center.x + 5.0F, center.y}, IM_COL32(255, 170, 40, 255), label);
    }
}

} // namespace sml::debug_overlay_detail
