#pragma once

#include <cstdint>

namespace sml {

struct Vec2i {
    int x{};
    int y{};

    bool operator==(const Vec2i&) const = default;
};

struct Recti {
    int x{};
    int y{};
    int width{};
    int height{};

    bool contains(Vec2i point) const {
        return point.x >= x && point.y >= y && point.x < x + width && point.y < y + height;
    }
};

struct SpawnId {
    std::uint8_t level{};
    std::uint16_t record{};

    bool operator==(const SpawnId&) const = default;
};

struct EntityId {
    std::uint32_t value{};

    bool operator==(const EntityId&) const = default;
};

constexpr EntityId entity_id(SpawnId spawn) {
    return {1U + (static_cast<std::uint32_t>(spawn.level) << 16U) + spawn.record};
}

} // namespace sml
