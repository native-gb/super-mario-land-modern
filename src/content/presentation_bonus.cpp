#include "content/presentation_internal.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace sml::content::presentation_detail {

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

} // namespace sml::content::presentation_detail
