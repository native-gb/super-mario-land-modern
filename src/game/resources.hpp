#pragma once

#include "game/types.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace sml {

inline constexpr int tile_size = 8;
inline constexpr int level_rows = 16;
inline constexpr int level_top = 16;
inline constexpr int original_view_width = 160;
inline constexpr int original_view_height = 144;
inline constexpr int original_actor_slots = 9;

enum class ActorCommandType : std::uint8_t {
    speed,
    wait,
    orientation,
    spawn_actor,
    flags,
    transform,
    fractional_timer,
    random_shot,
    halt_until_close,
    explode_all,
    sprite,
    noise_sound,
    pulse_sound,
    reset_until_close,
    screen_position,
    music,
    unknown,
    end,
};

struct ActorCommand {
    ActorCommandType type{ActorCommandType::end};
    std::uint8_t value{};
    std::uint8_t script_offset{};
};

struct ActorResource {
    std::uint8_t id{};
    std::uint8_t flags{};
    std::uint8_t dimensions{};
    std::uint8_t health{};
    std::array<std::uint8_t, 5> hit_replacements{};
    std::uint8_t preview_sprite{};
    std::vector<ActorCommand> commands;
};

struct AuthoredColumn {
    std::array<std::uint8_t, level_rows> tiles{};
};

struct AuthoredSpawn {
    SpawnId id;
    std::uint8_t actor{};
    std::uint8_t progress{};
    Vec2i position;
    bool expert_only{};
};

struct AuthoredBlock {
    std::size_t column{};
    std::size_t row{};
    std::uint8_t tile{};
    std::uint8_t content{};
};

struct PipeRoute {
    std::size_t column{};
    std::size_t row{};
    std::uint8_t room{};
    int exit_camera_x{};
    Vec2i exit_player;
};

enum class GoalKind : std::uint8_t { level_boundary, boss_switch };

struct AuthoredGoal {
    GoalKind kind{GoalKind::level_boundary};
    Vec2i position;
    std::uint8_t tile{};
};

struct RoomResource {
    std::uint8_t id{};
    std::vector<AuthoredColumn> columns;
    std::vector<AuthoredBlock> blocks;
};

struct LevelResource {
    std::uint8_t index{};
    std::uint8_t world{};
    std::vector<AuthoredColumn> columns;
    std::vector<AuthoredSpawn> spawns;
    std::vector<AuthoredBlock> blocks;
    std::vector<PipeRoute> pipes;
    std::vector<RoomResource> rooms;
    std::vector<AuthoredGoal> goals;
    std::array<int, 6> checkpoints{{0, 640, 1280, 1920, 2560, 3200}};
};

struct DemoInputResource {
    std::uint8_t held_buttons{};
    std::uint8_t duration{};
};

struct DemoResource {
    std::uint8_t level{};
    std::vector<DemoInputResource> inputs;
};

struct GameResources {
    std::vector<LevelResource> levels;
    std::vector<ActorResource> actors;
    std::vector<DemoResource> demos;
    std::array<std::array<std::uint8_t, 4>, 4> bonus_prize_rotations{};
};

} // namespace sml
