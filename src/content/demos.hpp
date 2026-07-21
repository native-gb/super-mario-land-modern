#pragma once

#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

enum class Button : std::uint8_t {
    right = 1U << 0U,
    left = 1U << 1U,
    up = 1U << 2U,
    down = 1U << 3U,
    a = 1U << 4U,
    b = 1U << 5U,
    select = 1U << 6U,
    start = 1U << 7U,
};

struct DemoInputRun {
    std::uint8_t held_buttons{};
    std::uint8_t duration{};
    RomSpan source;
};

struct Demo {
    std::uint8_t level{};
    std::vector<DemoInputRun> inputs;
    Provenance source;
};

using DemoCatalog = std::array<Demo, 3>;

constexpr std::uint8_t button_mask(Button button) {
    return static_cast<std::uint8_t>(button);
}

bool decode_demos(const Rom& rom, DemoCatalog& result, std::string& error);

} // namespace sml::content
