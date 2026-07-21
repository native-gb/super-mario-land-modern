#pragma once

#include "content/audio.hpp"
#include "content/levels.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace sml::content::audio_detail {

inline constexpr std::uint8_t bank = 3;
inline constexpr std::uint16_t song_table = 0x663C;
inline constexpr std::uint16_t stereo_table = 0x6B2F;
inline constexpr std::uint16_t first_wave = 0x6F1B;
inline constexpr std::array<std::uint16_t, 11> square_data{{
    0x6787,
    0x678C,
    0x6833,
    0x6875,
    0x6809,
    0x68B1,
    0x68A0,
    0x68F8,
    0x6776,
    0x6769,
    0x6863,
}};
inline constexpr std::array<std::uint16_t, 4> noise_data{{
    0x6953,
    0x699F,
    0x6966,
    0x6993,
}};

bool offset(std::uint16_t address, std::size_t& result, std::string& error);
bool byte(const Rom& rom, std::uint16_t address, std::uint8_t& result, std::string& error);
bool word(const Rom& rom, std::uint16_t address, std::uint16_t& result, std::string& error);
bool decode_song(const Rom& rom, std::size_t index, Song& result, std::string& error);

template <std::size_t Size>
bool copy_bytes(const Rom& rom, std::uint16_t address, std::array<std::uint8_t, Size>& out,
                std::string& error) {
    for (std::size_t index = 0; index < out.size(); ++index) {
        if (!byte(rom, static_cast<std::uint16_t>(address + index), out[index], error))
            return false;
    }
    return true;
}

bool decode_effects(const Rom& rom, AudioCatalog& decoded, std::string& error);

} // namespace sml::content::audio_detail
