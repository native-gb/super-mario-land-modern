#include "content/game_resources_internal.hpp"

#include <algorithm>

namespace sml::content::resource_detail {
namespace {

sml::VerticalCollision vertical_collision(std::uint8_t bits, std::uint8_t reverse,
                                          std::uint8_t restart) {
    if (bits == reverse)
        return sml::VerticalCollision::reverse;
    if (bits == restart)
        return sml::VerticalCollision::restart_script;
    return bits == 0 ? sml::VerticalCollision::pass : sml::VerticalCollision::ignore_contact;
}

sml::ActorMovementRules movement_rules(std::uint8_t flags) {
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

sml::ActorBounds actor_bounds(std::uint8_t dimensions) {
    return {
        .width = std::max(8, static_cast<int>((dimensions & 0x70U) >> 1U)),
        .height = std::max(8, static_cast<int>(dimensions & 0x0FU) * 8),
        .movement_height = std::max(8, static_cast<int>(dimensions & 0x07U) * 8),
        .aim_offset = static_cast<int>((dimensions & 0x70U) >> 2U),
        .supports_player = (dimensions & 0x80U) != 0,
    };
}

sml::ScoreKind score_reward(std::uint8_t health) {
    constexpr std::array<sml::ScoreKind, 4> rewards{{
        sml::ScoreKind::points_100,
        sml::ScoreKind::points_400,
        sml::ScoreKind::points_800,
        sml::ScoreKind::points_5000,
    }};
    return rewards[(health >> 6U) & 3U];
}

sml::HitResponse hit_response(std::uint8_t actor) {
    if (actor == 0)
        return {};
    if (actor == sml::invalid_actor_id)
        return {.kind = sml::HitResponseKind::defeat};
    return {.kind = sml::HitResponseKind::transform, .actor = sml::actor_kind(actor)};
}

sml::ActorHeading actor_heading(std::uint8_t value) {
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

sml::ActorCommand game_command(const ActorCommand& source) {
    sml::ActorCommand command;
    command.type = static_cast<sml::ActorCommandType>(source.type);
    command.script_offset = source.script_offset;
    if (source.type == ActorCommandType::speed) {
        command.speed = {static_cast<int>(source.value & 0x0FU),
                         static_cast<int>(source.value >> 4U)};
    } else if (source.type == ActorCommandType::orientation) {
        command.heading = actor_heading(source.value);
    } else if (source.type == ActorCommandType::flags) {
        command.movement = movement_rules(source.value);
    } else if (source.type == ActorCommandType::fractional_timer) {
        command.phase = static_cast<std::uint8_t>(source.value >> 4U);
        command.interval = static_cast<std::uint8_t>(source.value & 0x0FU);
    } else if (source.type == ActorCommandType::spawn_actor ||
               source.type == ActorCommandType::transform) {
        command.actor = sml::actor_kind(source.value);
    } else if (source.type == ActorCommandType::wait) {
        command.wait_ticks = source.value;
    } else if (source.type == ActorCommandType::halt_until_close) {
        command.continue_when_close = source.value == 1;
    } else if (source.type == ActorCommandType::sprite) {
        command.frame = {source.value};
    } else if (source.type == ActorCommandType::noise_sound) {
        command.noise_cue = {source.value};
    } else if (source.type == ActorCommandType::pulse_sound) {
        command.pulse_cue = {source.value};
    } else if (source.type == ActorCommandType::reset_until_close) {
        command.proximity_distance = source.value;
    } else if (source.type == ActorCommandType::screen_position) {
        command.screen_y = static_cast<int>(source.value) - 16;
    } else if (source.type == ActorCommandType::music) {
        command.music_cue = {source.value};
    }
    return command;
}

} // namespace

std::vector<sml::ActorResource> make_actor_resources(const ActorCatalog& catalog) {
    std::vector<sml::ActorResource> result;
    result.reserve(catalog.size());
    for (const ActorDefinition& source : catalog) {
        sml::ActorResource actor;
        actor.kind = sml::actor_kind(source.id);
        actor.movement = movement_rules(source.flags);
        actor.bounds = actor_bounds(source.dimensions);
        actor.hit_points = source.health & 0x3FU;
        actor.reward = score_reward(source.health);
        for (std::size_t hit = 0; hit < actor.hit_responses.size(); ++hit)
            actor.hit_responses[hit] = hit_response(source.hit_replacements[hit]);

        actor.commands.reserve(source.commands.size());
        bool has_preview = false;
        for (const ActorCommand& command : source.commands) {
            actor.commands.push_back(game_command(command));
            if (!has_preview && command.type == ActorCommandType::sprite) {
                actor.preview_frame = {command.value};
                has_preview = true;
            }
        }
        result.push_back(std::move(actor));
    }
    return result;
}

} // namespace sml::content::resource_detail
