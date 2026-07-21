#pragma once

#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

inline constexpr std::size_t unknown_rom_offset = static_cast<std::size_t>(-1);

struct Tile {
    std::array<std::uint8_t, 64> pixels{};
    std::size_t rom_offset{unknown_rom_offset};
};

struct TileSet {
    std::array<Tile, 256> tiles{};
    bool signed_ids{};
    Provenance source;
};

struct WorldGraphics {
    std::uint8_t world{};
    TileSet background;
    TileSet sprites;
    Tile animated_background;
    Provenance source;
};

struct SpritePart {
    std::uint8_t tile{};
    int x{};
    int y{};
    bool flip_x{};
    bool flip_y{};
    bool behind_background{};
};

struct Metasprite {
    std::uint8_t id{};
    std::vector<SpritePart> parts;
    Provenance source;
};

struct DirectedMetasprite {
    std::uint8_t id{};
    Metasprite left;
    Metasprite right;
};

struct GraphicsCatalog {
    TileSet title;
    Tile title_expert_cursor;
    Provenance title_expert_cursor_source;
    std::array<WorldGraphics, 4> worlds;
    std::array<DirectedMetasprite, 0x69> enemy_sprites;
    std::vector<DirectedMetasprite> player_sprites;
};

bool decode_tile(std::span<const std::uint8_t> bytes, Tile& result, std::string& error);
std::array<std::uint8_t, 16> encode_tile(const Tile& tile);
bool decode_graphics(const Rom& rom, GraphicsCatalog& result, std::string& error);
bool decode_metasprites(const Rom& rom, GraphicsCatalog& result, std::string& error);
bool level_has_animated_background(std::uint8_t level);

} // namespace sml::content
