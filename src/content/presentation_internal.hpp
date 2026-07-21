#pragma once

#include "content/presentation.hpp"

#include <optional>
#include <string_view>

namespace sml::content::presentation_detail {

inline constexpr RomSpan title_header_code{0x039C, 0x03C0};
inline constexpr RomSpan bonus_code{0x3DD7, 0x3E83};
inline constexpr RomSpan pause_tiles{0x079A, 0x07A3};
inline constexpr RomSpan game_over_text{0x1CD7, 0x1CE8};
inline constexpr RomSpan time_up_text{0x1D14, 0x1D1D};
inline constexpr RomSpan credits_text{0x1557, 0x161B};
inline constexpr RomSpan fake_daisy_text{0x0FE1, 0x0FFD};
inline constexpr RomSpan daisy_greeting_text{0x1183, 0x1194};
inline constexpr RomSpan daisy_thanks_text{0x11BF, 0x11D0};
inline constexpr RomSpan quest_text{0x123F, 0x1254};
inline constexpr RomSpan end_object_data{0x14C4, 0x14DC};
inline constexpr RomSpan bonus_walk_data{0x9C9D, 0x9CDD};
inline constexpr RomSpan bonus_stand_data{0xCD27, 0xCD2B};
inline constexpr RomSpan bonus_climb_data{0xCD43, 0xCD47};
inline constexpr RomSpan bonus_award_data{0xCD7F, 0xCD83};
inline constexpr RomSpan bonus_ladder_code{0x9B37, 0x9B43};

inline bool contains(const Rom& rom, RomSpan span) {
    return span.begin <= span.end && span.end <= rom.bytes.size();
}

TileLayout column_layout(const Level& level, std::string_view id);
TileLayout generated_layout(std::size_t width, std::size_t height, std::string_view id);
std::optional<char> font_character(std::uint8_t tile);
bool decode_message(const Rom& rom, RomSpan bounds, TextPage& page, RomSpan& source,
                    std::string& error);
bool title_header(const Rom& rom, TileLayout& result, std::string& error);
bool bonus_layout(const Rom& rom, TileLayout& result, std::string& error);
bool decode_bonus_sprites(const Rom& rom, BonusPresentation& result, std::string& error);
bool decode_ending(const Rom& rom, EndingPresentation& result, std::string& error);
bool decode_credits(const Rom& rom, std::vector<TextPage>& result, std::string& error);

} // namespace sml::content::presentation_detail
