#include "content/audio_internal.hpp"

#include <utility>

namespace sml::content::audio_detail {

bool offset(std::uint16_t address, std::size_t& result, std::string& error) {
    if (address == 0x8000U) {
        result = supported_rom_size;
        return true;
    }
    if (banked_rom_offset(bank, address, result))
        return true;
    error = "audio address leaves ROM bank 3: " + std::to_string(address);
    return false;
}

bool byte(const Rom& rom, std::uint16_t address, std::uint8_t& result, std::string& error) {
    std::size_t location = 0;
    if (!offset(address, location, error))
        return false;
    if (location >= rom.bytes.size()) {
        error = "audio byte read leaves ROM bank 3: " + std::to_string(address);
        return false;
    }
    result = rom.bytes[location];
    return true;
}

bool word(const Rom& rom, std::uint16_t address, std::uint16_t& result, std::string& error) {
    std::uint8_t low = 0;
    std::uint8_t high = 0;
    if (!byte(rom, address, low, error) ||
        !byte(rom, static_cast<std::uint16_t>(address + 1U), high, error)) {
        return false;
    }
    result = static_cast<std::uint16_t>(low | (static_cast<std::uint16_t>(high) << 8U));
    return true;
}

} // namespace sml::content::audio_detail

namespace sml::content {

bool decode_audio(const Rom& rom, AudioCatalog& result, std::string& error) {
    AudioCatalog decoded;
    for (std::size_t index = 0; index < decoded.songs.size(); ++index) {
        if (!audio_detail::decode_song(rom, index, decoded.songs[index], error))
            return false;
    }
    for (std::size_t index = 0; index < decoded.pitches.size(); ++index) {
        if (!audio_detail::word(rom, static_cast<std::uint16_t>(0x6E74U + index * 2U),
                                decoded.pitches[index], error))
            return false;
    }
    if (!audio_detail::copy_bytes(rom, 0x6E3D, decoded.vibrato, error) ||
        !audio_detail::copy_bytes(rom, 0x6F06, decoded.noise_notes, error))
        return false;
    for (std::size_t index = 0; index < decoded.waves.size(); ++index) {
        if (!audio_detail::copy_bytes(
                rom, static_cast<std::uint16_t>(audio_detail::first_wave + index * 16U),
                decoded.waves[index], error))
            return false;
    }
    if (!audio_detail::decode_effects(rom, decoded, error))
        return false;
    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
