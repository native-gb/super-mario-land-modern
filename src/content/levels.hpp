#pragma once

#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

inline constexpr std::size_t level_count = 12;
inline constexpr std::size_t columns_per_screen = 20;
inline constexpr std::size_t rows_per_column = 16;

struct SpawnId {
    std::uint8_t level{};
    std::uint16_t record{};

    bool operator==(const SpawnId&) const = default;
};

struct TileColumn {
    std::array<std::uint8_t, rows_per_column> tiles{};
    RomSpan source;
};

struct SpawnRecord {
    SpawnId id;
    std::uint8_t progress{};
    std::uint8_t packed_position{};
    std::uint8_t actor_id{};
    bool expert_only{};
    int world_x{};
    int top_y{};
    RomSpan source;
};

enum class BlockContent : std::uint8_t {
    power_up,
    extra_life,
    star,
    multi_coin,
    empty,
    special_actor,
    unknown,
};

struct BlockItem {
    std::uint8_t screen{};
    std::uint8_t column{};
    std::uint8_t row{};
    std::uint8_t block_tile{};
    std::uint8_t content_code{};
    BlockContent content{BlockContent::unknown};
    RomSpan source;
};

struct PipeWarp {
    std::uint8_t screen{};
    std::uint8_t column{};
    std::uint8_t row{};
    std::uint8_t destination_room{};
    std::uint8_t exit_screen{};
    std::uint8_t exit_x{};
    std::uint8_t exit_y{};
    RomSpan source;
};

struct AuxiliaryRoom {
    std::uint8_t id{};
    std::vector<std::size_t> route_indices;
    std::vector<TileColumn> columns;
    std::vector<BlockItem> items;
    Provenance source;
};

struct Checkpoint {
    std::uint8_t index{};
    std::uint8_t source_screen{};
    int world_x{};
};

enum class GoalKind : std::uint8_t { level_boundary, boss_switch };

struct Goal {
    GoalKind kind{GoalKind::level_boundary};
    int world_x{};
    int world_y{};
    std::uint8_t tile{};
};

enum class TileRole : std::uint8_t {
    passable,
    solid,
    semisolid,
    hidden_block,
    collectible,
    spike,
    pipe_candidate,
    boss_switch,
    block,
};

struct Level {
    std::uint8_t index{};
    std::uint8_t world{};
    std::uint8_t bank{};
    std::vector<std::size_t> screen_offsets;
    std::vector<TileColumn> columns;
    std::vector<SpawnRecord> spawns;
    std::vector<BlockItem> items;
    std::vector<PipeWarp> warps;
    std::vector<AuxiliaryRoom> rooms;
    std::array<Checkpoint, 6> checkpoints;
    std::vector<Goal> goals;
    Provenance terrain_source;
    Provenance spawn_source;
    Provenance item_source;
    Provenance warp_source;
    Provenance navigation_source;

    std::size_t pixel_width() const {
        return columns.size() * 8U;
    }
};

using Campaign = std::array<Level, level_count>;

bool banked_rom_offset(std::uint8_t bank, std::uint16_t address, std::size_t& result);
bool decode_campaign(const Rom& rom, Campaign& result, std::string& error);
bool decode_title(const Rom& rom, Level& result, std::string& error);
bool decode_hangar(const Rom& rom, Level& result, std::string& error);
BlockContent classify_block_content(std::uint8_t code);
TileRole classify_tile(std::size_t world_index, std::uint8_t tile);
const char* name(BlockContent content);
const char* name(TileRole role);

} // namespace sml::content
