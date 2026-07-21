#include "game/world.hpp"

#include <algorithm>

namespace sml {
namespace {

bool semisolid(std::uint8_t world, std::uint8_t tile) {
    switch (world) {
    case 1: return tile == 0x68 || tile == 0x69 || tile == 0x6A || tile == 0x7C;
    case 2: return tile == 0x60 || tile == 0x61 || tile == 0x63 || tile == 0x7C;
    case 3:
    case 4: return tile == 0x7C;
    default: return false;
    }
}

TerrainRole terrain_role(std::uint8_t world, std::uint8_t tile) {
    switch (tile) {
    case 0x5F: return TerrainRole::hidden_block;
    case 0x70: return TerrainRole::downward_pipe;
    case 0x77: return TerrainRole::side_pipe;
    case 0x7F: return TerrainRole::used_block;
    case 0x80: return TerrainRole::breakable_block;
    case 0x81: return TerrainRole::question_block;
    case 0x82: return TerrainRole::reusable_block;
    case 0x83: return TerrainRole::vehicle_exit;
    case 0xE1: return TerrainRole::boss_switch;
    case 0xED: return TerrainRole::spike;
    case 0xF4: return TerrainRole::coin;
    default: break;
    }
    if (semisolid(world, tile))
        return TerrainRole::semisolid;
    return tile >= 0x60 ? TerrainRole::solid : TerrainRole::passable;
}

} // namespace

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

TerrainRole terrain_at(const World& world, std::size_t column, std::size_t row) {
    return terrain_role(world.world, tile_at(world, column, row));
}

TerrainRole terrain_at_pixel(const World& world, Vec2i point) {
    return terrain_role(world.world, tile_at_pixel(world, point));
}

bool blocks_player(const World& world, Vec2i point, bool pass_semisolids) {
    const TerrainRole role = terrain_at_pixel(world, point);
    if (role == TerrainRole::hidden_block || role == TerrainRole::coin ||
        role == TerrainRole::passable) {
        return false;
    }
    return !pass_semisolids || role != TerrainRole::semisolid;
}

bool blocks_actor(const World& world, Vec2i point) {
    const std::uint8_t tile = tile_at_pixel(world, point);
    return tile >= 0x5F && tile < 0xF0;
}

bool blocks_projectile(const World& world, Vec2i point) {
    return blocks_projectile(terrain_at_pixel(world, point));
}

bool blocks_projectile(TerrainRole terrain) {
    return terrain != TerrainRole::passable && terrain != TerrainRole::hidden_block;
}

bool blocks_vehicle(const World& world, Vec2i point) {
    return blocks_vehicle(terrain_at_pixel(world, point));
}

bool blocks_vehicle(TerrainRole terrain) {
    return terrain != TerrainRole::passable && terrain != TerrainRole::hidden_block;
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

bool replace_terrain(World& world, std::size_t column, std::size_t row,
                     TerrainReplacement replacement) {
    constexpr std::array<std::uint8_t, 3> graphics{{0x2C, 0x7F, 0x82}};
    return set_tile(world, column, row, graphics[static_cast<std::size_t>(replacement)]);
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
