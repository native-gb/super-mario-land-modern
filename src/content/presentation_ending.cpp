#include "content/presentation_internal.hpp"

#include <optional>
#include <utility>

namespace sml::content::presentation_detail {

std::optional<char> font_character(std::uint8_t tile) {
    if (tile <= 9)
        return static_cast<char>('0' + tile);
    if (tile >= 0x0A && tile <= 0x12)
        return static_cast<char>('a' + tile - 0x0A);
    if (tile >= 0x14 && tile <= 0x20)
        return static_cast<char>('k' + tile - 0x14);
    switch (tile) {
    case 0x22: return 'y';
    case 0x23: return '.';
    case 0x25: return ':';
    case 0x26: return ',';
    case 0x27: return 'z';
    case 0x28: return '!';
    case 0x29: return '-';
    case 0x2B: return '*';
    case 0x2C: return ' ';
    default: return std::nullopt;
    }
}

bool decode_message(const Rom& rom, RomSpan bounds, TextPage& page, RomSpan& source,
                    std::string& error) {
    if (!contains(rom, bounds)) {
        error = "ending message leaves the validated ROM";
        return false;
    }
    page.lines.clear();
    std::string line;
    std::size_t cursor = bounds.begin;
    while (cursor < bounds.end) {
        const std::uint8_t tile = rom.bytes[cursor++];
        if (tile == 0xFF) {
            page.lines.push_back(std::move(line));
            source = {bounds.begin, cursor};
            return true;
        }
        if (tile == 0xFE) {
            page.lines.push_back(std::move(line));
            line.clear();
            if (cursor >= bounds.end) {
                error = "ending message has no line-placement byte";
                return false;
            }
            ++cursor;
            continue;
        }
        const std::optional<char> character = font_character(tile);
        if (!character) {
            error = "ending message contains an unknown font tile";
            return false;
        }
        line.push_back(*character);
    }
    error = "ending message has no terminator";
    return false;
}

bool decode_ending(const Rom& rom, EndingPresentation& result, std::string& error) {
    EndingPresentation decoded;
    RomSpan fake_source;
    RomSpan greeting_source;
    RomSpan thanks_source;
    RomSpan quest_source;
    if (!decode_message(rom, fake_daisy_text, decoded.fake_daisy_message, fake_source, error) ||
        !decode_message(rom, daisy_greeting_text, decoded.daisy_greeting, greeting_source, error) ||
        !decode_message(rom, daisy_thanks_text, decoded.daisy_thanks, thanks_source, error) ||
        !decode_message(rom, quest_text, decoded.quest_message, quest_source, error) ||
        !contains(rom, end_object_data)) {
        return false;
    }
    for (std::size_t index = 0; index < decoded.end_tiles.size(); ++index)
        decoded.end_tiles[index] = rom.bytes[end_object_data.begin + index * 4U + 2U];
    decoded.source =
        provenance("ending-presentation",
                   {fake_source, greeting_source, thanks_source, quest_source, end_object_data},
                   "sml-ending-text-and-objects", 10, 10);
    result = std::move(decoded);
    return true;
}

bool decode_credits(const Rom& rom, std::vector<TextPage>& result, std::string& error) {
    if (!contains(rom, credits_text)) {
        error = "credits text leaves the validated ROM";
        return false;
    }
    std::vector<std::string> lines;
    std::string line;
    bool terminated = false;
    for (std::size_t cursor = credits_text.begin; cursor < credits_text.end; ++cursor) {
        const std::uint8_t tile = rom.bytes[cursor];
        if (tile == 0xFE || tile == 0xFF) {
            if (!line.empty()) {
                lines.push_back(std::move(line));
                line.clear();
            }
            if (tile == 0xFF) {
                terminated = true;
                break;
            }
            continue;
        }
        const std::optional<char> character = font_character(tile);
        if (!character) {
            error = "credits contain an unknown font tile";
            return false;
        }
        line.push_back(*character);
    }
    if (!terminated || lines.size() != 22U) {
        error = "credits have an unexpected line count or terminator";
        return false;
    }
    std::vector<TextPage> pages;
    pages.reserve(lines.size() / 2U);
    for (std::size_t index = 0; index < lines.size(); index += 2U)
        pages.push_back({{std::move(lines[index]), std::move(lines[index + 1U])}});
    result = std::move(pages);
    return true;
}

} // namespace sml::content::presentation_detail
