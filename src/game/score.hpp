#pragma once

#include <cstdint>

namespace sml {

// Score identity is independent of the cartridge's display-control byte.
// Rendering and reference adapters perform their own explicit encoding.
enum class ScoreKind : std::uint8_t {
    none,
    points_100,
    points_200,
    points_400,
    points_500,
    points_800,
    points_1000,
    points_2000,
    points_4000,
    points_5000,
    points_8000,
    coin,
};

} // namespace sml
