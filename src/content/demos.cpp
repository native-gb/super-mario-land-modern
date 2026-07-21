#include "content/demos.hpp"

#include "content/levels.hpp"

#include <array>
#include <utility>

namespace sml::content {
namespace {

constexpr std::uint8_t demo_bank = 3;
constexpr std::array<std::uint8_t, 3> demo_levels{{0, 1, 8}};
constexpr std::array<std::uint16_t, 3> demo_addresses{{0x6550, 0x6418, 0x649A}};

std::uint8_t native_buttons(std::uint8_t encoded) {
    constexpr std::array<Button, 8> encoded_order{{
        Button::a,
        Button::b,
        Button::select,
        Button::start,
        Button::right,
        Button::left,
        Button::up,
        Button::down,
    }};
    std::uint8_t result = 0;
    for (std::size_t bit = 0; bit < encoded_order.size(); ++bit) {
        if ((encoded & (1U << bit)) != 0)
            result = static_cast<std::uint8_t>(result | button_mask(encoded_order[bit]));
    }
    return result;
}

bool decode_demo(const Rom& rom, std::size_t index, Demo& result, std::string& error) {
    std::size_t cursor = 0;
    if (!banked_rom_offset(demo_bank, demo_addresses[index], cursor)) {
        error = "demo stream contains an invalid bank-3 address";
        return false;
    }
    const std::size_t begin = cursor;
    Demo decoded;
    decoded.level = demo_levels[index];

    // Each recording is a run-length stream of original joypad bits followed
    // by a duration. The terminator occupies the next button byte alone.
    for (std::size_t run = 0; run < 1024U; ++run) {
        if (cursor >= rom.bytes.size()) {
            error = "demo input stream leaves the ROM";
            return false;
        }
        const std::size_t run_begin = cursor;
        const std::uint8_t buttons = rom.bytes[cursor++];
        if (buttons == 0xFF) {
            decoded.source =
                provenance("demo-" + std::to_string(index), {begin, cursor}, "sml-demo-rle",
                           decoded.inputs.size(), decoded.inputs.size());
            result = std::move(decoded);
            return true;
        }
        if (cursor >= rom.bytes.size()) {
            error = "demo input run is missing its duration";
            return false;
        }
        decoded.inputs.push_back({
            .held_buttons = native_buttons(buttons),
            .duration = rom.bytes[cursor++],
            .source = {run_begin, cursor},
        });
    }
    error = "demo input stream has no terminator within 1024 runs";
    return false;
}

} // namespace

bool decode_demos(const Rom& rom, DemoCatalog& result, std::string& error) {
    DemoCatalog decoded;
    for (std::size_t index = 0; index < decoded.size(); ++index) {
        if (!decode_demo(rom, index, decoded[index], error))
            return false;
    }
    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
