#include "content/audio.hpp"

#include "content/levels.hpp"

#include <array>
#include <utility>

namespace sml::content {
namespace {

constexpr std::uint8_t bank = 3;
constexpr std::uint16_t song_table = 0x663C;
constexpr std::uint16_t stereo_table = 0x6B2F;
constexpr std::uint16_t first_wave = 0x6F1B;
constexpr std::array<std::uint16_t, 11> square_data{{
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
constexpr std::array<std::uint16_t, 4> noise_data{{
    0x6953,
    0x699F,
    0x6966,
    0x6993,
}};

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

bool decode_section(const Rom& rom, std::uint16_t address, MusicSection& result,
                    std::string& error) {
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    std::uint16_t cursor = address;
    MusicSection decoded;
    decoded.address = address;

    for (std::size_t count = 0; count < 2048U; ++count) {
        std::size_t command_begin = 0;
        std::uint8_t value = 0;
        if (!offset(cursor, command_begin, error) || !byte(rom, cursor, value, error))
            return false;
        cursor = static_cast<std::uint16_t>(cursor + 1U);
        if (value == 0) {
            std::size_t end = 0;
            if (!offset(cursor, end, error))
                return false;
            decoded.source = provenance("music-section-" + std::to_string(address), {begin, end},
                                        "sml-music-command-stream", decoded.commands.size(),
                                        decoded.commands.size());
            result = std::move(decoded);
            return true;
        }
        if (value == 0x9D) {
            MusicCommand command;
            command.type = MusicCommandType::instrument;
            for (std::size_t index = 0; index < command.instrument.size(); ++index) {
                if (!byte(rom, cursor, command.instrument[index], error))
                    return false;
                cursor = static_cast<std::uint16_t>(cursor + 1U);
            }
            const std::uint16_t wave_address = static_cast<std::uint16_t>(
                command.instrument[0] | (static_cast<std::uint16_t>(command.instrument[1]) << 8U));
            if (wave_address >= first_wave) {
                const std::uint16_t distance =
                    static_cast<std::uint16_t>(wave_address - first_wave);
                if (distance % 16U == 0 && distance / 16U < 4U)
                    command.wave_index = static_cast<std::uint8_t>(distance / 16U);
            }
            std::size_t command_end = 0;
            if (!offset(cursor, command_end, error))
                return false;
            command.source = {command_begin, command_end};
            decoded.commands.push_back(command);
            continue;
        }
        decoded.commands.push_back({
            .type = (value & 0xF0U) == 0xA0U ? MusicCommandType::duration : MusicCommandType::note,
            .value = value,
            .instrument = {},
            .source = {command_begin, command_begin + 1U},
        });
    }
    error = "music section has no terminator within 2048 commands";
    return false;
}

bool decode_channel(const Rom& rom, std::uint16_t address, std::uint16_t boundary,
                    MusicChannel& result, std::string& error) {
    MusicChannel decoded;
    decoded.list_address = address;
    if (address < 0x4000U) {
        result = decoded;
        return true;
    }
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    std::uint16_t cursor = address;
    for (std::size_t count = 0; count < 256U; ++count) {
        if (cursor >= boundary)
            break;
        std::uint16_t section_address = 0;
        if (!word(rom, cursor, section_address, error))
            return false;
        const std::uint8_t high = static_cast<std::uint8_t>(section_address >> 8U);
        cursor = static_cast<std::uint16_t>(cursor + 2U);
        if (high == 0)
            break;
        if (high == 0xFF) {
            if (!word(rom, cursor, decoded.loop_address, error))
                return false;
            cursor = static_cast<std::uint16_t>(cursor + 2U);
            break;
        }
        MusicSection section;
        if (!decode_section(rom, section_address, section, error))
            return false;
        decoded.sections.push_back(std::move(section));
    }
    std::size_t end = 0;
    if (!offset(cursor, end, error))
        return false;
    decoded.source =
        provenance("music-list-" + std::to_string(address), {begin, end}, "sml-music-section-list",
                   decoded.sections.size(), decoded.sections.size());
    result = std::move(decoded);
    return true;
}

bool decode_song(const Rom& rom, std::size_t index, Song& result, std::string& error) {
    const std::uint16_t pointer_address = static_cast<std::uint16_t>(song_table + index * 2U);
    std::uint16_t header = 0;
    if (!word(rom, pointer_address, header, error))
        return false;
    std::size_t pointer_offset = 0;
    std::size_t header_offset = 0;
    if (!offset(pointer_address, pointer_offset, error) || !offset(header, header_offset, error))
        return false;

    Song decoded;
    decoded.id = static_cast<std::uint8_t>(index + 1U);
    if (!word(rom, static_cast<std::uint16_t>(header + 1U), decoded.note_lengths_address, error)) {
        return false;
    }
    for (std::size_t length = 0; length < decoded.note_lengths.size(); ++length) {
        if (!byte(rom, static_cast<std::uint16_t>(decoded.note_lengths_address + length),
                  decoded.note_lengths[length], error)) {
            return false;
        }
    }
    std::array<std::uint16_t, 4> lists{};
    for (std::size_t channel = 0; channel < lists.size(); ++channel) {
        if (!word(rom, static_cast<std::uint16_t>(header + 3U + channel * 2U), lists[channel],
                  error)) {
            return false;
        }
    }
    std::uint16_t lists_end = 0x8000;
    for (const std::uint16_t list : lists) {
        if (list < 0x4000U)
            continue;
        std::uint16_t first_section = 0;
        if (!word(rom, list, first_section, error))
            return false;
        if (first_section >= 0x4000U && first_section < lists_end)
            lists_end = first_section;
    }
    for (std::size_t channel = 0; channel < decoded.channels.size(); ++channel) {
        const std::uint16_t list = lists[channel];
        // Channel lists may intentionally share a suffix. A later channel's
        // list address is therefore a valid entry in the current list, not an
        // exclusive boundary; command streams begin at lists_end.
        if (!decode_channel(rom, list, lists_end, decoded.channels[channel], error)) {
            error = "song " + std::to_string(index + 1U) + " channel " +
                    std::to_string(channel + 1U) + ": " + error;
            return false;
        }
    }
    for (std::size_t value = 0; value < decoded.stereo.size(); ++value) {
        if (!byte(rom, static_cast<std::uint16_t>(stereo_table + index * 4U + value),
                  decoded.stereo[value], error)) {
            return false;
        }
    }
    std::size_t stereo_offset = 0;
    if (!offset(static_cast<std::uint16_t>(stereo_table + index * 4U), stereo_offset, error)) {
        return false;
    }
    std::size_t lengths_offset = 0;
    if (!offset(decoded.note_lengths_address, lengths_offset, error))
        return false;
    decoded.source = provenance("song-" + std::to_string(index + 1U),
                                {{pointer_offset, pointer_offset + 2U},
                                 {header_offset, header_offset + 11U},
                                 {lengths_offset, lengths_offset + decoded.note_lengths.size()},
                                 {stereo_offset, stereo_offset + 4U}},
                                "sml-song-header", 5, decoded.channels.size() + 1U);
    result = std::move(decoded);
    return true;
}

template <std::size_t Size>
bool copy_bytes(const Rom& rom, std::uint16_t address, std::array<std::uint8_t, Size>& out,
                std::string& error) {
    for (std::size_t index = 0; index < out.size(); ++index) {
        if (!byte(rom, static_cast<std::uint16_t>(address + index), out[index], error))
            return false;
    }
    return true;
}

bool terminated_bytes(const Rom& rom, std::uint16_t address, std::size_t maximum,
                      std::vector<std::uint8_t>& result, RomSpan& source, std::string& error) {
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    for (std::size_t index = 0; index < maximum; ++index) {
        std::uint8_t value = 0;
        if (!byte(rom, static_cast<std::uint16_t>(address + index), value, error))
            return false;
        if (value == 0) {
            source = {begin, begin + index + 1U};
            return true;
        }
        result.push_back(value);
    }
    error = "effect modulation data lacks its terminator";
    return false;
}

bool square_stage(const Rom& rom, std::uint16_t address, std::array<std::uint8_t, 5>& result,
                  std::string& error) {
    return copy_bytes(rom, address, result, error);
}

bool append_span(std::uint16_t address, std::size_t size, Provenance& source, std::string& error) {
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    source.spans.push_back({begin, begin + size});
    return true;
}

} // namespace

bool decode_audio(const Rom& rom, AudioCatalog& result, std::string& error) {
    AudioCatalog decoded;
    for (std::size_t index = 0; index < decoded.songs.size(); ++index) {
        if (!decode_song(rom, index, decoded.songs[index], error))
            return false;
    }
    for (std::size_t index = 0; index < decoded.pitches.size(); ++index) {
        if (!word(rom, static_cast<std::uint16_t>(0x6E74U + index * 2U), decoded.pitches[index],
                  error))
            return false;
    }
    if (!copy_bytes(rom, 0x6E3D, decoded.vibrato, error) ||
        !copy_bytes(rom, 0x6F06, decoded.noise_notes, error))
        return false;
    for (std::size_t index = 0; index < decoded.waves.size(); ++index) {
        if (!copy_bytes(rom, static_cast<std::uint16_t>(first_wave + index * 16U),
                        decoded.waves[index], error))
            return false;
    }
    for (std::size_t index = 0; index < decoded.square_effects.size(); ++index) {
        EffectDefinition effect;
        effect.id = static_cast<std::uint8_t>(index + 1U);
        effect.register_count = 5;
        if (!copy_bytes(rom, square_data[index], effect.registers, error))
            return false;
        std::size_t begin = 0;
        if (!offset(square_data[index], begin, error))
            return false;
        effect.source = provenance("square-effect-" + std::to_string(index + 1U),
                                   {begin, begin + 5U}, "sml-effect-registers", 5, 5);
        decoded.square_effects[index] = effect;
    }
    if (!square_stage(rom, 0x6838, decoded.square_effects[2].stages.emplace_back(), error) ||
        !append_span(0x6838, 5, decoded.square_effects[2].source, error) ||
        !square_stage(rom, 0x680E, decoded.square_effects[4].stages.emplace_back(), error) ||
        !append_span(0x680E, 5, decoded.square_effects[4].source, error)) {
        return false;
    }
    constexpr std::array<std::uint16_t, 5> one_up_stages{{
        0x68FD,
        0x6902,
        0x6907,
        0x690C,
        0x6911,
    }};
    for (const std::uint16_t address : one_up_stages) {
        if (!square_stage(rom, address, decoded.square_effects[7].stages.emplace_back(), error))
            return false;
        if (!append_span(address, 5, decoded.square_effects[7].source, error))
            return false;
    }
    RomSpan injury_source;
    if (!terminated_bytes(rom, 0x68B6, 32, decoded.square_effects[5].modulation, injury_source,
                          error)) {
        return false;
    }
    decoded.square_effects[5].source.spans.push_back(injury_source);
    for (std::size_t index = 0; index < decoded.noise_effects.size(); ++index) {
        EffectDefinition effect;
        effect.id = static_cast<std::uint8_t>(index + 1U);
        effect.register_count = 4;
        for (std::size_t value = 0; value < 4U; ++value) {
            if (!byte(rom, static_cast<std::uint16_t>(noise_data[index] + value),
                      effect.registers[value], error))
                return false;
        }
        std::size_t begin = 0;
        if (!offset(noise_data[index], begin, error))
            return false;
        effect.source = provenance("noise-effect-" + std::to_string(index + 1U),
                                   {begin, begin + 4U}, "sml-effect-registers", 4, 4);
        decoded.noise_effects[index] = effect;
    }
    RomSpan death_source;
    if (!terminated_bytes(rom, 0x696A, 64, decoded.noise_effects[2].modulation, death_source,
                          error)) {
        return false;
    }
    decoded.noise_effects[2].source.spans.push_back(death_source);
    decoded.wave_effect.registers = {0x80, 0x3A, 0x20, 0xB0, 0xC6};
    decoded.wave_effect.wave = decoded.waves[3];
    decoded.wave_effect.duration = 0x1E;
    decoded.wave_effect.source = provenance(
        "boss-cry-wave-effect", {{0xE705, 0xE70A}, {0xEF4B, 0xEF5B}}, "sml-wave-effect", 21, 21);
    decoded.shared_source =
        provenance("audio-shared-tables",
                   {{0xEE3D, 0xEE74}, {0xEE74, 0xEF06}, {0xEF06, 0xEF1B}, {0xEF1B, 0xEF5B}},
                   "sml-audio-tables", 4, 4);
    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
