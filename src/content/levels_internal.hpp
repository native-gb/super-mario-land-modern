#pragma once

#include "content/levels.hpp"

#include <array>
#include <limits>
#include <string>
#include <string_view>

namespace sml::content::level_detail {

inline constexpr std::uint8_t blank_tile = 0x2C;
inline constexpr int gameplay_top = 16;
inline constexpr std::size_t maximum_screens = 64;
inline constexpr std::array<std::uint8_t, 4> world_banks{{2, 1, 3, 1}};
inline constexpr std::uint8_t metadata_bank = 3;
inline constexpr std::uint16_t warp_pointer_table = 0x651C;
inline constexpr std::uint16_t item_pointer_table = 0x6536;

struct BankReader {
    const Rom& rom;
    std::uint8_t bank{};

    bool byte(std::uint16_t& address, std::uint8_t& result, std::string& error) const {
        std::size_t offset = 0;
        if (!banked_rom_offset(bank, address, offset) || offset >= rom.bytes.size()) {
            error = "content stream reads outside its ROM bank";
            return false;
        }
        if (address == std::numeric_limits<std::uint16_t>::max()) {
            error = "content stream address overflows";
            return false;
        }
        result = rom.bytes[offset];
        ++address;
        return true;
    }

    bool word(std::uint16_t address, std::uint16_t& result, std::string& error) const {
        std::uint8_t low = 0;
        std::uint8_t high = 0;
        if (!byte(address, low, error) || !byte(address, high, error))
            return false;
        result = static_cast<std::uint16_t>(low | (static_cast<std::uint16_t>(high) << 8U));
        return true;
    }
};

inline std::string level_id(std::size_t index, std::string_view suffix) {
    return "level-" + std::to_string(index) + "-" + std::string(suffix);
}

bool decode_terrain(const Rom& rom, std::uint8_t index, std::uint8_t world, std::uint8_t bank,
                    std::uint16_t table_address, Level& result, std::string& error,
                    bool one_screen = false);
bool decode_spawns(const Rom& rom, Level& level, std::string& error);
bool decode_items(const Rom& rom, Level& level, std::string& error);
bool decode_warps(const Rom& rom, Level& level, std::string& error);
bool decode_rooms(Level& level, std::string& error);
void decode_navigation(Level& level);
bool semisolid(std::size_t world, std::uint8_t tile);

} // namespace sml::content::level_detail
