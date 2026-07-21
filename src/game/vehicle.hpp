#pragma once

#include "game/input.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace sml {

inline constexpr std::size_t vehicle_projectile_capacity = 16;

struct GameState;

enum class VehicleMode : std::uint8_t { none, marine_pop, sky_pop };

struct VehicleProjectile {
    bool active{};
    std::uint8_t status{};
    int screen_x{};
    int y{};
};

struct VehicleState {
    VehicleMode mode{VehicleMode::none};
    std::array<VehicleProjectile, vehicle_projectile_capacity> projectiles{};
    std::uint8_t scroll_phase{};
    std::uint8_t fire_timer{};
    bool final_boss_defeated{};
};

void configure_vehicle(VehicleState& vehicle, std::uint8_t level);
void step_vehicle(GameState& game, const StepInput& input);

} // namespace sml
