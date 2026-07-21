#include "content/levels_internal.hpp"

#include <utility>

namespace sml::content::level_detail {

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
                    bool one_screen) {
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

} // namespace sml::content::level_detail
