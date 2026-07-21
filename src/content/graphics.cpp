#include "content/graphics.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace sml::content {
namespace {

constexpr std::size_t bytes_per_tile = 16;
constexpr std::size_t vram_start = 0x8000;
constexpr std::size_t vram_size = 0x2000;
constexpr std::size_t animated_background_rows = 0x3FC4;
constexpr std::array<bool, 12> animated_levels{{
    false,
    false,
    true,
    true,
    true,
    false,
    false,
    true,
    true,
    false,
    true,
    false,
}};
constexpr std::array<std::uint8_t, 4> world_banks{{2, 1, 3, 1}};
constexpr std::array<RomSpan, 4> enemy_regions{{
    {0x8A32, 0x8E02},
    {0x4032, 0x4402},
    {0xC032, 0xC402},
    {0x47F2, 0x4BC2},
}};
constexpr std::array<RomSpan, 4> background_regions{{
    {0x9342, 0x9732},
    {0x4402, 0x47F2},
    {0xC402, 0xC7F2},
    {0x4BC2, 0x4FB2},
}};

struct VramImage {
    std::array<std::uint8_t, vram_size> bytes{};
    std::array<std::size_t, vram_size> sources{};
    std::vector<RomSpan> copied_spans;

    VramImage() {
        sources.fill(unknown_rom_offset);
    }
};

bool copy_to_vram(const Rom& rom, VramImage& vram, RomSpan source, std::size_t destination_address,
                  std::string& error) {
    if (source.begin > source.end || source.end > rom.bytes.size() ||
        destination_address < vram_start ||
        destination_address + source.size() > vram_start + vram_size) {
        error = "graphics copy leaves the validated ROM or tile VRAM";
        return false;
    }

    const std::size_t destination = destination_address - vram_start;
    for (std::size_t index = 0; index < source.size(); ++index) {
        vram.bytes[destination + index] = rom.bytes[source.begin + index];
        vram.sources[destination + index] = source.begin + index;
    }
    vram.copied_spans.push_back(source);
    return true;
}

bool decode_vram(const VramImage& vram, bool signed_ids, std::string_view id, TileSet& result,
                 std::string& error) {
    TileSet decoded;
    decoded.signed_ids = signed_ids;
    for (std::size_t tile_id = 0; tile_id < decoded.tiles.size(); ++tile_id) {
        const std::size_t address =
            signed_ids ? (tile_id < 128U ? 0x9000U + tile_id * bytes_per_tile
                                         : 0x8800U + (tile_id - 128U) * bytes_per_tile)
                       : 0x8000U + tile_id * bytes_per_tile;
        const std::size_t offset = address - vram_start;
        Tile tile;
        tile.rom_offset = vram.sources[offset];
        if (!decode_tile(std::span<const std::uint8_t>(vram.bytes).subspan(offset, bytes_per_tile),
                         tile, error)) {
            return false;
        }
        decoded.tiles[tile_id] = tile;
    }
    decoded.source = {
        .id = std::string(id),
        .decoder = "gameboy-vram-2bpp",
        .spans = vram.copied_spans,
        .expected_count = 256,
        .decoded_count = decoded.tiles.size(),
        .validated = true,
    };
    result = std::move(decoded);
    return true;
}

bool decode_region(const Rom& rom, RomSpan source, std::vector<Tile>& result, std::string& error) {
    if (source.begin > source.end || source.end > rom.bytes.size() ||
        source.size() % bytes_per_tile != 0) {
        error = "2bpp graphics region has invalid bounds or size";
        return false;
    }
    std::vector<Tile> decoded;
    decoded.reserve(source.size() / bytes_per_tile);
    for (std::size_t offset = source.begin; offset < source.end; offset += bytes_per_tile) {
        Tile tile;
        tile.rom_offset = offset;
        if (!decode_tile(rom.range(offset, offset + bytes_per_tile), tile, error))
            return false;
        decoded.push_back(tile);
    }
    result = std::move(decoded);
    return true;
}

bool overlay(std::vector<Tile> source, std::size_t first, std::size_t expected, TileSet& target,
             std::string& error) {
    if (source.size() != expected || first + source.size() > target.tiles.size()) {
        error = "world graphics overlay has an unexpected tile count";
        return false;
    }
    for (std::size_t index = 0; index < source.size(); ++index)
        target.tiles[first + index] = std::move(source[index]);
    return true;
}

bool decode_base_world(const Rom& rom, bool sprites, TileSet& result, std::string& error) {
    VramImage vram;
    if (!copy_to_vram(rom, vram, {0x8032, 0x9032}, 0x8000, error))
        return false;
    if (!sprites && !copy_to_vram(rom, vram, {0x9032, 0x9832}, 0x9000, error))
        return false;
    return decode_vram(vram, !sprites,
                       sprites ? "world-base-sprite-tiles" : "world-base-background-tiles", result,
                       error);
}

bool decode_animated_tile(const Rom& rom, std::uint8_t world, const Tile& base, Tile& result,
                          std::string& error) {
    const std::size_t source = animated_background_rows + static_cast<std::size_t>(world - 1U) * 8U;
    if (world == 0 || world > 4 || source + 8U > rom.bytes.size()) {
        error = "animated background rows leave the supported world or ROM";
        return false;
    }

    Tile decoded = base;
    decoded.rom_offset = source;
    for (std::size_t y = 0; y < 8U; ++y) {
        const std::uint8_t high = rom.bytes[source + y];
        for (std::size_t x = 0; x < 8U; ++x) {
            const unsigned int shift = static_cast<unsigned int>(7U - x);
            const std::uint8_t high_bit = static_cast<std::uint8_t>((high >> shift) & 1U);
            const std::size_t pixel = y * 8U + x;
            decoded.pixels[pixel] = static_cast<std::uint8_t>(
                (base.pixels[pixel] & 1U) | static_cast<std::uint8_t>(high_bit << 1U));
        }
    }
    result = decoded;
    return true;
}

bool decode_world(const Rom& rom, std::uint8_t world, WorldGraphics& result, std::string& error) {
    const std::size_t index = static_cast<std::size_t>(world - 1U);
    if (world == 0 || index >= world_banks.size()) {
        error = "world graphics require world 1 through 4";
        return false;
    }

    // Every world begins with the common World-1 VRAM image. The selected
    // world's bounded enemy and background regions replace only their authored
    // tile spans, matching the original world-change copies.
    WorldGraphics decoded;
    decoded.world = world;
    if (!decode_base_world(rom, false, decoded.background, error) ||
        !decode_base_world(rom, true, decoded.sprites, error)) {
        return false;
    }
    std::vector<Tile> enemies;
    std::vector<Tile> background;
    if (!decode_region(rom, enemy_regions[index], enemies, error) ||
        !decode_region(rom, background_regions[index], background, error) ||
        !overlay(std::move(enemies), 0xA0, 0x3D, decoded.sprites, error) ||
        !overlay(std::move(background), 0x31, 0x3F, decoded.background, error) ||
        !decode_animated_tile(rom, world, decoded.background.tiles[0x5D],
                              decoded.animated_background, error)) {
        return false;
    }
    decoded.source = {
        .id = "world-" + std::to_string(world) + "-graphics",
        .decoder = "sml-world-vram-overlays",
        .spans = {{0x8032, 0x9832},
                  enemy_regions[index],
                  background_regions[index],
                  {animated_background_rows + index * 8U,
                   animated_background_rows + (index + 1U) * 8U}},
        .expected_count = 2U * 256U + 1U,
        .decoded_count = decoded.background.tiles.size() + decoded.sprites.tiles.size() + 1U,
        .validated = true,
    };
    result = std::move(decoded);
    return true;
}

bool decode_title_tiles(const Rom& rom, TileSet& result, std::string& error) {
    VramImage vram;
    if (!copy_to_vram(rom, vram, {0xB91A, 0xBE1A}, 0x9300, error) ||
        !copy_to_vram(rom, vram, {0xBE1A, 0xBF8A}, 0x8800, error) ||
        !copy_to_vram(rom, vram, {0x8862, 0x8872}, 0x8AC0, error) ||
        !copy_to_vram(rom, vram, {0x9032, 0x92F2}, 0x9000, error)) {
        return false;
    }
    return decode_vram(vram, true, "title-tiles", result, error);
}

} // namespace

