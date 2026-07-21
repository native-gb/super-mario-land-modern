#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {
namespace {

constexpr int maximum_commands_per_tick = 64;
constexpr int honen_awareness_distance = 112;
constexpr int chicken_awareness_distance = 96;
constexpr std::uint8_t proximity_wrap_offset = 20;
constexpr std::uint8_t proximity_window = 32;
constexpr int original_screen_spawn_x = 104;
constexpr std::uint8_t honen_rest_ticks = 30;

} // namespace

bool hold_expanded_honen(const GameState& game, Entity& entity) {
    // Honen are recurring water-line launchers. They wait at home while far
    // and during cooldown, but never freeze midway through a leap.
    if (!world_rules(game).persistent_entities || entity.actor != ActorKind::honen ||
        entity.command != 0 || entity.duration != 0) {
        return false;
    }
    if (entity.behavior_timer != 0) {
        --entity.behavior_timer;
        return true;
    }
    if (horizontally_near(game, entity, honen_awareness_distance))
        return false;
    entity.position = entity.authored_position;
    entity.speed = {};
    return true;
}

void tick_actor(GameState& game, Entity& entity) {
    const ActorWorldRules policy = world_rules(game);
    if (hold_expanded_honen(game, entity))
        return;
    for (int budget = 0; budget < maximum_commands_per_tick; ++budget) {
        if (entity.duration != 0) {
            if (entity.movement.waits_for_ground) {
                if (!actor_solid_at(game, entity.position.x + 4, entity.position.y + 8)) {
                    ++entity.position.y;
                    return;
                }
                entity.position.y &= ~7;
            }
            if (entity.motion_phase != entity.motion_interval) {
                ++entity.motion_phase;
                return;
            }
            entity.motion_phase = 0;
            --entity.duration;
            move_actor(game, entity);
            return;
        }

        const ActorResource* actor = definition(game, entity.actor);
        if (actor == nullptr || entity.command >= actor->commands.size()) {
            entity.lifecycle = EntityLifecycle::completed;
            return;
        }
        const std::size_t current = entity.command;
        const ActorCommand command = actor->commands[entity.command++];
        switch (command.type) {
        case ActorCommandType::speed:
            entity.speed = command.speed;
            entity.duration = 1;
            break;
        case ActorCommandType::wait:
            entity.duration = command.wait_ticks;
            if (entity.duration == 0)
                continue;
            break;
        case ActorCommandType::orientation:
            // Bunbun patrol direction belongs to Expanded territory policy;
            // its cartridge loop's forced-left restart would fight every turn.
            if (!policy.persistent_entities || entity.actor != ActorKind::bunbun ||
                !command.heading.set_horizontal || command.heading.right ||
                command.heading.aim_vertical || command.heading.aim_horizontal) {
                const bool begins_jump =
                    entity.command < actor->commands.size() &&
                    actor->commands[entity.command].type == ActorCommandType::speed;
                orient_actor(game, entity, command.heading, begins_jump);
            }
            continue;
        case ActorCommandType::spawn_actor:
            if (!game.rules.enhancements.dragonzamasu_patrol_cycle ||
                entity.actor != ActorKind::dragonzamasu || entity.jump_patrol_step == 0) {
                spawn_child(game, entity, command.actor);
            }
            continue;
        case ActorCommandType::flags: entity.movement = command.movement; continue;
        case ActorCommandType::transform:
            transform_actor(game, entity, command.actor);
            if (entity.lifecycle != EntityLifecycle::active)
                return;
            continue;
        case ActorCommandType::fractional_timer:
            entity.motion_phase = command.phase;
            entity.motion_interval = command.interval;
            continue;
        case ActorCommandType::random_shot: continue;
        case ActorCommandType::halt_until_close: {
            const std::uint8_t distance =
                static_cast<std::uint8_t>(entity.position.x + 8 - (game.player.position.x + 16));
            const bool close =
                static_cast<std::uint8_t>(distance + proximity_wrap_offset) < proximity_window;
            if (command.continue_when_close == close)
                continue;
            entity.command = current;
            return;
        }
        case ActorCommandType::explode_all:
            explode_all(game);
            entity.actor = ActorKind::explosion;
            entity.command = 0;
            entity.movement = {};
            return;
        case ActorCommandType::sprite: entity.frame = command.frame; continue;
        case ActorCommandType::noise_sound:
            if (game.rules.enhancements.dragonzamasu_patrol_cycle &&
                entity.actor == ActorKind::dragonzamasu && entity.jump_patrol_step != 0 &&
                command.noise_cue == noise_cues::dragon_fire) {
                continue;
            }
            game.events.items.push_back(noise_request(entity.id, command.noise_cue));
            return;
        case ActorCommandType::pulse_sound:
            game.events.items.push_back(pulse_request(entity.id, command.pulse_cue));
            return;
        case ActorCommandType::reset_until_close: {
            if (policy.persistent_entities && entity.actor == ActorKind::chicken) {
                entity.command =
                    entity.parent || horizontally_near(game, entity, chicken_awareness_distance)
                        ? entity.command
                        : 0;
                continue;
            }
            const std::uint8_t distance =
                static_cast<std::uint8_t>(entity.position.x + 8 - (game.player.position.x + 16));
            entity.command = distance < command.proximity_distance ? entity.command : 0;
            continue;
        }
        case ActorCommandType::screen_position:
            entity.position.y = command.screen_y;
            entity.position.x =
                policy.streaming_slots
                    ? static_cast<int>(game.camera.stream_x) + original_screen_spawn_x
                    : std::clamp(game.player.position.x + 40, entity.territory.left,
                                 entity.territory.right);
            continue;
        case ActorCommandType::music:
            game.events.items.push_back(music_request(entity.id, command.music_cue));
            return;
        case ActorCommandType::unknown: continue;
        case ActorCommandType::end:
            entity.command = 0;
            if (game.rules.enhancements.dragonzamasu_patrol_cycle &&
                entity.actor == ActorKind::dragonzamasu) {
                // Rev A bounces indefinitely and fires at both vertical ends.
                // Enhanced commits one rise/fire and one silent descent, then
                // snaps to the authored home before repeating.
                if (entity.jump_patrol_step == 0) {
                    entity.moving_down = true;
                    entity.jump_patrol_step = 1;
                } else {
                    entity.moving_down = false;
                    entity.jump_patrol_step = 0;
                    entity.position.y = entity.authored_position.y;
                }
                continue;
            }
            if (policy.persistent_entities && entity.actor == ActorKind::honen) {
                entity.position = entity.authored_position;
                entity.speed = {};
                entity.moving_down = false;
                entity.behavior_timer = honen_rest_ticks;
                return;
            }
            continue;
        }
    }
    entity.lifecycle = EntityLifecycle::completed;
}

} // namespace sml::actor_detail
