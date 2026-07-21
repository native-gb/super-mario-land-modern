#pragma once

#include "game/player.hpp"

#include <array>
#include <cstdint>

namespace sml::player_detail {

inline constexpr std::array<std::uint8_t, 27> jump_distances{{
    4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0, 127,
}};
inline constexpr std::array<int, 6> movement_distances{{0, 1, 1, 1, 1, 2}};
inline constexpr std::uint8_t jump_apex_marker = 127;
inline constexpr std::uint8_t completed_jump_curve = 255;
inline constexpr std::uint8_t early_release_curve = 15;
inline constexpr std::uint8_t jump_momentum = 48;
inline constexpr std::uint8_t crouch_braking_momentum = 32;
inline constexpr std::uint8_t smooth_fall_terminal = 255;

void record_coin(PlayerContacts& contacts, const World& world, Vec2i point);
void advance_vertical(Player& player, const Enhancements& enhancements);
void update_actions(Player& player, const StepInput& input, const Enhancements& enhancements);
void update_horizontal(Player& player, const World& world, const StepInput& input,
                       const Enhancements& enhancements);
void check_head(Player& player, const World& world, bool collision_owned, PlayerContacts& contacts);
void settle_floor(Player& player, const World& world, const Enhancements& enhancements,
                  PlayerContacts& contacts);

} // namespace sml::player_detail