bool decode_tile(std::span<const std::uint8_t> bytes, Tile& result, std::string& error) {
    if (bytes.size() != bytes_per_tile) {
        error = "a Game Boy 2bpp tile must contain exactly 16 bytes";
        return false;
    }
    for (std::size_t y = 0; y < 8U; ++y) {
        const std::uint8_t low = bytes[y * 2U];
        const std::uint8_t high = bytes[y * 2U + 1U];
        for (std::size_t x = 0; x < 8U; ++x) {
            const unsigned int shift = static_cast<unsigned int>(7U - x);
            const std::uint8_t low_bit = static_cast<std::uint8_t>((low >> shift) & 1U);
            const std::uint8_t high_bit = static_cast<std::uint8_t>((high >> shift) & 1U);
            result.pixels[y * 8U + x] =
                static_cast<std::uint8_t>(low_bit | static_cast<std::uint8_t>(high_bit << 1U));
        }
    }
    error.clear();
    return true;
}

std::array<std::uint8_t, 16> encode_tile(const Tile& tile) {
    std::array<std::uint8_t, 16> bytes{};
    for (std::size_t y = 0; y < 8U; ++y) {
        for (std::size_t x = 0; x < 8U; ++x) {
            const std::uint8_t pixel = tile.pixels[y * 8U + x];
            const unsigned int shift = static_cast<unsigned int>(7U - x);
            bytes[y * 2U] = static_cast<std::uint8_t>(
                bytes[y * 2U] | static_cast<std::uint8_t>((pixel & 1U) << shift));
            bytes[y * 2U + 1U] = static_cast<std::uint8_t>(
                bytes[y * 2U + 1U] | static_cast<std::uint8_t>(((pixel >> 1U) & 1U) << shift));
        }
    }
    return bytes;
}

bool decode_graphics(const Rom& rom, GraphicsCatalog& result, std::string& error) {
    GraphicsCatalog decoded;
    constexpr std::size_t expert_cursor_offset = 0x8E72;
    decoded.title_expert_cursor.rom_offset = expert_cursor_offset;
    if (!decode_title_tiles(rom, decoded.title, error) ||
        !decode_tile(rom.range(expert_cursor_offset, expert_cursor_offset + bytes_per_tile),
                     decoded.title_expert_cursor, error)) {
        return false;
    }
    decoded.title_expert_cursor_source = provenance(
        "title-expert-cursor", {expert_cursor_offset, expert_cursor_offset + bytes_per_tile},
        "gameboy-2bpp-tile", 1, 1);
    for (std::size_t index = 0; index < decoded.worlds.size(); ++index) {
        if (!decode_world(rom, static_cast<std::uint8_t>(index + 1U), decoded.worlds[index],
                          error)) {
            return false;
        }
    }
    if (!decode_metasprites(rom, decoded, error))
        return false;
    result = std::move(decoded);
    error.clear();
    return true;
}

bool level_has_animated_background(std::uint8_t level) {
    return level < animated_levels.size() && animated_levels[level];
}

} // namespace sml::content
