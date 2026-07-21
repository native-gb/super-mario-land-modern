#include "content/presentation_internal.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace sml::content::presentation_detail {

TileLayout column_layout(const Level& level, std::string_view id) {
    TileLayout layout;
    layout.width = level.columns.size();
    layout.height = rows_per_column;
    layout.tiles.resize(layout.width * layout.height, 0x2C);
    for (std::size_t column = 0; column < layout.width; ++column) {
        for (std::size_t row = 0; row < layout.height; ++row)
            layout.tiles[row * layout.width + column] = level.columns[column].tiles[row];
    }
    layout.source = level.terrain_source;
    layout.source.id = std::string(id);
    layout.source.decoder = "sml-column-layout";
    return layout;
}

TileLayout generated_layout(std::size_t width, std::size_t height, std::string_view id) {
    TileLayout layout;
    layout.width = width;
    layout.height = height;
    layout.tiles.resize(width * height, 0x2C);
    layout.source =
        provenance(id, RomSpan{}, "sml-presentation-rules", width * height, layout.tiles.size());
    return layout;
}

bool write_title_tile(TileLayout& layout, std::uint16_t address, std::uint8_t tile) {
    if (address < 0x9800U)
        return false;
    const std::uint16_t relative = static_cast<std::uint16_t>(address - 0x9800U);
    const std::size_t row = relative / 0x20U;
    const std::size_t column = relative % 0x20U;
    if (row >= layout.height || column >= layout.width)
        return false;
    layout.tiles[row * layout.width + column] = tile;
    return true;
}

bool title_header(const Rom& rom, TileLayout& result, std::string& error) {
    if (!contains(rom, title_header_code)) {
        error = "title header recipe leaves the validated ROM";
        return false;
    }
    TileLayout layout = generated_layout(20, 2, "title-header-layout");
    std::fill_n(layout.tiles.begin(), 20, rom.bytes[title_header_code.begin + 1U]);

    // Read the small sequence of absolute tile-map writes used after the title
    // level is decompressed. Positions and tile values both remain cartridge
    // content; this decoder only understands the write forms present here.
    std::uint16_t address = 0;
    std::size_t writes = 20;
    for (std::size_t cursor = 0x03A4; cursor < title_header_code.end;) {
        const std::uint8_t opcode = rom.bytes[cursor++];
        if (opcode == 0x21 && cursor + 1U < title_header_code.end) {
            address =
                static_cast<std::uint16_t>(rom.bytes[cursor] | (rom.bytes[cursor + 1U] << 8U));
            cursor += 2U;
        } else if (opcode == 0x2C) {
            address = static_cast<std::uint16_t>((address & 0xFF00U) | ((address + 1U) & 0x00FFU));
        } else if (opcode == 0x36 && cursor < title_header_code.end) {
            if (!write_title_tile(layout, address, rom.bytes[cursor++])) {
                error = "title header recipe writes outside its 20x2 layout";
                return false;
            }
            ++writes;
        }
    }
    if (writes != 27U) {
        error = "title header recipe has an unexpected write count";
        return false;
    }
    layout.source = provenance("title-header-layout", title_header_code, "sml-title-write-recipe",
                               writes, writes);
    result = std::move(layout);
    return true;
}

bool bonus_label(const Rom& rom, std::vector<std::uint8_t>& result, std::string& error) {
    std::uint8_t accumulator = 0;
    std::vector<std::uint8_t> tiles;
    for (std::size_t cursor = 0x3E17; cursor < 0x3E32;) {
        const std::uint8_t opcode = rom.bytes[cursor++];
        if (opcode == 0x3E && cursor < 0x3E32) {
            accumulator = rom.bytes[cursor++];
        } else if (opcode == 0x3D) {
            --accumulator;
        } else if (opcode == 0x22 || opcode == 0x77) {
            tiles.push_back(accumulator);
        } else if (opcode == 0x2C) {
            tiles.push_back(0x2C);
        } else {
            error = "bonus label recipe contains an unsupported instruction";
            return false;
        }
    }
    if (tiles.size() != 10U) {
        error = "bonus label recipe has an unexpected tile count";
        return false;
    }
    result = std::move(tiles);
    return true;
}

bool bonus_layout(const Rom& rom, TileLayout& result, std::string& error) {
    if (!contains(rom, bonus_code)) {
        error = "bonus layout recipe leaves the validated ROM";
        return false;
    }
    TileLayout layout = generated_layout(20, 18, "bonus-layout");
    layout.tiles[0] = rom.bytes[0x3DDE];
    std::fill(layout.tiles.begin() + 1, layout.tiles.begin() + 19, rom.bytes[0x3DE3]);
    layout.tiles[19] = rom.bytes[0x3DE9];
    for (std::size_t row = 1; row < 17; ++row) {
        layout.tiles[row * 20] = rom.bytes[0x3DF4];
        layout.tiles[row * 20 + 19] = rom.bytes[0x3DF4];
    }
    layout.tiles[17 * 20] = rom.bytes[0x3E07];
    std::fill(layout.tiles.begin() + 17 * 20 + 1, layout.tiles.begin() + 18 * 20 - 1,
              rom.bytes[0x3E0C]);
    layout.tiles[18 * 20 - 1] = rom.bytes[0x3E12];
    std::vector<std::uint8_t> label;
    if (!bonus_label(rom, label, error))
        return false;
    std::copy(label.begin(), label.end(), layout.tiles.begin() + 2U * 20U + 5U);
    layout.tiles[4 * 20 + 7] = rom.bytes[0x3E36];
    layout.tiles[4 * 20 + 9] = rom.bytes[0x3E3A];
    constexpr std::array<std::size_t, 4> floors{{7, 10, 13, 16}};
    for (const std::size_t row : floors) {
        for (std::size_t column = 1; column < 19; ++column)
            layout.tiles[row * 20 + column] = rom.bytes[0x3E3F];
    }
    layout.source = provenance("bonus-layout", bonus_code, "sml-bonus-write-recipe",
                               layout.tiles.size(), layout.tiles.size());
    result = std::move(layout);
    return true;
}

} // namespace sml::content::presentation_detail
