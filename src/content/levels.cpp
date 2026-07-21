#include "content/levels.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace sml::content {
namespace {

constexpr std::uint8_t blank_tile = 0x2C;
constexpr int gameplay_top = 16;
constexpr std::size_t maximum_screens = 64;
constexpr std::array<std::uint8_t, 4> world_banks{{2, 1, 3, 1}};
constexpr std::uint8_t metadata_bank = 3;
constexpr std::uint16_t warp_pointer_table = 0x651C;
constexpr std::uint16_t item_pointer_table = 0x6536;

struct BankReader {
    const Rom& rom;
    std::uint8_t bank{};

    bool byte(std::uint16_t& address, std::uint8_t& result, std::string& error) const {
        std::size_t offset = 0;
        if (!banked_rom_offset(bank, address, offset) || offset >= rom.bytes.size()) {
            error = "content stream reads outside its ROM bank";
            return false;
        }
        if (address == std::numeric_limits<std::uint16_t>::max()) {
            error = "content stream address overflows";
            return false;
        }
        result = rom.bytes[offset];
        ++address;
        return true;
    }

    bool word(std::uint16_t address, std::uint16_t& result, std::string& error) const {
        std::uint8_t low = 0;
        std::uint8_t high = 0;
        if (!byte(address, low, error) || !byte(address, high, error))
            return false;
        result = static_cast<std::uint16_t>(low | (static_cast<std::uint16_t>(high) << 8U));
        return true;
    }
};

std::string level_id(std::size_t index, std::string_view suffix) {
    return "level-" + std::to_string(index) + "-" + std::string(suffix);
}

bool decode_column(const BankReader& reader, std::uint16_t& address, TileColumn& result,
                   std::string& error) {
    std::size_t begin = 0;
    if (!banked_rom_offset(reader.bank, address, begin)) {
        error = "column pointer leaves its ROM bank";
        return false;
    }
    TileColumn column;
    column.tiles.fill(blank_tile);

    // Expand compact row/count commands until the column terminator. A repeated
    // tile fills the remainder of its current command, not the whole column.
    for (std::size_t command_count = 0; command_count < 32U; ++command_count) {
        std::uint8_t control = 0;
        if (!reader.byte(address, control, error))
            return false;
        if (control == 0xFE) {
            std::size_t end = 0;
            if (!banked_rom_offset(reader.bank, address, end)) {
                error = "decoded column leaves its ROM bank";
                return false;
            }
            column.source = {begin, end};
            result = column;
            return true;
        }

        const std::size_t row = static_cast<std::size_t>(control >> 4U);
        const std::uint8_t encoded_count = static_cast<std::uint8_t>(control & 0x0FU);
        const std::size_t count = encoded_count == 0 ? rows_per_column : encoded_count;
        if (row + count > rows_per_column) {
            error = "level column command extends beyond 16 rows";
            return false;
        }
        for (std::size_t index = 0; index < count; ++index) {
            std::uint8_t tile = 0;
            if (!reader.byte(address, tile, error))
                return false;
            if (tile != 0xFD) {
                column.tiles[row + index] = tile;
                continue;
            }

            std::uint8_t repeated = 0;
            if (!reader.byte(address, repeated, error))
                return false;
            for (; index < count; ++index)
                column.tiles[row + index] = repeated;
            break;
        }
    }
    error = "level column has no terminator within 32 commands";
    return false;
}

bool decode_terrain(const Rom& rom, std::uint8_t index, std::uint8_t world, std::uint8_t bank,
                    std::uint16_t table_address, Level& result, std::string& error,
                    bool one_screen = false) {
    const BankReader reader{rom, bank};
    std::uint16_t list_address = 0;
    if (!reader.word(table_address, list_address, error))
        return false;

    std::size_t pointer_offset = 0;
    std::size_t list_offset = 0;
    if (!banked_rom_offset(bank, table_address, pointer_offset) ||
        !banked_rom_offset(bank, list_address, list_offset)) {
        error = "level pointer table contains an invalid banked address";
        return false;
    }

    Level decoded;
    decoded.index = index;
    decoded.world = world;
    decoded.bank = bank;
    std::vector<RomSpan> spans{{pointer_offset, pointer_offset + 2U}};
    std::uint16_t list_cursor = list_address;
    for (std::size_t screen = 0; screen < maximum_screens; ++screen) {
        std::uint8_t low = 0;
        if (!reader.byte(list_cursor, low, error))
            return false;
        if (low == 0xFF) {
            std::size_t list_end = 0;
            if (!banked_rom_offset(bank, list_cursor, list_end)) {
                error = "level screen list leaves its ROM bank";
                return false;
            }
            spans.insert(spans.begin() + 1, {list_offset, list_end});
            decoded.terrain_source = {
                .id = level_id(index, "terrain"),
                .decoder = "sml-column-stream",
                .spans = std::move(spans),
                .expected_count = decoded.screen_offsets.size() * columns_per_screen,
                .decoded_count = decoded.columns.size(),
                .validated =
                    decoded.columns.size() == decoded.screen_offsets.size() * columns_per_screen,
            };
            result = std::move(decoded);
            return true;
        }

        std::uint8_t high = 0;
        if (!reader.byte(list_cursor, high, error))
            return false;
        const std::uint16_t screen_address =
            static_cast<std::uint16_t>(low | (static_cast<std::uint16_t>(high) << 8U));
        std::size_t screen_offset = 0;
        if (!banked_rom_offset(bank, screen_address, screen_offset)) {
            error = "level screen list contains an invalid banked address";
            return false;
        }
        decoded.screen_offsets.push_back(screen_offset);

        std::uint16_t column_cursor = screen_address;
        for (std::size_t column = 0; column < columns_per_screen; ++column) {
            TileColumn decoded_column;
            if (!decode_column(reader, column_cursor, decoded_column, error))
                return false;
            spans.push_back(decoded_column.source);
            decoded.columns.push_back(decoded_column);
        }
        if (one_screen) {
            std::size_t list_end = 0;
            if (!banked_rom_offset(bank, list_cursor, list_end)) {
                error = "single-screen list leaves its ROM bank";
                return false;
            }
            spans.insert(spans.begin() + 1, {list_offset, list_end});
            decoded.terrain_source = {
                .id = level_id(index, "terrain"),
                .decoder = "sml-column-stream",
                .spans = std::move(spans),
                .expected_count = columns_per_screen,
                .decoded_count = decoded.columns.size(),
                .validated = decoded.columns.size() == columns_per_screen,
            };
            result = std::move(decoded);
            return true;
        }
    }
    error = "level screen list has no terminator within 64 screens";
    return false;
}

bool decode_spawns(const Rom& rom, Level& level, std::string& error) {
    const BankReader reader{rom, level.bank};
    const std::uint16_t pointer_address =
        static_cast<std::uint16_t>(0x401AU + static_cast<unsigned int>(level.index) * 2U);
    std::uint16_t stream_address = 0;
    if (!reader.word(pointer_address, stream_address, error))
        return false;

    std::size_t pointer_offset = 0;
    std::size_t stream_offset = 0;
    if (!banked_rom_offset(level.bank, pointer_address, pointer_offset) ||
        !banked_rom_offset(level.bank, stream_address, stream_offset)) {
        error = "spawn table contains an invalid banked pointer";
        return false;
    }

    std::uint16_t cursor = stream_address;
    for (std::size_t record = 0; record < 256U; ++record) {
        std::size_t begin = 0;
        if (!banked_rom_offset(level.bank, cursor, begin)) {
            error = "spawn record leaves its ROM bank";
            return false;
        }
        std::uint8_t progress = 0;
        if (!reader.byte(cursor, progress, error))
            return false;
        if (progress == 0xFF) {
            std::size_t end = 0;
            if (!banked_rom_offset(level.bank, cursor, end)) {
                error = "spawn stream terminator leaves its ROM bank";
                return false;
            }
            level.spawn_source =
                provenance(level_id(level.index, "spawns"),
                           {{pointer_offset, pointer_offset + 2U}, {stream_offset, end}},
                           "sml-spawn-stream", level.spawns.size(), level.spawns.size());
            return true;
        }

        std::uint8_t packed_position = 0;
        std::uint8_t encoded_id = 0;
        if (!reader.byte(cursor, packed_position, error) ||
            !reader.byte(cursor, encoded_id, error)) {
            return false;
        }
        const int quarter_tile_x = static_cast<int>((packed_position & 0xC0U) >> 4U);
        level.spawns.push_back({
            .id = {level.index, static_cast<std::uint16_t>(record)},
            .progress = progress,
            .packed_position = packed_position,
            .actor_id = static_cast<std::uint8_t>(encoded_id & 0x7FU),
            .expert_only = (encoded_id & 0x80U) != 0,
            .world_x = static_cast<int>(progress) * 16 + quarter_tile_x,
            .top_y = static_cast<int>(packed_position & 0x1FU) * 8,
            .source = {begin, begin + 3U},
        });
    }
    error = "spawn stream has no terminator within 256 records";
    return false;
}

bool item_block(std::uint8_t tile) {
    return tile == 0x80 || tile == 0x5F || tile == 0x81;
}

std::size_t first_row(const TileColumn& column, bool (*matches)(std::uint8_t)) {
    const auto found = std::ranges::find_if(column.tiles, matches);
    return found == column.tiles.end() ? rows_per_column
                                       : static_cast<std::size_t>(found - column.tiles.begin());
}

bool decode_items(const Rom& rom, Level& level, std::string& error) {
    const BankReader reader{rom, metadata_bank};
    const std::uint16_t pointer_address = static_cast<std::uint16_t>(
        item_pointer_table + static_cast<unsigned int>(level.index) * 2U);
    std::uint16_t stream_address = 0;
    if (!reader.word(pointer_address, stream_address, error))
        return false;
    std::size_t pointer_offset = 0;
    std::size_t stream_offset = 0;
    if (!banked_rom_offset(metadata_bank, pointer_address, pointer_offset) ||
        !banked_rom_offset(metadata_bank, stream_address, stream_offset)) {
        error = "block item table contains an invalid bank-3 pointer";
        return false;
    }

    std::uint16_t cursor = stream_address;
    for (std::size_t count = 0; count < 128U; ++count) {
        std::size_t begin = 0;
        if (!banked_rom_offset(metadata_bank, cursor, begin)) {
            error = "block item record leaves ROM bank 3";
            return false;
        }
        std::uint8_t screen = 0;
        if (!reader.byte(cursor, screen, error))
            return false;
        if (screen == 0xFF) {
            std::size_t end = 0;
            if (!banked_rom_offset(metadata_bank, cursor, end))
                return false;
            level.item_source =
                provenance(level_id(level.index, "items"),
                           {{pointer_offset, pointer_offset + 2U}, {stream_offset, end}},
                           "sml-item-stream", level.items.size(), level.items.size());
            return true;
        }

        std::uint8_t column = 0;
        std::uint8_t content_code = 0;
        if (!reader.byte(cursor, column, error) || !reader.byte(cursor, content_code, error))
            return false;
        if (screen >= level.screen_offsets.size() || column >= columns_per_screen) {
            error = "block item record points outside its decoded level";
            return false;
        }
        const std::size_t absolute_column =
            static_cast<std::size_t>(screen) * columns_per_screen + column;
        const TileColumn& terrain = level.columns[absolute_column];
        const std::size_t row = first_row(terrain, item_block);
        if (row == rows_per_column) {
            error = "block item column has no eligible streamed block";
            return false;
        }
        level.items.push_back({
            .screen = screen,
            .column = column,
            .row = static_cast<std::uint8_t>(row),
            .block_tile = terrain.tiles[row],
            .content_code = content_code,
            .content = classify_block_content(content_code),
            .source = {begin, begin + 3U},
        });
    }
    error = "block item stream has no terminator within 128 records";
    return false;
}

bool pipe_tile(std::uint8_t tile) {
    return tile == 0x70;
}

bool decode_warps(const Rom& rom, Level& level, std::string& error) {
    const BankReader reader{rom, metadata_bank};
    const std::uint16_t pointer_address = static_cast<std::uint16_t>(
        warp_pointer_table + static_cast<unsigned int>(level.index) * 2U);
    std::uint16_t stream_address = 0;
    if (!reader.word(pointer_address, stream_address, error))
        return false;
    std::size_t pointer_offset = 0;
    std::size_t stream_offset = 0;
    if (!banked_rom_offset(metadata_bank, pointer_address, pointer_offset) ||
        !banked_rom_offset(metadata_bank, stream_address, stream_offset)) {
        error = "pipe warp table contains an invalid bank-3 pointer";
        return false;
    }

    std::uint16_t cursor = stream_address;
    for (std::size_t count = 0; count < 32U; ++count) {
        std::size_t begin = 0;
        if (!banked_rom_offset(metadata_bank, cursor, begin)) {
            error = "pipe warp record leaves ROM bank 3";
            return false;
        }
        std::uint8_t screen = 0;
        if (!reader.byte(cursor, screen, error))
            return false;
        if (screen == 0xFF) {
            std::size_t end = 0;
            if (!banked_rom_offset(metadata_bank, cursor, end))
                return false;
            level.warp_source =
                provenance(level_id(level.index, "warps"),
                           {{pointer_offset, pointer_offset + 2U}, {stream_offset, end}},
                           "sml-pipe-warp-stream", level.warps.size(), level.warps.size());
            return true;
        }

        std::uint8_t column = 0;
        std::uint8_t room = 0;
        std::uint8_t exit_screen = 0;
        std::uint8_t exit_x = 0;
        std::uint8_t exit_y = 0;
        if (!reader.byte(cursor, column, error) || !reader.byte(cursor, room, error) ||
            !reader.byte(cursor, exit_screen, error) || !reader.byte(cursor, exit_x, error) ||
            !reader.byte(cursor, exit_y, error)) {
            return false;
        }
        if (screen >= level.screen_offsets.size() || column >= columns_per_screen) {
            error = "pipe warp record points outside its decoded level";
            return false;
        }
        const std::size_t absolute_column =
            static_cast<std::size_t>(screen) * columns_per_screen + column;
        const std::size_t row = first_row(level.columns[absolute_column], pipe_tile);
        if (row == rows_per_column) {
            error = "pipe warp column has no vertical pipe opening";
            return false;
        }
        level.warps.push_back({
            .screen = screen,
            .column = column,
            .row = static_cast<std::uint8_t>(row),
            .destination_room = room,
            .exit_screen = exit_screen,
            .exit_x = exit_x,
            .exit_y = exit_y,
            .source = {begin, begin + 6U},
        });
    }
    error = "pipe warp stream has no terminator within 32 records";
    return false;
}

bool decode_rooms(Level& level, std::string& error) {
    constexpr std::size_t room_width = columns_per_screen;
    constexpr std::size_t collision_lookahead = 1;
    for (std::size_t route = 0; route < level.warps.size(); ++route) {
        const PipeWarp& warp = level.warps[route];
        const auto existing = std::ranges::find_if(
            level.rooms, [&warp](const auto& room) { return room.id == warp.destination_room; });
        if (existing != level.rooms.end()) {
            existing->route_indices.push_back(route);
            continue;
        }

        const std::size_t begin_column =
            static_cast<std::size_t>(warp.destination_room) * columns_per_screen;
        const std::size_t end_column = begin_column + room_width + collision_lookahead;
        if (end_column > level.columns.size()) {
            error = "auxiliary room lacks its collision lookahead column";
            return false;
        }
        AuxiliaryRoom room;
        room.id = warp.destination_room;
        room.route_indices.push_back(route);
        std::vector<RomSpan> spans;
        room.columns.reserve(room_width + collision_lookahead);
        for (std::size_t column = begin_column; column < end_column; ++column) {
            room.columns.push_back(level.columns[column]);
            spans.push_back(level.columns[column].source);
        }
        for (const BlockItem& item : level.items) {
            if (item.screen != warp.destination_room)
                continue;
            room.items.push_back(item);
            spans.push_back(item.source);
        }
        room.source = {
            .id = level_id(level.index, "room-" + std::to_string(room.id)),
            .decoder = "sml-auxiliary-room-view",
            .spans = std::move(spans),
            .expected_count = room_width + collision_lookahead,
            .decoded_count = room.columns.size(),
            .validated = room.columns.size() == room_width + collision_lookahead,
        };
        level.rooms.push_back(std::move(room));
    }
    return true;
}

void decode_navigation(Level& level) {
    constexpr std::size_t first_runtime_column = 3U * columns_per_screen;
    for (std::size_t index = 0; index < level.checkpoints.size(); ++index) {
        level.checkpoints[index] = {
            .index = static_cast<std::uint8_t>(index),
            .source_screen = static_cast<std::uint8_t>(3U + index * 4U),
            .world_x = static_cast<int>(index * 4U * columns_per_screen * 8U),
        };
    }
    const std::size_t runtime_columns = level.columns.size() > first_runtime_column
                                            ? level.columns.size() - first_runtime_column
                                            : 0;
    level.goals.push_back({
        .kind = GoalKind::level_boundary,
        .world_x = static_cast<int>(runtime_columns * 8U),
        .world_y = 0,
        .tile = 0,
    });
    for (std::size_t column = first_runtime_column; column < level.columns.size(); ++column) {
        for (std::size_t row = 0; row < rows_per_column; ++row) {
            if (level.columns[column].tiles[row] != 0xE1)
                continue;
            level.goals.push_back({
                .kind = GoalKind::boss_switch,
                .world_x = static_cast<int>((column - first_runtime_column) * 8U),
                .world_y = gameplay_top + static_cast<int>(row * 8U),
                .tile = 0xE1,
            });
        }
    }
    level.navigation_source = {
        .id = level_id(level.index, "navigation"),
        .decoder = "sml-checkpoint-and-goal-rules",
        .spans = {},
        .expected_count = level.checkpoints.size() + level.goals.size(),
        .decoded_count = level.checkpoints.size() + level.goals.size(),
        .validated = true,
    };
}

bool semisolid(std::size_t world, std::uint8_t tile) {
    switch (world) {
    case 0: return tile == 0x68 || tile == 0x69 || tile == 0x6A || tile == 0x7C;
    case 1: return tile == 0x60 || tile == 0x61 || tile == 0x63 || tile == 0x7C;
    case 2:
    case 3: return tile == 0x7C;
    default: return false;
    }
}

} // namespace

