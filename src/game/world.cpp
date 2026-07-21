#include "game/world.hpp"

#include <algorithm>

namespace sml {

void load_world(World& world, const LevelResource& level) {
    world = {};
    world.level = level.index;
    world.world = level.world;
    world.columns = level.columns;
    world.overworld_columns = level.columns;
    world.pipes = level.pipes;
    world.rooms = level.rooms;
    world.goals = level.goals;
    world.checkpoints = level.checkpoints;
    world.blocks.reserve(level.blocks.size());
    for (const AuthoredBlock& block : level.blocks)
        world.blocks.push_back({.authored = block});
    world.overworld_blocks = world.blocks;
}

std::uint8_t tile_at(const World& world, std::size_t column, std::size_t row) {
    if (column >= world.columns.size() || row >= level_rows)
        return 0x2C;
    const auto changed = std::ranges::find_if(world.mutations, [column, row](const auto& item) {
        return item.column == column && item.row == row;
    });
    return changed == world.mutations.end() ? world.columns[column].tiles[row] : changed->tile;
}

std::uint8_t tile_at_pixel(const World& world, Vec2i point) {
    if (point.x < 0 || point.y < level_top)
        return 0x2C;
    return tile_at(world, static_cast<std::size_t>(point.x / tile_size),
                   static_cast<std::size_t>((point.y - level_top) / tile_size));
}

bool set_tile(World& world, std::size_t column, std::size_t row, std::uint8_t tile) {
    if (column >= world.columns.size() || row >= level_rows)
        return false;
    const auto changed = std::ranges::find_if(world.mutations, [column, row](const auto& item) {
        return item.column == column && item.row == row;
    });
    if (changed == world.mutations.end())
        world.mutations.push_back({column, row, tile});
    else
        changed->tile = tile;
    return true;
}

const BlockState* block_at(const World& world, std::size_t column, std::size_t row) {
    const auto found = std::ranges::find_if(world.blocks, [column, row](const auto& block) {
        return block.authored.column == column && block.authored.row == row;
    });
    return found == world.blocks.end() ? nullptr : &*found;
}

BlockState* block_at(World& world, std::size_t column, std::size_t row) {
    const auto found = std::ranges::find_if(world.blocks, [column, row](const auto& block) {
        return block.authored.column == column && block.authored.row == row;
    });
    return found == world.blocks.end() ? nullptr : &*found;
}

const PipeRoute* pipe_at(const World& world, std::size_t column, std::size_t row) {
    const auto found = std::ranges::find_if(world.pipes, [column, row](const auto& pipe) {
        return pipe.column == column && pipe.row == row;
    });
    return found == world.pipes.end() ? nullptr : &*found;
}

bool enter_room(World& world, std::uint8_t room_id) {
    const auto found = std::ranges::find_if(
        world.rooms, [room_id](const auto& room) { return room.id == room_id; });
    if (found == world.rooms.end())
        return false;
    world.overworld_mutations = world.mutations;
    world.overworld_blocks = world.blocks;
    world.location = WorldLocation::auxiliary_room;
    world.room = room_id;
    world.columns = found->columns;
    world.mutations.clear();
    world.blocks.clear();
    for (const AuthoredBlock& block : found->blocks)
        world.blocks.push_back({.authored = block});
    return true;
}

bool leave_room(World& world) {
    if (world.location != WorldLocation::auxiliary_room)
        return false;
    world.location = WorldLocation::overworld;
    world.room = 0;
    world.columns = world.overworld_columns;
    world.blocks = world.overworld_blocks;
    world.mutations = world.overworld_mutations;
    return true;
}

int world_width(const World& world) {
    return static_cast<int>(world.columns.size()) * tile_size;
}

int checkpoint_for(const World& world, int world_x) {
    int checkpoint = world.checkpoints.front();
    for (const int candidate : world.checkpoints) {
        if (candidate > world_x)
            break;
        checkpoint = candidate;
    }
    return checkpoint;
}

} // namespace sml
