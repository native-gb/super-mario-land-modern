#pragma once

#include "game/state.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace sml::video {

struct MotionPoint {
    float x{};
    float y{};
};

struct EntityMotion {
    EntityId id;
    EntityLifecycle lifecycle{EntityLifecycle::waiting};
    Vec2i position;
    bool carrying_player{};
};

struct MotionHistory {
    std::uint64_t tick{};
    std::uint8_t level{};
    GamePhase phase{GamePhase::boot};
    WorldLocation location{WorldLocation::overworld};
    Vec2i player;
    float camera_x{};
    float camera_y{};
    float stream_x{};
    std::vector<EntityMotion> entities;
    PowerUp power_up;
    std::array<Superball, 2> superballs{};
    std::array<VehicleProjectile, vehicle_projectile_capacity> vehicle_shots{};
    std::array<ScoreFloaty, 4> score_floaties{};
    std::array<BlockFragment, 4> block_fragments{};
    bool valid{};
};

struct MotionView {
    const MotionHistory* previous{};
    const GameState* current{};
    float alpha{1.0F};
};

void capture_motion(MotionHistory& history, const GameState& game);
MotionView motion_view(const MotionHistory& history, const GameState& game, float alpha);
float camera_x(const MotionView& view);
float camera_y(const MotionView& view);
MotionPoint player_position(const MotionView& view);
MotionPoint entity_position(const MotionView& view, const Entity& entity);
MotionPoint power_up_position(const MotionView& view);
MotionPoint superball_position(const MotionView& view, std::size_t slot);
MotionPoint vehicle_shot_position(const MotionView& view, std::size_t slot);
MotionPoint score_floaty_position(const MotionView& view, std::size_t slot);
MotionPoint block_fragment_position(const MotionView& view, std::size_t slot);

} // namespace sml::video
