#include "content/game_resources_internal.hpp"

namespace sml::content::resource_detail {
namespace {

sml::BlockContent block_content(std::uint8_t value) {
    if (value == 0)
        return {};
    if (value == 0xC0U)
        return {.kind = sml::BlockContentKind::multi_coin};
    if (value == 0xF0U)
        return {.kind = sml::BlockContentKind::empty};
    return {.kind = sml::BlockContentKind::actor, .actor = sml::actor_kind(value)};
}

} // namespace

std::vector<sml::LevelResource> make_level_resources(const Campaign& levels) {
    std::vector<sml::LevelResource> result;
    result.reserve(levels.size());
    for (const Level& source : levels) {
        LevelResource level;
        level.index = source.index;
        level.world = source.world;

        // Screens zero through two are auxiliary/title preparation data. The
        // ordinary world starts at source screen three, matching GameState_02.
        constexpr std::size_t first_runtime_column = 3U * columns_per_screen;
        if (source.columns.size() > first_runtime_column) {
            level.columns.reserve(source.columns.size() - first_runtime_column);
            for (std::size_t index = first_runtime_column; index < source.columns.size(); ++index)
                level.columns.push_back({source.columns[index].tiles});
        }
        level.spawns.reserve(source.spawns.size());
        for (const SpawnRecord& spawn : source.spawns) {
            level.spawns.push_back({
                .id = {spawn.id.level, spawn.id.record},
                .actor = sml::actor_kind(spawn.actor_id),
                .progress = spawn.progress,
                .position = {spawn.world_x, spawn.top_y},
                .expert_only = spawn.expert_only,
            });
        }
        for (const BlockItem& item : source.items) {
            const std::size_t source_column =
                static_cast<std::size_t>(item.screen) * columns_per_screen + item.column;
            if (source_column < first_runtime_column)
                continue;
            level.blocks.push_back({
                .column = source_column - first_runtime_column,
                .row = item.row,
                .tile = item.block_tile,
                .content = block_content(item.content_code),
            });
        }
        for (const PipeWarp& pipe : source.warps) {
            const std::size_t source_column =
                static_cast<std::size_t>(pipe.screen) * columns_per_screen + pipe.column;
            if (source_column < first_runtime_column)
                continue;
            const int exit_screen = static_cast<int>(pipe.exit_screen) - 3;
            const int exit_camera = exit_screen > 0 ? exit_screen * original_view_width : 0;
            level.pipes.push_back({
                .column = source_column - first_runtime_column,
                .row = pipe.row,
                .room = pipe.destination_room,
                .exit_camera_x = exit_camera,
                .exit_player = {exit_camera + static_cast<int>(pipe.exit_x) - 16,
                                static_cast<int>(pipe.exit_y) - 22},
            });
        }
        for (const AuxiliaryRoom& source_room : source.rooms) {
            RoomResource room;
            room.id = source_room.id;
            room.columns.reserve(source_room.columns.size());
            for (const TileColumn& column : source_room.columns)
                room.columns.push_back({column.tiles});
            for (const BlockItem& item : source_room.items) {
                room.blocks.push_back({
                    .column = item.column,
                    .row = item.row,
                    .tile = item.block_tile,
                    .content = block_content(item.content_code),
                });
            }
            level.rooms.push_back(std::move(room));
        }
        for (const Goal& goal : source.goals) {
            level.goals.push_back({
                .kind = goal.kind == GoalKind::boss_switch ? sml::GoalKind::boss_switch
                                                           : sml::GoalKind::level_boundary,
                .position = {goal.world_x, goal.world_y},
                .tile = goal.tile,
            });
        }
        for (std::size_t index = 0; index < level.checkpoints.size(); ++index)
            level.checkpoints[index] = source.checkpoints[index].world_x;
        result.push_back(std::move(level));
    }
    return result;
}

} // namespace sml::content::resource_detail
