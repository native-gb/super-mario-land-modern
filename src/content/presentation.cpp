#include "content/presentation.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace sml::content {
namespace {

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

constexpr RomSpan title_header_code{0x039C, 0x03C0};
constexpr RomSpan bonus_code{0x3DD7, 0x3E83};
constexpr RomSpan pause_tiles{0x079A, 0x07A3};
constexpr RomSpan game_over_text{0x1CD7, 0x1CE8};
constexpr RomSpan time_up_text{0x1D14, 0x1D1D};
constexpr RomSpan credits_text{0x1557, 0x161B};
constexpr RomSpan fake_daisy_text{0x0FE1, 0x0FFD};
constexpr RomSpan daisy_greeting_text{0x1183, 0x1194};
constexpr RomSpan daisy_thanks_text{0x11BF, 0x11D0};
constexpr RomSpan quest_text{0x123F, 0x1254};
constexpr RomSpan end_object_data{0x14C4, 0x14DC};
constexpr RomSpan bonus_walk_data{0x9C9D, 0x9CDD};
constexpr RomSpan bonus_stand_data{0xCD27, 0xCD2B};
constexpr RomSpan bonus_climb_data{0xCD43, 0xCD47};
constexpr RomSpan bonus_award_data{0xCD7F, 0xCD83};
constexpr RomSpan bonus_ladder_code{0x9B37, 0x9B43};

bool contains(const Rom& rom, RomSpan span) {
    return span.begin <= span.end && span.end <= rom.bytes.size();
}

std::optional<char> font_character(std::uint8_t tile) {
    if (tile <= 9)
        return static_cast<char>('0' + tile);
    if (tile >= 0x0A && tile <= 0x12)
        return static_cast<char>('a' + tile - 0x0A);
    if (tile >= 0x14 && tile <= 0x20)
        return static_cast<char>('k' + tile - 0x14);
    switch (tile) {
    case 0x22: return 'y';
    case 0x23: return '.';
    case 0x25: return ':';
    case 0x26: return ',';
    case 0x27: return 'z';
    case 0x28: return '!';
    case 0x29: return '-';
    case 0x2B: return '*';
    case 0x2C: return ' ';
    default: return std::nullopt;
    }
}

bool decode_message(const Rom& rom, RomSpan bounds, TextPage& page, RomSpan& source,
                    std::string& error) {
    if (!contains(rom, bounds)) {
        error = "ending message leaves the validated ROM";
        return false;
    }
    page.lines.clear();
    std::string line;
    std::size_t cursor = bounds.begin;
    while (cursor < bounds.end) {
        const std::uint8_t tile = rom.bytes[cursor++];
        if (tile == 0xFF) {
            page.lines.push_back(std::move(line));
            source = {bounds.begin, cursor};
            return true;
        }
        if (tile == 0xFE) {
            page.lines.push_back(std::move(line));
            line.clear();
            if (cursor >= bounds.end) {
                error = "ending message has no line-placement byte";
                return false;
            }
            ++cursor;
            continue;
        }
        const std::optional<char> character = font_character(tile);
        if (!character) {
            error = "ending message contains an unknown font tile";
            return false;
        }
        line.push_back(*character);
    }
    error = "ending message has no terminator";
    return false;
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

template <std::size_t Size>
bool copy_bytes(const Rom& rom, RomSpan span, std::array<std::uint8_t, Size>& result,
                std::string& error) {
    if (!contains(rom, span) || span.size() != Size) {
        error = "presentation byte table has an invalid ROM span";
        return false;
    }
    std::copy(rom.bytes.begin() + static_cast<std::ptrdiff_t>(span.begin),
              rom.bytes.begin() + static_cast<std::ptrdiff_t>(span.end), result.begin());
    return true;
}

bool decode_bonus_sprites(const Rom& rom, BonusPresentation& result, std::string& error) {
    if (!contains(rom, bonus_walk_data) || !contains(rom, bonus_ladder_code)) {
        error = "bonus sprite presentation leaves the validated ROM";
        return false;
    }
    BonusPresentation decoded;
    for (std::size_t frame = 0; frame < decoded.walk_tiles.size(); ++frame) {
        const std::size_t source = bonus_walk_data.begin + frame * 16U;
        std::copy_n(rom.bytes.begin() + static_cast<std::ptrdiff_t>(source), 4,
                    decoded.walk_tiles[frame].begin());
    }
    if (!copy_bytes(rom, bonus_stand_data, decoded.stand_tiles, error) ||
        !copy_bytes(rom, bonus_climb_data, decoded.climb_tiles, error) ||
        !copy_bytes(rom, bonus_award_data, decoded.award_tiles, error)) {
        return false;
    }
    for (std::size_t index = 0; index < decoded.ladder_tiles.size(); ++index)
        decoded.ladder_tiles[index] = rom.bytes[bonus_ladder_code.begin + index * 3U + 1U];
    for (std::size_t rotation = 0; rotation < decoded.prize_rotations.size(); ++rotation) {
        const std::size_t source = 0x3E7B + rotation;
        std::copy_n(rom.bytes.begin() + static_cast<std::ptrdiff_t>(source), 4,
                    decoded.prize_rotations[rotation].begin());
    }
    decoded.source = provenance("bonus-sprite-presentation",
                                {bonus_walk_data,
                                 bonus_stand_data,
                                 bonus_climb_data,
                                 bonus_award_data,
                                 bonus_ladder_code,
                                 {0x3E7B, 0x3E83}},
                                "sml-bonus-sprite-tables", 24, 24);
    result = std::move(decoded);
    return true;
}

bool decode_ending(const Rom& rom, EndingPresentation& result, std::string& error) {
    EndingPresentation decoded;
    RomSpan fake_source;
    RomSpan greeting_source;
    RomSpan thanks_source;
    RomSpan quest_source;
    if (!decode_message(rom, fake_daisy_text, decoded.fake_daisy_message, fake_source, error) ||
        !decode_message(rom, daisy_greeting_text, decoded.daisy_greeting, greeting_source, error) ||
        !decode_message(rom, daisy_thanks_text, decoded.daisy_thanks, thanks_source, error) ||
        !decode_message(rom, quest_text, decoded.quest_message, quest_source, error) ||
        !contains(rom, end_object_data)) {
        return false;
    }
    for (std::size_t index = 0; index < decoded.end_tiles.size(); ++index)
        decoded.end_tiles[index] = rom.bytes[end_object_data.begin + index * 4U + 2U];
    decoded.source =
        provenance("ending-presentation",
                   {fake_source, greeting_source, thanks_source, quest_source, end_object_data},
                   "sml-ending-text-and-objects", 10, 10);
    result = std::move(decoded);
    return true;
}

bool decode_credits(const Rom& rom, std::vector<TextPage>& result, std::string& error) {
    if (!contains(rom, credits_text)) {
        error = "credits text leaves the validated ROM";
        return false;
    }
    std::vector<std::string> lines;
    std::string line;
    bool terminated = false;
    for (std::size_t cursor = credits_text.begin; cursor < credits_text.end; ++cursor) {
        const std::uint8_t tile = rom.bytes[cursor];
        if (tile == 0xFE || tile == 0xFF) {
            if (!line.empty()) {
                lines.push_back(std::move(line));
                line.clear();
            }
            if (tile == 0xFF) {
                terminated = true;
                break;
            }
            continue;
        }
        const std::optional<char> character = font_character(tile);
        if (!character) {
            error = "credits contain an unknown font tile";
            return false;
        }
        line.push_back(*character);
    }
    if (!terminated || lines.size() != 22U) {
        error = "credits have an unexpected line count or terminator";
        return false;
    }
    std::vector<TextPage> pages;
    pages.reserve(lines.size() / 2U);
    for (std::size_t index = 0; index < lines.size(); index += 2U)
        pages.push_back({{std::move(lines[index]), std::move(lines[index + 1U])}});
    result = std::move(pages);
    return true;
}

} // namespace

std::uint8_t font_tile(char character) {
    if (character >= '0' && character <= '9')
        return static_cast<std::uint8_t>(character - '0');
    if (character >= 'a' && character <= 'i')
        return static_cast<std::uint8_t>(0x0A + character - 'a');
    if (character >= 'k' && character <= 'w')
        return static_cast<std::uint8_t>(0x14 + character - 'k');
    if (character == 'y')
        return 0x22;
    if (character == '.')
        return 0x23;
    if (character == ':')
        return 0x25;
    if (character == ',')
        return 0x26;
    if (character == 'z')
        return 0x27;
    if (character == '!')
        return 0x28;
    if (character == '-')
        return 0x29;
    if (character == '*')
        return 0x2B;
    return 0x2C;
}

bool decode_presentation(const Rom& rom, const Level& title, const Level& hangar,
                         PresentationCatalog& result, std::string& error) {
    constexpr std::size_t hud_offset = 0x3F9C;
    constexpr std::size_t hud_size = 40;
    if (hud_offset + hud_size > rom.bytes.size()) {
        error = "gameplay HUD template leaves the ROM";
        return false;
    }

    PresentationCatalog decoded;
    for (std::size_t character = 0; character < decoded.font_tiles.size(); ++character)
        decoded.font_tiles[character] = font_tile(static_cast<char>(character));
    decoded.title_body = column_layout(title, "title-body-layout");
    if (!title_header(rom, decoded.title_header, error))
        return false;
    decoded.gameplay_hud.width = 20;
    decoded.gameplay_hud.height = 2;
    decoded.gameplay_hud.tiles.assign(rom.bytes.begin() + static_cast<std::ptrdiff_t>(hud_offset),
                                      rom.bytes.begin() +
                                          static_cast<std::ptrdiff_t>(hud_offset + hud_size));
    decoded.gameplay_hud.source =
        provenance("gameplay-hud-layout", {hud_offset, hud_offset + hud_size},
                   "sml-direct-tile-layout", hud_size, decoded.gameplay_hud.tiles.size());
    if (!bonus_layout(rom, decoded.bonus, error))
        return false;
    decoded.pause = generated_layout(9, 1, "pause-layout");
    decoded.pause.tiles.assign(rom.bytes.begin() + static_cast<std::ptrdiff_t>(pause_tiles.begin),
                               rom.bytes.begin() + static_cast<std::ptrdiff_t>(pause_tiles.end));
    decoded.pause.source = provenance("pause-layout", pause_tiles, "sml-direct-tile-layout", 9, 9);
    decoded.game_over = generated_layout(20, 1, "game-over-layout");
    decoded.game_over.tiles.resize(20, 0x2C);
    std::copy(rom.bytes.begin() + static_cast<std::ptrdiff_t>(game_over_text.begin),
              rom.bytes.begin() + static_cast<std::ptrdiff_t>(game_over_text.end),
              decoded.game_over.tiles.begin());
    decoded.game_over.source =
        provenance("game-over-layout", game_over_text, "sml-direct-tile-layout", 17, 17);
    decoded.time_up = generated_layout(9, 1, "time-up-layout");
    decoded.time_up.tiles.assign(rom.bytes.begin() +
                                     static_cast<std::ptrdiff_t>(time_up_text.begin),
                                 rom.bytes.begin() + static_cast<std::ptrdiff_t>(time_up_text.end));
    decoded.time_up.source =
        provenance("time-up-layout", time_up_text, "sml-direct-tile-layout", 9, 9);
    decoded.ending_hangar = column_layout(hangar, "ending-hangar-layout");
    if (!decode_bonus_sprites(rom, decoded.bonus_sprites, error) ||
        !decode_ending(rom, decoded.ending, error) ||
        !decode_credits(rom, decoded.credits, error)) {
        return false;
    }
    decoded.source = {
        .id = "presentation-catalog",
        .decoder = "sml-presentation-content",
        .spans = {{hud_offset, hud_offset + hud_size},
                  title_header_code,
                  bonus_code,
                  pause_tiles,
                  game_over_text,
                  time_up_text,
                  credits_text,
                  fake_daisy_text,
                  daisy_greeting_text,
                  daisy_thanks_text,
                  quest_text,
                  end_object_data,
                  bonus_walk_data,
                  bonus_stand_data,
                  bonus_climb_data,
                  bonus_award_data,
                  bonus_ladder_code},
        .expected_count = 12,
        .decoded_count = 12,
        .validated = true,
    };
    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
