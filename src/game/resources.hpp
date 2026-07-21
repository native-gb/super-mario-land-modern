#pragma once

#include "game/actor_kind.hpp"
#include "game/audio_cues.hpp"
#include "game/bonus_prize.hpp"
#include "game/score.hpp"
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

struct ActorFrameId {
    std::uint8_t index{};

    bool operator==(const ActorFrameId&) const = default;
};

enum class VerticalCollision : std::uint8_t { pass, ignore_contact, reverse, restart_script };
enum class HorizontalCollision : std::uint8_t { pass, ignore_contact, reverse, restart_script };

struct ActorBounds {
    int width{8};
    int height{8};
    int movement_height{8};
    int aim_offset{4};
    bool supports_player{};

    bool operator==(const ActorBounds&) const = default;
};

struct ActorMovementRules {
    bool avoids_edges{};
    bool waits_for_ground{};
    HorizontalCollision horizontal_collision{HorizontalCollision::pass};
    VerticalCollision upward_collision{VerticalCollision::pass};
    VerticalCollision downward_collision{VerticalCollision::pass};

    bool operator==(const ActorMovementRules&) const = default;
};

enum class HitResponseKind : std::uint8_t { none, transform, defeat };

struct HitResponse {
    HitResponseKind kind{HitResponseKind::none};
    ActorKind actor{ActorKind::chibibo};

    bool operator==(const HitResponse&) const = default;
};

enum class ActorHit : std::uint8_t { stomp, block, touch, superball, vehicle_or_star };

struct ActorHeading {
    bool aim_vertical{};
    bool aim_horizontal{};
    bool flip_vertical{};
    bool flip_horizontal{};
    bool set_vertical{};
    bool down{};
    bool set_horizontal{};
    bool right{};
};

struct ActorCommand {
    ActorCommandType type{ActorCommandType::end};
    Vec2i speed;
    ActorHeading heading;
    ActorMovementRules movement;
    ActorKind actor{ActorKind::chibibo};
    std::uint8_t phase{};
    std::uint8_t interval{};
    std::uint8_t script_offset{};
    std::uint8_t wait_ticks{};
    bool continue_when_close{};
    int proximity_distance{};
    ActorFrameId frame;
    NoiseCueId noise_cue;
    PulseCueId pulse_cue;
    MusicCueId music_cue;
    int screen_y{};
};

struct ActorResource {
    ActorKind kind{ActorKind::chibibo};
    ActorMovementRules movement;
    ActorBounds bounds;
    int hit_points{};
    ScoreKind reward{ScoreKind::none};
    std::array<HitResponse, 5> hit_responses{};
    ActorFrameId preview_frame;
    std::vector<ActorCommand> commands;
};

struct AuthoredColumn {
    std::array<std::uint8_t, level_rows> tiles{};
};

struct AuthoredSpawn {
    SpawnId id;
    ActorKind actor{ActorKind::chibibo};
    std::uint8_t progress{};
    Vec2i position;
    bool expert_only{};
};

enum class BlockContentKind : std::uint8_t { none, actor, multi_coin, empty };

struct BlockContent {
    BlockContentKind kind{BlockContentKind::none};
    ActorKind actor{ActorKind::chibibo};

    bool operator==(const BlockContent&) const = default;
};

struct AuthoredBlock {
    std::size_t column{};
    std::size_t row{};
    std::uint8_t tile{};
    BlockContent content;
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
    std::array<std::array<BonusPrize, 4>, 4> bonus_prize_rotations{};
};

} // namespace sml
