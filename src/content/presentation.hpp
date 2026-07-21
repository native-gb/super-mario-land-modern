#pragma once

#include "content/levels.hpp"
#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

struct TileLayout {
    std::size_t width{};
    std::size_t height{};
    std::vector<std::uint8_t> tiles;
    Provenance source;

    std::uint8_t at(std::size_t column, std::size_t row) const {
        return column < width && row < height ? tiles[row * width + column] : 0x2C;
    }
};

struct TextPage {
    std::vector<std::string> lines;
};

struct BonusPresentation {
    std::array<std::array<std::uint8_t, 4>, 4> walk_tiles{};
    std::array<std::uint8_t, 4> stand_tiles{};
    std::array<std::uint8_t, 4> climb_tiles{};
    std::array<std::uint8_t, 4> award_tiles{};
    std::array<std::uint8_t, 4> ladder_tiles{};
    std::array<std::array<std::uint8_t, 4>, 4> prize_rotations{};
    Provenance source;
};

struct EndingPresentation {
    TextPage fake_daisy_message;
    TextPage daisy_greeting;
    TextPage daisy_thanks;
    TextPage quest_message;
    std::array<std::uint8_t, 6> end_tiles{};
    Provenance source;
};

struct PresentationCatalog {
    std::array<std::uint8_t, 128> font_tiles{};
    std::array<std::uint8_t, 3> dmg_palettes{{0xE4, 0xE4, 0x54}};
    TileLayout title_body;
    TileLayout title_header;
    TileLayout gameplay_hud;
    TileLayout bonus;
    TileLayout pause;
    TileLayout game_over;
    TileLayout time_up;
    TileLayout ending_hangar;
    BonusPresentation bonus_sprites;
    EndingPresentation ending;
    std::vector<TextPage> credits;
    Provenance source;
};

std::uint8_t font_tile(char character);
bool decode_presentation(const Rom& rom, const Level& title, const Level& hangar,
                         PresentationCatalog& result, std::string& error);

} // namespace sml::content
