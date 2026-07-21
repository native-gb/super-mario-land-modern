#pragma once

#include "game/input.hpp"
#include "game/rules.hpp"
#include "game/world.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace sml {

enum class PlayerForm : std::uint8_t { small, super, fire };
enum class PlayerBody : std::uint8_t { small, large };
enum class PlayerPose : std::uint8_t {
    standing,
    walk_one,
    walk_two,
    walk_three,
    jumping,
    skidding,
    crouching,
};
enum class JumpPhase : std::uint8_t { none, rising, falling };
enum class MovementMode : std::uint8_t { stopped = 0, walking = 2, running = 4 };
enum class DirectionState : std::uint8_t { none, reversing, right, left };
enum class PowerTransition : std::uint8_t { none, growing, shrinking, hurt };

struct Player {
    Vec2i position{34, 104};
    Vec2i velocity;
    PlayerForm form{PlayerForm::small};
    PlayerBody body{PlayerBody::small};
    PlayerPose pose{PlayerPose::standing};
    JumpPhase jump{JumpPhase::none};
    MovementMode movement{MovementMode::stopped};
    DirectionState direction{DirectionState::none};
    bool facing_left{};
    bool grounded{true};
    bool crouched{};
    bool visible{true};
    std::uint8_t invulnerability{};
    std::uint16_t invincibility_song_ticks{};
    bool invincibility_song_active{};
    std::uint8_t power_transition_ticks{};
    PowerTransition power_transition{PowerTransition::none};
    std::uint8_t momentum{};
    std::uint8_t movement_phase{};
    std::uint8_t animation_counter{1};
    std::uint8_t jump_curve{};
    std::uint8_t jump_restore{};
    std::uint8_t coyote_ticks{};
    std::uint8_t smooth_fall_curve{};
    bool smooth_fall{};
};

struct TilePosition {
    std::size_t column{};
    std::size_t row{};

    bool operator==(const TilePosition&) const = default;
};

struct PlayerContacts {
    std::optional<TilePosition> head_block;
    std::array<TilePosition, 4> coins{};
    std::size_t coin_count{};
    bool movement_blocked_by_coin{};
};

PlayerContacts step_player(Player& player, const World& world, const StepInput& input,
                           const Enhancements& enhancements, bool head_collision_owned = false);
void advance_player_vertical(Player& player, const Enhancements& enhancements);
void update_player_actions(Player& player, const StepInput& input,
                           const Enhancements& enhancements);
void advance_player_animation(Player& player);
void resolve_player_head(Player& player, const World& world, bool collision_owned,
                         PlayerContacts& contacts);
void move_player_horizontal(Player& player, const World& world, const StepInput& input,
                            const Enhancements& enhancements, PlayerContacts& contacts);
void settle_player_on_floor(Player& player, const World& world, const Enhancements& enhancements,
                            PlayerContacts& contacts);
bool solid_at_pixel(const World& world, Vec2i point, bool pass_semisolids = false);

} // namespace sml
