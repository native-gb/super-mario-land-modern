#include "content/graphics.hpp"

#include <utility>

namespace sml::content {
namespace {

bool pointer(const Rom& rom, std::size_t offset, std::uint16_t& result, std::string& error) {
    if (offset + 1U >= rom.bytes.size()) {
        error = "metasprite pointer leaves the validated ROM";
        return false;
    }
    result = static_cast<std::uint16_t>(rom.bytes[offset] |
                                        (static_cast<std::uint16_t>(rom.bytes[offset + 1U]) << 8U));
    return true;
}

bool bank_three_offset(std::uint16_t address, std::size_t& result, std::string& error) {
    if (address < 0x4000U || address >= 0x8000U) {
        error = "metasprite address leaves ROM bank 3";
        return false;
    }
    result = 0xC000U + static_cast<std::size_t>(address - 0x4000U);
    return true;
}

std::uint8_t add_coordinate(std::uint8_t origin, std::uint8_t coordinate) {
    constexpr unsigned int anchor = 64;
    const unsigned int first = static_cast<unsigned int>(origin) + anchor;
    return static_cast<std::uint8_t>(first + coordinate + (first > 0xFFU ? 1U : 0U));
}

std::uint8_t subtract_coordinate(std::uint8_t origin, std::uint8_t coordinate) {
    constexpr int anchor = 64;
    int value = anchor - static_cast<int>(origin);
    int borrow = value < 0 ? 1 : 0;
    value &= 0xFF;
    value -= static_cast<int>(coordinate) + borrow;
    borrow = value < 0 ? 1 : 0;
    value &= 0xFF;
    value -= 8 + borrow;
    return static_cast<std::uint8_t>(value);
}

bool decode_player(const Rom& rom, std::uint8_t id, bool facing_left, Metasprite& result,
                   std::string& error) {
    constexpr std::size_t animation_table = 0xCC37;
    constexpr int anchor = 64;
    const std::size_t table_entry = animation_table + static_cast<std::size_t>(id) * 2U;
    std::uint16_t descriptor_address = 0;
    if (!pointer(rom, table_entry, descriptor_address, error))
        return false;
    std::size_t descriptor = 0;
    if (!bank_three_offset(descriptor_address, descriptor, error) ||
        descriptor + 3U >= rom.bytes.size()) {
        error = "player metasprite descriptor leaves the validated ROM";
        return false;
    }

    std::uint16_t part_list_address = 0;
    if (!pointer(rom, descriptor, part_list_address, error))
        return false;
    std::size_t part_list = 0;
    if (!bank_three_offset(part_list_address, part_list, error))
        return false;
    std::uint16_t coordinate_address = 0;
    if (!pointer(rom, part_list, coordinate_address, error))
        return false;
    std::size_t coordinates = 0;
    if (!bank_three_offset(coordinate_address, coordinates, error))
        return false;
    const std::size_t coordinate_begin = coordinates;

    // Player descriptors combine one command stream with a separate coordinate
    // stream. Reproduce its carry/borrow positioning once during extraction so
    // presentation consumes ordinary signed offsets.
    const std::uint8_t origin_y = rom.bytes[descriptor + 2U];
    const std::uint8_t origin_x = rom.bytes[descriptor + 3U];
    Metasprite decoded;
    decoded.id = id;
    std::uint8_t attributes = facing_left ? 0x20U : 0U;
    std::size_t cursor = part_list + 2U;
    for (std::size_t command_count = 0; command_count < 64U; ++command_count) {
        if (cursor >= rom.bytes.size()) {
            error = "player metasprite command leaves the validated ROM";
            return false;
        }
        const std::uint8_t command = rom.bytes[cursor++];
        if (command == 0xFF) {
            decoded.source = {
                .id = "player-sprite-" + std::to_string(id) + (facing_left ? "-left" : "-right"),
                .decoder = "sml-player-metasprite",
                .spans = {{table_entry, table_entry + 2U},
                          {descriptor, descriptor + 4U},
                          {part_list, cursor},
                          {coordinate_begin, coordinates}},
                .expected_count = decoded.parts.size(),
                .decoded_count = decoded.parts.size(),
                .validated = true,
            };
            result = std::move(decoded);
            return true;
        }
        if (command == 0xFD) {
            attributes ^= 0x10U;
            continue;
        }
        if (command == 0xFE) {
            coordinates += 2U;
            continue;
        }
        if (coordinates + 1U >= rom.bytes.size()) {
            error = "player metasprite coordinates leave the validated ROM";
            return false;
        }
        const std::uint8_t coordinate_y = rom.bytes[coordinates++];
        const std::uint8_t coordinate_x = rom.bytes[coordinates++];
        const std::uint8_t oam_y = (attributes & 0x40U) != 0
                                       ? subtract_coordinate(origin_y, coordinate_y)
                                       : add_coordinate(origin_y, coordinate_y);
        const std::uint8_t oam_x = (attributes & 0x20U) != 0
                                       ? subtract_coordinate(origin_x, coordinate_x)
                                       : add_coordinate(origin_x, coordinate_x);
        decoded.parts.push_back({
            .tile = command,
            .x = static_cast<int>(oam_x) - 8 - (anchor - 16),
            .y = static_cast<int>(oam_y) - 16 - (anchor - 22),
            .flip_x = (attributes & 0x20U) != 0,
            .flip_y = (attributes & 0x40U) != 0,
            .behind_background = (attributes & 0x80U) != 0,
        });
    }
    error = "player metasprite has no terminator within 64 commands";
    return false;
}

bool decode_enemy(const Rom& rom, std::uint8_t id, bool facing_right, Metasprite& result,
                  std::string& error) {
    constexpr std::size_t right_table = 0x2FE2;
    constexpr std::size_t left_table = 0x30B4;
    const std::size_t pointer_entry =
        (facing_right ? right_table : left_table) + static_cast<std::size_t>(id) * 2U;
    std::uint16_t stream_address = 0;
    if (!pointer(rom, pointer_entry, stream_address, error))
        return false;
    std::size_t cursor = stream_address;
    const std::size_t stream_begin = cursor;

    // Enemy metasprites encode cursor movement and attributes inline. Convert
    // the stream into independent parts so actor state never interprets render
    // bytecode.
    Metasprite decoded;
    decoded.id = id;
    int x = 0;
    int y = 0;
    std::uint8_t attributes = 0;
    for (std::size_t byte_count = 0; byte_count < 128U; ++byte_count) {
        if (cursor >= rom.bytes.size() || cursor >= 0x4000U) {
            error = "enemy metasprite leaves ROM bank 0";
            return false;
        }
        const std::uint8_t value = rom.bytes[cursor++];
        if (value == 0xFF) {
            decoded.source = provenance(
                "enemy-sprite-" + std::to_string(id) + (facing_right ? "-right" : "-left"),
                {{pointer_entry, pointer_entry + 2U}, {stream_begin, cursor}},
                "sml-enemy-metasprite", decoded.parts.size(), decoded.parts.size());
            result = std::move(decoded);
            return true;
        }
        if ((value & 0x80U) != 0) {
            decoded.parts.push_back({
                .tile = value,
                .x = x,
                .y = y,
                .flip_x = (attributes & 0x20U) != 0,
                .flip_y = (attributes & 0x40U) != 0,
                .behind_background = (attributes & 0x80U) != 0,
            });
            continue;
        }

        attributes = static_cast<std::uint8_t>((value << 1U) | (value >> 7U));
        attributes = static_cast<std::uint8_t>(attributes & ~0x10U);
        if ((value & 0x08U) != 0)
            y -= 8;
        if ((value & 0x04U) != 0)
            y += 8;
        if ((value & 0x02U) != 0)
            x -= 8;
        if ((value & 0x01U) != 0)
            x += 8;
    }
    error = "enemy metasprite has no terminator within 128 bytes";
    return false;
}

} // namespace

bool decode_metasprites(const Rom& rom, GraphicsCatalog& result, std::string& error) {
    // Decode the complete enemy rendering table for both orientations.
    for (std::size_t id = 0; id < result.enemy_sprites.size(); ++id) {
        DirectedMetasprite directed;
        directed.id = static_cast<std::uint8_t>(id);
        if (!decode_enemy(rom, directed.id, false, directed.left, error) ||
            !decode_enemy(rom, directed.id, true, directed.right, error)) {
            return false;
        }
        result.enemy_sprites[id] = std::move(directed);
    }

    // Original gameplay uses player animation IDs $00-$18. Ending states use
    // the same bank-three descriptor table at $20-$2A for Daisy, the ship,
    // exhaust, and clouds; $19-$1F are not reachable player animations.
    for (unsigned int id = 0; id <= 0x2AU; ++id) {
        if (id > 0x18U && id < 0x20U)
            continue;
        DirectedMetasprite directed;
        directed.id = static_cast<std::uint8_t>(id);
        if (!decode_player(rom, directed.id, true, directed.left, error) ||
            !decode_player(rom, directed.id, false, directed.right, error)) {
            return false;
        }
        result.player_sprites.push_back(std::move(directed));
    }
    return true;
}

} // namespace sml::content
