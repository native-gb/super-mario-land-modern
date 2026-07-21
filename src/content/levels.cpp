#include "content/levels_internal.hpp"

#include <utility>

namespace sml::content {

bool banked_rom_offset(std::uint8_t bank, std::uint16_t address, std::size_t& result) {
    if (bank == 0) {
        if (address >= 0x4000U)
            return false;
        result = address;
        return true;
    }
    if (address < 0x4000U || address >= 0x8000U)
        return false;
    result = static_cast<std::size_t>(bank) * 0x4000U + static_cast<std::size_t>(address - 0x4000U);
    return true;
}

bool decode_campaign(const Rom& rom, Campaign& result, std::string& error) {
    error.clear();
    Campaign decoded;
    for (std::size_t index = 0; index < decoded.size(); ++index) {
        const std::uint8_t bank = level_detail::world_banks[index / 3U];
        const std::uint16_t table_address =
            static_cast<std::uint16_t>(0x4000U + static_cast<unsigned int>(index) * 2U);
        Level level;
        if (!level_detail::decode_terrain(rom, static_cast<std::uint8_t>(index),
                                          static_cast<std::uint8_t>(index / 3U + 1U), bank,
                                          table_address, level, error) ||
            !level_detail::decode_spawns(rom, level, error) ||
            !level_detail::decode_items(rom, level, error) ||
            !level_detail::decode_warps(rom, level, error) ||
            !level_detail::decode_rooms(level, error)) {
            return false;
        }
        level_detail::decode_navigation(level);
        decoded[index] = std::move(level);
    }
    result = std::move(decoded);
    return true;
}

bool decode_title(const Rom& rom, Level& result, std::string& error) {
    return level_detail::decode_terrain(rom, 12, 0, 2, 0x4018, result, error, true);
}

bool decode_hangar(const Rom& rom, Level& result, std::string& error) {
    return level_detail::decode_terrain(rom, 12, 0, 3, 0x4018, result, error);
}

} // namespace sml::content
