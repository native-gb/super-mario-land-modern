#include "content/audio_internal.hpp"

#include <utility>

namespace sml::content::audio_detail {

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

} // namespace sml::content::audio_detail