bool banked_rom_offset(std::uint8_t bank, std::uint16_t address, std::size_t& result) {
    if (bank == 0) {
        if (address >= 0x4000U)
            return false;
        result = address;
        return true;
    }
    if (address < 0x4000U || address >= 0x8000U)
        return false;
    result = static_cast<std::size_t>(bank) * 0x4000U + static_cast<std::size_t>(address - 0x4000U);
    return true;
}

bool decode_campaign(const Rom& rom, Campaign& result, std::string& error) {
    error.clear();
    Campaign decoded;
    for (std::size_t index = 0; index < decoded.size(); ++index) {
        const std::uint8_t bank = world_banks[index / 3U];
        const std::uint16_t table_address =
            static_cast<std::uint16_t>(0x4000U + static_cast<unsigned int>(index) * 2U);
        Level level;
        if (!decode_terrain(rom, static_cast<std::uint8_t>(index),
                            static_cast<std::uint8_t>(index / 3U + 1U), bank, table_address, level,
                            error) ||
            !decode_spawns(rom, level, error) || !decode_items(rom, level, error) ||
            !decode_warps(rom, level, error) || !decode_rooms(level, error)) {
            return false;
        }
        decode_navigation(level);
        decoded[index] = std::move(level);
    }
    result = std::move(decoded);
    return true;
}

