#pragma once

#include "game/resources.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sml {

struct TileMutation {
    std::size_t column{};
    std::size_t row{};
    std::uint8_t tile{};
};

enum class WorldLocation : std::uint8_t { overworld, auxiliary_room };

struct BlockState {
    AuthoredBlock authored;
    bool consumed{};
    bool activated{};
    std::uint8_t hits{};
};

struct World {
    std::uint8_t level{};
    std::uint8_t world{};
    WorldLocation location{WorldLocation::overworld};
    std::vector<AuthoredColumn> columns;
    std::vector<AuthoredColumn> overworld_columns;
    std::vector<TileMutation> mutations;
    std::vector<TileMutation> overworld_mutations;
    std::vector<BlockState> blocks;
    std::vector<BlockState> overworld_blocks;
    std::vector<PipeRoute> pipes;
    std::vector<RoomResource> rooms;
    std::vector<AuthoredGoal> goals;
    std::array<int, 6> checkpoints{{0, 640, 1280, 1920, 2560, 3200}};
    std::uint8_t room{};
    int checkpoint_x{};
};

void load_world(World& world, const LevelResource& level);
std::uint8_t tile_at(const World& world, std::size_t column, std::size_t row);
std::uint8_t tile_at_pixel(const World& world, Vec2i point);
bool set_tile(World& world, std::size_t column, std::size_t row, std::uint8_t tile);
const BlockState* block_at(const World& world, std::size_t column, std::size_t row);
BlockState* block_at(World& world, std::size_t column, std::size_t row);
const PipeRoute* pipe_at(const World& world, std::size_t column, std::size_t row);
bool enter_room(World& world, std::uint8_t room);
bool leave_room(World& world);
int world_width(const World& world);
int checkpoint_for(const World& world, int world_x);

} // namespace sml
