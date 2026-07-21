#include "content/levels_internal.hpp"

#include <algorithm>
#include <utility>

namespace sml::content::level_detail {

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

} // namespace sml::content::level_detail
