#include "content/game_resources.hpp"

namespace sml::content {

GameResources make_game_resources(const Catalog& catalog) {
    GameResources resources;
    resources.bonus_prize_rotations = catalog.presentation.bonus_sprites.prize_rotations;
    resources.actors.reserve(catalog.actors.size());
    for (const ActorDefinition& source : catalog.actors) {
        sml::ActorResource actor;
        actor.id = source.id;
        actor.flags = source.flags;
        actor.dimensions = source.dimensions;
        actor.health = source.health;
        actor.hit_replacements = source.hit_replacements;
        actor.commands.reserve(source.commands.size());
        bool has_preview = false;
        for (const ActorCommand& command : source.commands) {
            actor.commands.push_back({
                .type = static_cast<sml::ActorCommandType>(command.type),
                .value = command.value,
                .script_offset = command.script_offset,
            });
            if (!has_preview && command.type == ActorCommandType::sprite) {
                actor.preview_sprite = command.value;
                has_preview = true;
            }
        }
        resources.actors.push_back(std::move(actor));
    }
    resources.levels.reserve(catalog.levels.size());
    for (const Level& source : catalog.levels) {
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
                .actor = spawn.actor_id,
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
                .content = item.content_code,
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
                    .content = item.content_code,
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
        resources.levels.push_back(std::move(level));
    }
    resources.demos.reserve(catalog.demos.size());
    for (const Demo& source : catalog.demos) {
        DemoResource demo;
        demo.level = source.level;
        demo.inputs.reserve(source.inputs.size());
        for (const DemoInputRun& input : source.inputs) {
            demo.inputs.push_back({
                .held_buttons = input.held_buttons,
                .duration = input.duration,
            });
        }
        resources.demos.push_back(std::move(demo));
    }
    return resources;
}

} // namespace sml::content