bool decode_title(const Rom& rom, Level& result, std::string& error) {
    return decode_terrain(rom, 12, 0, 2, 0x4018, result, error, true);
}

bool decode_hangar(const Rom& rom, Level& result, std::string& error) {
    return decode_terrain(rom, 12, 0, 3, 0x4018, result, error);
}

BlockContent classify_block_content(std::uint8_t code) {
    switch (code) {
    case 0x28: return BlockContent::power_up;
    case 0x2A: return BlockContent::extra_life;
    case 0x2C: return BlockContent::star;
    case 0xC0: return BlockContent::multi_coin;
    case 0xF0: return BlockContent::empty;
    case 0x07: return BlockContent::special_actor;
    default: return BlockContent::unknown;
    }
}

TileRole classify_tile(std::size_t world_index, std::uint8_t tile) {
    switch (tile) {
    case 0x5F: return TileRole::hidden_block;
    case 0xF4: return TileRole::collectible;
    case 0xED: return TileRole::spike;
    case 0x70:
    case 0x77: return TileRole::pipe_candidate;
    case 0xE1: return TileRole::boss_switch;
    case 0x7F:
    case 0x80:
    case 0x81:
    case 0x82: return TileRole::block;
    default: break;
    }
    if (tile < 0x60)
        return TileRole::passable;
    if (semisolid(world_index, tile))
        return TileRole::semisolid;
    return TileRole::solid;
}

const char* name(BlockContent content) {
    switch (content) {
    case BlockContent::power_up: return "power-up";
    case BlockContent::extra_life: return "extra life";
    case BlockContent::star: return "star";
    case BlockContent::multi_coin: return "multi-coin";
    case BlockContent::empty: return "empty";
    case BlockContent::special_actor: return "special actor";
    case BlockContent::unknown: return "unknown";
    }
    return "unknown";
}

const char* name(TileRole role) {
    switch (role) {
    case TileRole::passable: return "passable";
    case TileRole::solid: return "solid";
    case TileRole::semisolid: return "semisolid";
    case TileRole::hidden_block: return "hidden block";
    case TileRole::collectible: return "collectible";
    case TileRole::spike: return "spike";
    case TileRole::pipe_candidate: return "pipe candidate";
    case TileRole::boss_switch: return "boss switch";
    case TileRole::block: return "block";
    }
    return "unknown";
}

} // namespace sml::content
