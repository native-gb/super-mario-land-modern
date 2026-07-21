#pragma once

#include "game/entities.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace actor_fixture {

struct PackedCommand {
    sml::ActorCommandType type{sml::ActorCommandType::end};
    std::uint8_t value{};
    std::uint8_t script_offset{};
};

struct PackedActor {
    std::uint8_t id{};
    std::uint8_t flags{};
    std::uint8_t dimensions{};
    std::uint8_t health{};
    std::array<std::uint8_t, 5> hit_replacements{};
    std::vector<PackedCommand> commands;
};

inline sml::VerticalCollision vertical_collision(std::uint8_t bits, std::uint8_t reverse,
                                                 std::uint8_t restart) {
    if (bits == reverse)
        return sml::VerticalCollision::reverse;
    if (bits == restart)
        return sml::VerticalCollision::restart_script;
    return bits == 0 ? sml::VerticalCollision::pass : sml::VerticalCollision::ignore_contact;
}

inline sml::ActorMovementRules movement_rules(std::uint8_t flags) {
    const std::uint8_t horizontal = flags & 0x0CU;
    return {
        .avoids_edges = (flags & 0x01U) != 0,
        .waits_for_ground = (flags & 0x02U) != 0,
        .horizontal_collision = horizontal == 0x0CU   ? sml::HorizontalCollision::restart_script
                                : horizontal == 0x08U ? sml::HorizontalCollision::ignore_contact
                                : horizontal == 0x04U ? sml::HorizontalCollision::reverse
                                                      : sml::HorizontalCollision::pass,
        .upward_collision = vertical_collision(flags & 0xC0U, 0x40U, 0xC0U),
        .downward_collision = vertical_collision(flags & 0x30U, 0x10U, 0x30U),
    };
}

inline sml::ActorBounds bounds(std::uint8_t dimensions) {
    return {
        .width = std::max(8, static_cast<int>((dimensions & 0x70U) >> 1U)),
        .height = std::max(8, static_cast<int>(dimensions & 0x0FU) * 8),
        .movement_height = std::max(8, static_cast<int>(dimensions & 0x07U) * 8),
        .supports_player = (dimensions & 0x80U) != 0,
    };
}

inline sml::ScoreKind reward(std::uint8_t health) {
    constexpr std::array rewards{
        sml::ScoreKind::points_100,
        sml::ScoreKind::points_400,
        sml::ScoreKind::points_800,
        sml::ScoreKind::points_5000,
    };
    return rewards[(health >> 6U) & 3U];
}

inline sml::HitResponse hit_response(std::uint8_t actor) {
    if (actor == 0)
        return {};
    if (actor == sml::invalid_actor_id)
        return {.kind = sml::HitResponseKind::defeat};
    return {.kind = sml::HitResponseKind::transform, .actor = sml::actor_kind(actor)};
}

inline sml::ActorHeading heading(std::uint8_t value) {
    return {
        .aim_vertical = (value & 0x80U) != 0,
        .aim_horizontal = (value & 0x40U) != 0,
        .flip_vertical = (value & 0x08U) != 0,
        .flip_horizontal = (value & 0x04U) != 0,
        .set_vertical = (value & 0x20U) != 0,
        .down = (value & 0x02U) != 0,
        .set_horizontal = (value & 0x10U) != 0,
        .right = (value & 0x01U) != 0,
    };
}

inline sml::ActorCommand command(const PackedCommand& source) {
    sml::ActorCommand result;
    result.type = source.type;
    result.script_offset = source.script_offset;
    if (source.type == sml::ActorCommandType::speed) {
        result.speed = {static_cast<int>(source.value & 0x0FU),
                        static_cast<int>(source.value >> 4U)};
    } else if (source.type == sml::ActorCommandType::orientation) {
        result.heading = heading(source.value);
    } else if (source.type == sml::ActorCommandType::flags) {
        result.movement = movement_rules(source.value);
    } else if (source.type == sml::ActorCommandType::fractional_timer) {
        result.phase = static_cast<std::uint8_t>(source.value >> 4U);
        result.interval = static_cast<std::uint8_t>(source.value & 0x0FU);
    } else if (source.type == sml::ActorCommandType::spawn_actor ||
               source.type == sml::ActorCommandType::transform) {
        result.actor = sml::actor_kind(source.value);
    } else if (source.type == sml::ActorCommandType::wait) {
        result.wait_ticks = source.value;
    } else if (source.type == sml::ActorCommandType::halt_until_close) {
        result.continue_when_close = source.value == 1;
    } else if (source.type == sml::ActorCommandType::sprite) {
        result.frame = {source.value};
    } else if (source.type == sml::ActorCommandType::noise_sound) {
        result.noise_cue = {source.value};
    } else if (source.type == sml::ActorCommandType::pulse_sound) {
        result.pulse_cue = {source.value};
    } else if (source.type == sml::ActorCommandType::reset_until_close) {
        result.proximity_distance = source.value;
    } else if (source.type == sml::ActorCommandType::screen_position) {
        result.screen_y = static_cast<int>(source.value) - 16;
    } else if (source.type == sml::ActorCommandType::music) {
        result.music_cue = {source.value};
    }
    return result;
}

inline sml::ActorResource actor(const PackedActor& source) {
    sml::ActorResource result;
    result.kind = sml::actor_kind(source.id);
    result.movement = movement_rules(source.flags);
    result.bounds = bounds(source.dimensions);
    result.hit_points = source.health & 0x3FU;
    result.reward = reward(source.health);
    for (std::size_t index = 0; index < result.hit_responses.size(); ++index)
        result.hit_responses[index] = hit_response(source.hit_replacements[index]);
    result.commands.reserve(source.commands.size());
    for (const PackedCommand& packed : source.commands) {
        result.commands.push_back(command(packed));
        if (result.preview_frame.index == 0 && packed.type == sml::ActorCommandType::sprite)
            result.preview_frame = {packed.value};
    }
    return result;
}

inline sml::BlockContent block_content(std::uint8_t value) {
    if (value == 0)
        return {};
    if (value == 0xC0U)
        return {.kind = sml::BlockContentKind::multi_coin};
    if (value == 0xF0U)
        return {.kind = sml::BlockContentKind::empty};
    return {.kind = sml::BlockContentKind::actor, .actor = sml::actor_kind(value)};
}

inline void set_heading(sml::Entity& entity, std::uint8_t orientation) {
    entity.moving_right = (orientation & 0x01U) != 0;
    entity.moving_down = (orientation & 0x02U) != 0;
}

inline std::uint8_t heading(const sml::Entity& entity) {
    return static_cast<std::uint8_t>((entity.moving_right ? 1U : 0U) |
                                     (entity.moving_down ? 2U : 0U));
}

inline void set_speed(sml::Entity& entity, std::uint8_t speed) {
    entity.speed = {static_cast<int>(speed & 0x0FU), static_cast<int>(speed >> 4U)};
}

} // namespace actor_fixture
