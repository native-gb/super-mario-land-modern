#include "content/presentation_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace sml::content {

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
    decoded.title_body = presentation_detail::column_layout(title, "title-body-layout");
    if (!presentation_detail::title_header(rom, decoded.title_header, error))
        return false;
    decoded.gameplay_hud.width = 20;
    decoded.gameplay_hud.height = 2;
    decoded.gameplay_hud.tiles.assign(rom.bytes.begin() + static_cast<std::ptrdiff_t>(hud_offset),
                                      rom.bytes.begin() +
                                          static_cast<std::ptrdiff_t>(hud_offset + hud_size));
    decoded.gameplay_hud.source =
        provenance("gameplay-hud-layout", {hud_offset, hud_offset + hud_size},
                   "sml-direct-tile-layout", hud_size, decoded.gameplay_hud.tiles.size());
    if (!presentation_detail::bonus_layout(rom, decoded.bonus, error))
        return false;
    decoded.pause = presentation_detail::generated_layout(9, 1, "pause-layout");
    decoded.pause.tiles.assign(
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::pause_tiles.begin),
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::pause_tiles.end));
    decoded.pause.source = provenance("pause-layout", presentation_detail::pause_tiles,
                                      "sml-direct-tile-layout", 9, 9);
    decoded.game_over = presentation_detail::generated_layout(20, 1, "game-over-layout");
    decoded.game_over.tiles.resize(20, 0x2C);
    std::copy(
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::game_over_text.begin),
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::game_over_text.end),
        decoded.game_over.tiles.begin());
    decoded.game_over.source = provenance("game-over-layout", presentation_detail::game_over_text,
                                          "sml-direct-tile-layout", 17, 17);
    decoded.time_up = presentation_detail::generated_layout(9, 1, "time-up-layout");
    decoded.time_up.tiles.assign(
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::time_up_text.begin),
        rom.bytes.begin() + static_cast<std::ptrdiff_t>(presentation_detail::time_up_text.end));
    decoded.time_up.source = provenance("time-up-layout", presentation_detail::time_up_text,
                                        "sml-direct-tile-layout", 9, 9);
    decoded.ending_hangar = presentation_detail::column_layout(hangar, "ending-hangar-layout");
    if (!presentation_detail::decode_bonus_sprites(rom, decoded.bonus_sprites, error) ||
        !presentation_detail::decode_ending(rom, decoded.ending, error) ||
        !presentation_detail::decode_credits(rom, decoded.credits, error)) {
        return false;
    }
    decoded.source = {
        .id = "presentation-catalog",
        .decoder = "sml-presentation-content",
        .spans = {{hud_offset, hud_offset + hud_size},
                  presentation_detail::title_header_code,
                  presentation_detail::bonus_code,
                  presentation_detail::pause_tiles,
                  presentation_detail::game_over_text,
                  presentation_detail::time_up_text,
                  presentation_detail::credits_text,
                  presentation_detail::fake_daisy_text,
                  presentation_detail::daisy_greeting_text,
                  presentation_detail::daisy_thanks_text,
                  presentation_detail::quest_text,
                  presentation_detail::end_object_data,
                  presentation_detail::bonus_walk_data,
                  presentation_detail::bonus_stand_data,
                  presentation_detail::bonus_climb_data,
                  presentation_detail::bonus_award_data,
                  presentation_detail::bonus_ladder_code},
        .expected_count = 12,
        .decoded_count = 12,
        .validated = true,
    };
    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
