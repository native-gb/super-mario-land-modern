#pragma once

#include <cstdint>

namespace sml {

enum class BonusPrize : std::uint8_t { none, blank, one_life, two_lives, three_lives, flower };

constexpr std::uint8_t bonus_lives(BonusPrize prize) {
    switch (prize) {
    case BonusPrize::one_life: return 1;
    case BonusPrize::two_lives: return 2;
    case BonusPrize::three_lives: return 3;
    case BonusPrize::none:
    case BonusPrize::blank:
    case BonusPrize::flower: return 0;
    }
    return 0;
}

} // namespace sml
