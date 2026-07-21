#include "game/actors.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml {
namespace {

const ActorResource* definition(const GameState& game, std::uint8_t actor) {
    if (actor >= game.resources.actors.size() || game.resources.actors[actor].id != actor) {
        return nullptr;
    }
    return &game.resources.actors[actor];
}

bool actor_solid_at(const GameState& game, int x, int y) {
    if (game.rules.world == WorldPolicy::original_streaming &&
        game.world.location == WorldLocation::overworld) {
        const int loaded_column = static_cast<int>(game.camera.stream_x) / tile_size + 27;
        if (x >= loaded_column * tile_size)
            return false;
    }
    const std::uint8_t tile = tile_at_pixel(game.world, {x, y});
    return tile >= 0x5F && tile < 0xF0;
}

int actor_width(const Entity& entity) {
    return std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
}

bool direction_belongs_to_cycle(std::uint8_t actor) {
    // These actors select horizontal direction at a semantic cycle boundary.
    // Generic territory collision must not flip them halfway through it.
    return actor == 0x0E || actor == 0x1D || actor == 0x3C || actor == 0x52 || actor == 0x53 ||
           actor == 0x56;
}

constexpr int kumo_chase_range = 80;
constexpr int batadon_chase_range = 96;
constexpr int flyer_aggro_range = 160;
constexpr int child_retirement_margin = 64;
constexpr std::uint16_t boulder_lifetime_ticks = 20U * 60U;

bool horizontally_near(const GameState& game, const Entity& entity, int range) {
    const int actor_center = entity.position.x + actor_width(entity) / 2;
    const int player_center = game.player.position.x + 8;
    return std::abs(player_center - actor_center) <= range;
}

void set_horizontal(Entity& entity, bool right) {
    if (right)
        entity.orientation |= 1U;
    else
        entity.orientation &= static_cast<std::uint8_t>(~1U);
}

void set_vertical_toward(Entity& entity, int target_y) {
    if (entity.position.y + 16 < target_y)
        entity.orientation |= 2U;
    else
        entity.orientation &= static_cast<std::uint8_t>(~2U);
}

void choose_territory_heading(Entity& entity, std::uint8_t previous_orientation) {
    if (entity.position.x <= entity.territory.left)
        set_horizontal(entity, true);
    else if (entity.position.x >= entity.territory.right)
        set_horizontal(entity, false);
    else
        set_horizontal(entity, (previous_orientation & 1U) != 0);
}

void apply_expanded_orientation(const GameState& game, Entity& entity, std::uint8_t argument,
                                std::uint8_t previous_orientation, bool begins_jump) {
    if (entity.actor == 0x0E && (argument & 0x40U) != 0) {
        // Kumo patrol three arcs each way; nearby Mario redirects one arc
        // without consuming its patrol step.
        const int actor_center = entity.position.x + actor_width(entity) / 2;
        const int player_center = game.player.position.x + 8;
        const bool chase = horizontally_near(game, entity, kumo_chase_range);
        if (chase && player_center != actor_center) {
            set_horizontal(entity, actor_center < player_center);
        } else {
            set_horizontal(entity, entity.jump_patrol_step >= 3);
            if (begins_jump)
                entity.jump_patrol_step =
                    static_cast<std::uint8_t>((entity.jump_patrol_step + 1U) % 6U);
        }
        return;
    }

    if (entity.actor == 0x3C && (argument & 0x40U) != 0) {
        // Batadon chase for one committed arc. Their idle arc alternates at
        // home and otherwise points back toward the authored center.
        const int actor_center = entity.position.x + actor_width(entity) / 2;
        const int player_center = game.player.position.x + 8;
        if (horizontally_near(game, entity, batadon_chase_range) && player_center != actor_center) {
            set_horizontal(entity, actor_center < player_center);
        } else if (entity.position.x < entity.authored_position.x - 8) {
            set_horizontal(entity, true);
        } else if (entity.position.x > entity.authored_position.x + 8) {
            set_horizontal(entity, false);
        } else {
            set_horizontal(entity, (entity.jump_patrol_step & 1U) != 0);
            if (begins_jump)
                entity.jump_patrol_step ^= 1U;
        }
        return;
    }

    if (entity.actor == 0x1D && argument == 0x90) {
        // Yurarin keep the selected swim heading across their forced-left
        // restart. Distant swimmers steer vertically back toward home.
        choose_territory_heading(entity, previous_orientation);
        const int target_y = horizontally_near(game, entity, 128) ? game.player.position.y + 22
                                                                  : entity.authored_position.y + 16;
        set_vertical_toward(entity, target_y);
        return;
    }

    if (entity.actor == 0x52 && (argument == 0x10 || argument == 0x90)) {
        // Roketon attack left and visibly return right. The return half of the
        // circuit also steers back toward its authored altitude.
        choose_territory_heading(entity, previous_orientation);
        if (argument == 0x90) {
            const int target_y =
                (entity.orientation & 1U) == 0 && horizontally_near(game, entity, flyer_aggro_range)
                    ? game.player.position.y + 22
                    : entity.authored_position.y + 16;
            set_vertical_toward(entity, target_y);
        }
        return;
    }

    if (entity.actor == 0x53 && !entity.parent && argument == 0x90) {
        // Authored Chicken mirror their cruise/swoop at local territory edges.
        // Boss-spawned Chicken retain their one-way cartridge attack.
        choose_territory_heading(entity, previous_orientation);
        const int target_y = horizontally_near(game, entity, 96) ? game.player.position.y + 22
                                                                 : entity.authored_position.y + 16;
        set_vertical_toward(entity, target_y);
        return;
    }

    if ((entity.actor == 0x24 || entity.actor == 0x3F) && (argument & 0x40U) != 0 &&
        !horizontally_near(game, entity, flyer_aggro_range)) {
        // Distant vertical shooters keep their facing until their encounter is
        // close enough to aim and release a horizontal projectile.
        set_horizontal(entity, (previous_orientation & 1U) != 0);
        return;
    }

    if (entity.actor == 0x56 && (argument & 0x40U) != 0) {
        if (entity.position.x <= entity.territory.left)
            set_horizontal(entity, true);
        else if (entity.position.x >= entity.territory.right)
            set_horizontal(entity, false);
    }
}

void initialize_actor(GameState& game, Entity& entity, bool new_spawn) {
    const ActorResource* actor = definition(game, entity.actor);
    if (actor == nullptr) {
        entity.lifecycle = EntityLifecycle::completed;
        return;
    }
    if (new_spawn) {
        entity.speed = 0;
        entity.orientation = 0;
        entity.sprite = 0;
        entity.jump_patrol_step = 0;
        entity.behavior_timer = 0;
        entity.carrying_player = false;
    }
    entity.flags = actor->flags;
    entity.dimensions = actor->dimensions;
    entity.health = actor->health;
    entity.command = 0;
    entity.duration = 0;
    entity.subcounter = 0;
    entity.facing_right = (entity.orientation & 1U) != 0;
}

void transform_actor(GameState& game, Entity& entity, std::uint8_t actor) {
    if (actor == 0xFF || definition(game, actor) == nullptr) {
        entity.lifecycle = EntityLifecycle::completed;
        return;
    }
    entity.actor = actor;
    if (game.rules.world == WorldPolicy::expanded_persistent && actor == 0x47)
        entity.lifetime_ticks = boulder_lifetime_ticks;
    if (game.rules.world == WorldPolicy::expanded_persistent) {
        // A terminal replacement chain belongs to the defeated instance, not
        // to an authored actor which happens to share its final actor ID.
        // Recovering actors explicitly return to their own authored identity.
        if (entity.defeat_sequence && actor == entity.authored_actor)
            entity.defeat_sequence = false;
        if (entity.defeat_sequence) {
            entity.expanded_lifetime = ExpandedLifetime::transient;
            entity.territory.response = TerritoryResponse::none;
        } else {
            const ActorPolicy replacement = actor_policy(actor);
            entity.expanded_lifetime = replacement.lifetime;
            entity.territory.response = replacement.territory;
        }
    }
    initialize_actor(game, entity, false);
    game.events.items.push_back({EventType::actor_transformed, entity.id, actor});
}

void orient_actor(const GameState& game, Entity& entity, std::uint8_t argument,
                  bool begins_jump = false) {
    const std::uint8_t previous_orientation = entity.orientation;
    if ((argument & 0x80U) != 0) {
        entity.orientation &= static_cast<std::uint8_t>(~2U);
        if (entity.position.y + 16 < game.player.position.y + 22)
            entity.orientation |= 2U;
    }
    if ((argument & 0x40U) != 0) {
        entity.orientation &= static_cast<std::uint8_t>(~1U);
        const int half_width = static_cast<int>((entity.dimensions & 0x70U) >> 2U);
        if (entity.position.x + half_width < game.player.position.x + 8)
            entity.orientation |= 1U;
    }
    entity.orientation ^= static_cast<std::uint8_t>((argument & 0x0CU) >> 2U);
    if ((argument & 0x20U) != 0)
        entity.orientation = static_cast<std::uint8_t>(
            (entity.orientation & static_cast<std::uint8_t>(~2U)) | (argument & 2U));
    if ((argument & 0x10U) != 0)
        entity.orientation = static_cast<std::uint8_t>(
            (entity.orientation & static_cast<std::uint8_t>(~1U)) | (argument & 1U));

    if (game.rules.world == WorldPolicy::expanded_persistent)
        apply_expanded_orientation(game, entity, argument, previous_orientation, begins_jump);
    entity.facing_right = (entity.orientation & 1U) != 0;
}

bool territory_blocks(Entity& entity, int next_x) {
    if (entity.territory.response == TerritoryResponse::none ||
        (next_x >= entity.territory.left && next_x <= entity.territory.right)) {
        return false;
    }
    switch (entity.territory.response) {
    case TerritoryResponse::reverse:
    case TerritoryResponse::return_to_center:
    case TerritoryResponse::orbit:
    case TerritoryResponse::relaunch:
        entity.orientation ^= 1U;
        entity.facing_right = (entity.orientation & 1U) != 0;
        break;
    case TerritoryResponse::idle:
    case TerritoryResponse::perch:
    case TerritoryResponse::sleep: entity.speed &= 0xF0U; break;
    case TerritoryResponse::none: break;
    }
    return true;
}

void move_actor(GameState& game, Entity& entity) {
    const bool carrying_player = entity.carrying_player;
    entity.carrying_player = false;
    entity.consumed_support_this_tick = true;
    const int x_speed = static_cast<int>(entity.speed & 0x0FU);
    if (x_speed != 0) {
        const int direction = (entity.orientation & 1U) != 0 ? 1 : -1;
        const int next_x = entity.position.x + direction * x_speed;
        const int width = actor_width(entity);
        const int wall_x = direction > 0 ? entity.position.x + width : entity.position.x;
        const int edge_x = direction > 0 ? entity.position.x + width - 3 : entity.position.x + 3;
        const bool wall = actor_solid_at(game, wall_x, entity.position.y);
        const bool edge =
            (entity.flags & 1U) != 0 && !actor_solid_at(game, edge_x, entity.position.y + 8);
        const bool territory = game.rules.world == WorldPolicy::expanded_persistent &&
                               !direction_belongs_to_cycle(entity.actor) &&
                               territory_blocks(entity, next_x);
        if (!territory && (wall || edge) && (entity.flags & 4U) != 0) {
            entity.orientation ^= 1U;
            entity.facing_right = (entity.orientation & 1U) != 0;
        } else if (!territory) {
            entity.position.x = next_x;
            if (carrying_player) {
                const int player_probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
                const bool lower_wall =
                    solid_at_pixel(game.world, {player_probe_x, game.player.position.y + 13}, true);
                const bool upper_wall =
                    game.player.form != PlayerForm::small && !game.player.crouched &&
                    solid_at_pixel(game.world, {player_probe_x, game.player.position.y + 2}, true);
                if (!lower_wall && !upper_wall) {
                    game.player.position.x += direction * x_speed;
                    if (game.rules.world == WorldPolicy::original_streaming) {
                        if (direction < 0) {
                            game.player.position.x = std::max(
                                game.player.position.x, static_cast<int>(game.camera.stream_x) - 1);
                        } else {
                            const int overflow = game.player.position.x -
                                                 static_cast<int>(game.camera.stream_x) - 64;
                            const int maximum =
                                std::max(world_width(game.world) - original_view_width, 0);
                            game.camera.stream_x = std::min(
                                game.camera.stream_x + static_cast<float>(std::max(overflow, 0)),
                                static_cast<float>(maximum));
                            if (game.rules.view == ViewLayout::original_frame)
                                game.camera.x = game.camera.stream_x;
                        }
                    }
                }
            }
        }
    }

    const int y_speed = static_cast<int>((entity.speed & 0xF0U) >> 4U);
    if (y_speed == 0)
        return;
    const int direction = (entity.orientation & 2U) != 0 ? 1 : -1;
    const int height = std::max(1, static_cast<int>(entity.dimensions & 0x07U));
    const int probe_y =
        direction > 0 ? entity.position.y + 8 : entity.position.y - (height - 1) * 8;
    const int collision_probe_y =
        game.rules.world == WorldPolicy::expanded_persistent && direction > 0 ? probe_y + y_speed
                                                                              : probe_y;
    const bool wall = actor_solid_at(game, entity.position.x + 4, collision_probe_y);
    const std::uint8_t response_mask = direction > 0 ? 0x30U : 0xC0U;
    const std::uint8_t reverse_response = direction > 0 ? 0x10U : 0x40U;
    const std::uint8_t reset_response = direction > 0 ? 0x30U : 0xC0U;
    const std::uint8_t response = static_cast<std::uint8_t>(entity.flags & response_mask);
    if (wall && response == reverse_response) {
        entity.orientation ^= 2U;
        return;
    }
    if (wall && response == reset_response) {
        if (game.rules.world == WorldPolicy::expanded_persistent && direction > 0) {
            const int tile_top =
                level_top + ((collision_probe_y - level_top) / tile_size) * tile_size;
            entity.position.y = tile_top - 8;
        }
        entity.command = 0;
        entity.duration = 0;
        return;
    }
    entity.position.y += direction * y_speed;
    if (carrying_player)
        game.player.position.y += direction * y_speed;
}

std::optional<std::size_t> free_original_slot(const EntityWorld& world) {
    for (std::size_t slot = 0; slot < world.original.slots.size(); ++slot) {
        if (!world.original.slots[slot])
            return slot;
    }
    return std::nullopt;
}

std::optional<std::size_t> reusable_dynamic_record(const EntityWorld& world) {
    for (std::size_t index = world.authored_count; index < world.entities.size(); ++index) {
        if (world.entities[index].lifecycle == EntityLifecycle::completed)
            return index;
    }
    return std::nullopt;
}

bool expanded_attack_is_nearby(const GameState& game, const Entity& source) {
    // Global visibility must not turn every horizontal shooter in the stage
    // into an active attacker. These retain their script cadence while far.
    if (game.rules.world != WorldPolicy::expanded_persistent)
        return true;
    switch (source.actor) {
    case 0x24:
    case 0x3F:
    case 0x49:
    case 0x52: return horizontally_near(game, source, flyer_aggro_range);
    default: return true;
    }
}

void spawn_child(GameState& game, const Entity& source, std::uint8_t actor) {
    if (actor == 0xFF || definition(game, actor) == nullptr ||
        !expanded_attack_is_nearby(game, source) ||
        (game.rules.world == WorldPolicy::expanded_persistent && source.actor == 0x52 &&
         (source.orientation & 1U) != 0)) {
        return;
    }
    std::optional<std::size_t> slot;
    std::optional<std::size_t> reusable;
    const ActorPolicy child_policy = actor_policy(actor);
    if (game.rules.world == WorldPolicy::original_streaming) {
        slot = free_original_slot(game.entities);
        if (!slot)
            return;
    } else {
        const auto children =
            std::ranges::count_if(game.entities.entities, [&source](const Entity& entity) {
                return entity.parent == source.id && entity.lifecycle == EntityLifecycle::active;
            });
        if (children >= 16)
            return;
        reusable = reusable_dynamic_record(game.entities);
    }
    if (!reusable && game.entities.entities.size() >= 1'024U)
        return;

    // Children inherit only the source envelope, never its patrol response.
    // They may cross the boundary and retire beyond the safety margin.
    Territory child_territory = source.territory;
    if (child_territory.right <= child_territory.left) {
        const ActorPolicy source_policy = actor_policy(source.actor);
        child_territory.left = source.authored_position.x - source_policy.territory_before;
        child_territory.right = source.authored_position.x + source_policy.territory_after;
    }
    child_territory.response = TerritoryResponse::none;
    const std::size_t index = reusable.value_or(game.entities.entities.size());
    Entity child{
        .id = {game.entities.next_dynamic_id++},
        .spawn = source.spawn,
        .actor = actor,
        .authored_actor = actor,
        .lifecycle = EntityLifecycle::active,
        .entrance = child_policy.entrance,
        .expanded_lifetime = game.rules.world == WorldPolicy::expanded_persistent
                                 ? ExpandedLifetime::parented
                                 : child_policy.lifetime,
        .territory = child_territory,
        .authored_position = source.position,
        .position = source.position,
        .velocity = {},
        .trigger_x = source.trigger_x,
        .activation_before = child_policy.activation_before,
        .progress = source.progress,
        .speed = source.speed,
        .sprite = source.sprite,
        .original_slot = slot,
        .parent = source.id,
    };
    if (game.rules.world == WorldPolicy::expanded_persistent && actor == 0x47)
        child.lifetime_ticks = boulder_lifetime_ticks;
    initialize_actor(game, child, false);
    if (reusable)
        game.entities.entities[index] = child;
    else
        game.entities.entities.push_back(child);
    if (slot)
        game.entities.original.slots[*slot] = index;
    game.events.items.push_back({EventType::actor_spawned, child.id, actor});
}

void explode_all(GameState& game) {
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        entity.actor = 0x27;
        entity.command = 0;
        entity.subcounter = 0;
        entity.carrying_player = false;
    }
    game.events.items.push_back({EventType::explosion_requested});
}

bool hold_expanded_honen(const GameState& game, Entity& entity) {
    // Honen are recurring water-line launchers. They wait at home while far
    // and during cooldown, but never freeze midway through a leap.
    if (game.rules.world != WorldPolicy::expanded_persistent || entity.actor != 0x10 ||
        entity.command != 0 || entity.duration != 0) {
        return false;
    }
    if (entity.behavior_timer != 0) {
        --entity.behavior_timer;
        return true;
    }
    if (horizontally_near(game, entity, 112))
        return false;
    entity.position = entity.authored_position;
    entity.speed = 0;
    return true;
}

void tick_actor(GameState& game, Entity& entity) {
    if (hold_expanded_honen(game, entity))
        return;
    for (int budget = 0; budget < 64; ++budget) {
        if (entity.duration != 0) {
            if ((entity.flags & 2U) != 0) {
                if (!actor_solid_at(game, entity.position.x + 4, entity.position.y + 8)) {
                    ++entity.position.y;
                    return;
                }
                entity.position.y &= ~7;
            }
            const std::uint8_t target = static_cast<std::uint8_t>(entity.subcounter & 0x0FU);
            std::uint8_t phase = static_cast<std::uint8_t>(entity.subcounter >> 4U);
            if (phase != target) {
                ++phase;
                entity.subcounter =
                    static_cast<std::uint8_t>(target | static_cast<std::uint8_t>(phase << 4U));
                return;
            }
            entity.subcounter = target;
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
            entity.speed = command.value;
            entity.duration = 1;
            break;
        case ActorCommandType::wait:
            entity.duration = command.value;
            if (entity.duration == 0)
                continue;
            break;
        case ActorCommandType::orientation:
            // Bunbun patrol direction belongs to Expanded territory policy;
            // its cartridge loop's forced-left restart would fight every turn.
            if (game.rules.world != WorldPolicy::expanded_persistent || entity.actor != 0x42 ||
                command.value != 0x10) {
                const bool begins_jump =
                    entity.command < actor->commands.size() &&
                    actor->commands[entity.command].type == ActorCommandType::speed;
                orient_actor(game, entity, command.value, begins_jump);
            }
            continue;
        case ActorCommandType::spawn_actor:
            if (!game.rules.enhancements.dragonzamasu_patrol_cycle || entity.actor != 0x1A ||
                entity.jump_patrol_step == 0) {
                spawn_child(game, entity, command.value);
            }
            continue;
        case ActorCommandType::flags: entity.flags = command.value; continue;
        case ActorCommandType::transform:
            transform_actor(game, entity, command.value);
            if (entity.lifecycle != EntityLifecycle::active)
                return;
            continue;
        case ActorCommandType::fractional_timer: entity.subcounter = command.value; continue;
        case ActorCommandType::random_shot: continue;
        case ActorCommandType::halt_until_close: {
            const std::uint8_t distance =
                static_cast<std::uint8_t>(entity.position.x + 8 - (game.player.position.x + 16));
            const bool close = static_cast<std::uint8_t>(distance + 0x14U) < 0x20U;
            if ((command.value == 1) == close)
                continue;
            entity.command = current;
            return;
        }
        case ActorCommandType::explode_all:
            explode_all(game);
            entity.actor = 0x27;
            entity.command = 0;
            entity.flags = 0;
            return;
        case ActorCommandType::sprite: entity.sprite = command.value; continue;
        case ActorCommandType::noise_sound:
            if (game.rules.enhancements.dragonzamasu_patrol_cycle && entity.actor == 0x1A &&
                entity.jump_patrol_step != 0 && command.value == 4) {
                continue;
            }
            game.events.items.push_back(
                {EventType::actor_noise_requested, entity.id, command.value});
            return;
        case ActorCommandType::pulse_sound:
            game.events.items.push_back(
                {EventType::actor_pulse_requested, entity.id, command.value});
            return;
        case ActorCommandType::reset_until_close: {
            if (game.rules.world == WorldPolicy::expanded_persistent && entity.actor == 0x53) {
                entity.command =
                    entity.parent || horizontally_near(game, entity, 96) ? entity.command : 0;
                continue;
            }
            const std::uint8_t distance =
                static_cast<std::uint8_t>(entity.position.x + 8 - (game.player.position.x + 16));
            entity.command = distance < command.value ? entity.command : 0;
            continue;
        }
        case ActorCommandType::screen_position:
            entity.position.y = static_cast<int>(command.value) - 16;
            entity.position.x = game.rules.world == WorldPolicy::original_streaming
                                    ? static_cast<int>(game.camera.stream_x) + 0x68
                                    : std::clamp(game.player.position.x + 40, entity.territory.left,
                                                 entity.territory.right);
            continue;
        case ActorCommandType::music:
            game.events.items.push_back(
                {EventType::actor_music_requested, entity.id, command.value});
            return;
        case ActorCommandType::unknown: continue;
        case ActorCommandType::end:
            entity.command = 0;
            if (game.rules.enhancements.dragonzamasu_patrol_cycle && entity.actor == 0x1A) {
                // Rev A bounces indefinitely and fires at both vertical ends.
                // Enhanced commits one rise/fire and one silent descent, then
                // snaps to the authored home before repeating.
                if (entity.jump_patrol_step == 0) {
                    entity.orientation |= 2U;
                    entity.jump_patrol_step = 1;
                } else {
                    entity.orientation &= static_cast<std::uint8_t>(~2U);
                    entity.jump_patrol_step = 0;
                    entity.position.y = entity.authored_position.y;
                }
                continue;
            }
            if (game.rules.world == WorldPolicy::expanded_persistent && entity.actor == 0x10) {
                entity.position = entity.authored_position;
                entity.speed = 0;
                entity.orientation &= static_cast<std::uint8_t>(~2U);
                entity.behavior_timer = 30;
                return;
            }
            continue;
        }
    }
    entity.lifecycle = EntityLifecycle::completed;
}

void constrain_expanded_vertical_cycle(Entity& entity) {
    // These decoded cycles were originally bounded by screen retirement.
    // Persistent actors instead rebound inside an authored vertical lane.
    if (entity.parent && entity.actor == 0x53)
        return;
    int radius = 0;
    switch (entity.actor) {
    case 0x1D: radius = 40; break;
    case 0x20: radius = 24; break;
    case 0x24: radius = 80; break;
    case 0x52:
    case 0x53: radius = 64; break;
    default: return;
    }
    const int top = std::max(entity.authored_position.y - radius, -16);
    const int bottom = std::min(entity.authored_position.y + radius, 175);
    if (entity.position.y < top) {
        entity.position.y = top;
        entity.orientation |= 2U;
    } else if (entity.position.y > bottom) {
        entity.position.y = bottom;
        entity.orientation &= static_cast<std::uint8_t>(~2U);
    }
}

bool uses_complete_stage_envelope(const Entity& entity) {
    // Horizontal shooter rounds remain real world-space actors throughout the
    // stage. The source encounter envelope must not behave like the original
    // 160x144 clipping edge.
    return entity.actor == 0x23 || entity.actor == 0x47 || entity.actor == 0x4A ||
           entity.actor == 0x4B;
}

bool retire_expanded_child(const GameState& game, Entity& entity) {
    // Horizontal children can remain within stage Y forever. Source-relative
    // X retirement keeps their owner firing without a global camera test.
    if (!entity.parent)
        return false;
    if (uses_complete_stage_envelope(entity)) {
        const int stage_width = world_width(game.world);
        const bool outside = entity.position.x + actor_width(entity) < -child_retirement_margin ||
                             entity.position.x > stage_width + child_retirement_margin;
        if (!outside)
            return false;
        entity.lifecycle = EntityLifecycle::completed;
        entity.visible = false;
        return true;
    }
    const bool outside =
        entity.position.x + actor_width(entity) < entity.territory.left - child_retirement_margin ||
        entity.position.x > entity.territory.right + child_retirement_margin;
    if (!outside)
        return false;
    entity.lifecycle = EntityLifecycle::completed;
    entity.visible = false;
    return true;
}

void release_original_slot(EntityWorld& world, Entity& entity) {
    if (!entity.original_slot)
        return;
    world.original.slots[*entity.original_slot].reset();
    entity.original_slot.reset();
}

std::uint32_t score_from_control(std::uint8_t control) {
    switch (control) {
    case 0x01: return 100;
    case 0x02: return 200;
    case 0x04: return 400;
    case 0x05: return 500;
    case 0x08: return 800;
    case 0x10: return 1'000;
    case 0x20: return 2'000;
    case 0x40: return 4'000;
    case 0x50: return 5'000;
    case 0x80: return 8'000;
    default: return 0;
    }
}

std::uint8_t base_score_control(int health) {
    constexpr std::array<std::uint8_t, 4> controls{{0x01, 0x04, 0x08, 0x50}};
    return controls[(static_cast<unsigned>(health) >> 6U) & 3U];
}

bool apply_hit(GameState& game, Entity& entity, std::size_t hit) {
    const ActorResource* actor = definition(game, entity.actor);
    if (actor == nullptr || hit >= actor->hit_replacements.size())
        return false;
    const std::uint8_t replacement = actor->hit_replacements[hit];
    if (replacement == 0)
        return false;
    if (replacement == 0xFF) {
        entity.lifecycle = EntityLifecycle::defeated;
        return true;
    }
    transform_actor(game, entity, replacement);
    return entity.lifecycle == EntityLifecycle::active;
}

void prepare_defeat_animation(Entity& entity) {
    if (entity.lifecycle != EntityLifecycle::active)
        return;

    // Expanded roaming belongs to the living actor. A transformed defeat
    // sprite gets one authored death arc, then retires beyond the stage.
    entity.expanded_lifetime = ExpandedLifetime::transient;
    entity.territory.response = TerritoryResponse::none;
    entity.defeat_sequence = true;
}

void award_defeat(GameState& game, Entity& entity, std::uint8_t control) {
    prepare_defeat_animation(entity);
    if (game.combat.stomp_chain_timer == 0)
        game.combat.stomp_chain = 0;
    else if (game.combat.stomp_chain < 3)
        ++game.combat.stomp_chain;
    if (control != 0x50) {
        for (std::uint8_t chain = 0; chain < game.combat.stomp_chain; ++chain)
            control = static_cast<std::uint8_t>(control << 1U);
    }
    add_score(game, score_from_control(control));
    if (control != 0)
        spawn_score_floaty(game, control,
                           {game.player.position.x + 4, game.player.position.y - 10});
    game.combat.stomp_chain_timer = 0x32;
    game.events.items.push_back({EventType::actor_defeated, entity.id, control});
}

void step_floaties(GameState& game) {
    if (game.combat.stomp_chain_timer != 0)
        --game.combat.stomp_chain_timer;
    for (ScoreFloaty& floaty : game.combat.score_floaties) {
        if (!floaty.active)
            continue;
        const std::uint8_t mask = floaty.control == 0xC0 ? 3 : 1;
        floaty.movement_phase = static_cast<std::uint8_t>((floaty.movement_phase + 1U) & mask);
        if (floaty.control == 0xC0 || floaty.movement_phase == 0) {
            --floaty.position.y;
            --floaty.ttl;
            if (floaty.ttl == 0)
                floaty.active = false;
        }
    }
}

ActorContacts resolve_actor_contacts_impl(GameState& game, bool defer_player_death) {
    ActorContacts contacts;
    const int player_anchor_x = game.player.position.x + 16;
    const int player_left = player_anchor_x - 3;
    const int player_right = player_anchor_x + 2;
    const int player_top = game.player.position.y + 22 -
                           (game.player.form != PlayerForm::small && !game.player.crouched ? 2 : 0);
    const int player_bottom = game.player.position.y + 28;
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        const int enemy_left = entity.position.x + 8;
        const int enemy_right = enemy_left + actor_width(entity);
        const int enemy_height = std::max(8, static_cast<int>(entity.dimensions & 0x0FU) * 8);
        const int enemy_top = entity.position.y + 24 - enemy_height;
        const int enemy_bottom = entity.position.y + 24;
        if (player_right < enemy_left || player_left >= enemy_right || player_bottom < enemy_top ||
            player_top >= enemy_bottom) {
            continue;
        }
        if (game.player.position.y < entity.position.y - 9) {
            const std::uint8_t control = base_score_control(entity.health);
            if ((entity.dimensions & 0x80U) != 0 || !apply_hit(game, entity, 0))
                continue;
            award_defeat(game, entity, control);
            game.player.grounded = false;
            game.player.coyote_ticks = 0;
            game.player.jump = JumpPhase::rising;
            game.player.jump_curve = 0x0D;
            game.player.jump_restore = 0;
            game.events.items.push_back({EventType::player_stomped, entity.id});
            if (entity.lifecycle != EntityLifecycle::active)
                release_original_slot(game.entities, entity);
            continue;
        }
        if (game.player.invulnerability != 0) {
            const std::uint8_t control = base_score_control(entity.health);
            if (!apply_hit(game, entity, 4))
                continue;
            award_defeat(game, entity,
                         game.rules.enhancements.star_score_feedback_fix ? control : 0);
            if (entity.lifecycle != EntityLifecycle::active)
                release_original_slot(game.entities, entity);
            continue;
        }
        const ActorResource* actor = definition(game, entity.actor);
        if (actor == nullptr)
            continue;
        const std::uint8_t touch = actor->hit_replacements[2];
        if (touch == 0)
            continue;
        if (touch != 0xFF) {
            transform_actor(game, entity, touch);
            continue;
        }
        if (game.player.power_transition == PowerTransition::shrinking ||
            game.player.power_transition == PowerTransition::hurt) {
            continue;
        }
        if (game.player.form != PlayerForm::small ||
            game.player.power_transition == PowerTransition::growing) {
            game.player.power_transition = PowerTransition::shrinking;
            game.player.power_transition_ticks = 0x50;
            game.player.crouched = false;
            game.player.animation = static_cast<std::uint8_t>(game.player.animation & 0xF0U);
            clear_superballs(game);
            game.events.items.push_back({EventType::player_damaged, entity.id});
            return contacts;
        }
        contacts.player_death_due = true;
        contacts.death_sprite_y = game.player.position.y + 22;
        if (defer_player_death)
            return contacts;
        begin_player_death(game, DeathCause::contact);
        return contacts;
    }
    return contacts;
}

bool player_over_platform(const Entity& entity, int player_x) {
    const int player_anchor = player_x + 16;
    const int left = entity.position.x + 8;
    const int right = left + actor_width(entity);
    return player_anchor >= left - 2 && player_anchor <= right + 2;
}

void settle_player_on_platform(GameState& game, bool include_moved_actors) {
    if (game.player.jump == JumpPhase::rising)
        return;
    const int player_foot = game.player.position.y + 16;
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active || (entity.dimensions & 0x80U) == 0 ||
            (!include_moved_actors && entity.consumed_support_this_tick) ||
            !player_over_platform(entity, game.player.position.x) ||
            player_foot < entity.position.y - 2 || player_foot > entity.position.y + 4) {
            continue;
        }
        game.player.position.y = entity.position.y - 16;
        game.player.jump = JumpPhase::none;
        game.player.jump_curve = 0;
        game.player.jump_restore = 0;
        game.player.grounded = true;
        game.player.coyote_ticks = 0;
        if (game.player.momentum >= 7)
            game.player.momentum = 6;
        for (Entity& other : game.entities.entities)
            other.carrying_player = &other == &entity;
        if (apply_hit(game, entity, 0) && entity.lifecycle != EntityLifecycle::active) {
            release_original_slot(game.entities, entity);
        }
        return;
    }
}

} // namespace

void spawn_block_actor(GameState& game, std::uint8_t actor, Vec2i position) {
    if (actor == 0xFF || definition(game, actor) == nullptr)
        return;

    std::optional<std::size_t> reusable;
    const bool shared_content_slot = game.rules.world == WorldPolicy::original_streaming &&
                                     !game.rules.enhancements.independent_block_actors;
    if (shared_content_slot) {
        for (std::size_t index = game.entities.authored_count;
             index < game.entities.entities.size(); ++index) {
            const Entity& entity = game.entities.entities[index];
            if (!entity.parent &&
                (entity.actor == 0x07 || entity.actor == 0x13 || entity.actor == 0x14)) {
                reusable = index;
                break;
            }
        }
        game.power_up.active = false;
        game.power_up.actor = 0xFF;
    } else {
        reusable = reusable_dynamic_record(game.entities);
    }
    if (!reusable && game.entities.entities.size() >= 1'024U)
        return;

    const ActorPolicy policy = actor_policy(actor);
    const std::size_t index = reusable.value_or(game.entities.entities.size());
    Entity entity{
        .id = {game.entities.next_dynamic_id++},
        .spawn = {},
        .actor = actor,
        .authored_actor = actor,
        .lifecycle = EntityLifecycle::active,
        .entrance = EntrancePolicy::already_present,
        .expanded_lifetime = policy.lifetime,
        .territory =
            {
                .left = position.x - policy.territory_before,
                .right = position.x + policy.territory_after,
                .response = policy.territory,
            },
        .authored_position = position,
        .position = position,
        .velocity = {},
        .activation_before = policy.activation_before,
        .original_slot = std::nullopt,
        .parent = std::nullopt,
    };
    if (shared_content_slot && reusable) {
        entity.speed = game.entities.entities[index].speed;
        entity.orientation = game.entities.entities[index].orientation;
        entity.sprite = game.entities.entities[index].sprite;
    }
    initialize_actor(game, entity, !shared_content_slot);
    if (reusable)
        game.entities.entities[index] = entity;
    else
        game.entities.entities.push_back(entity);
    game.events.items.push_back({EventType::actor_spawned, entity.id, actor});
    game.events.items.push_back({EventType::actor_pulse_requested, entity.id, 0x0B});
}

ActorContacts resolve_actor_contacts(GameState& game, bool defer_player_death) {
    return resolve_actor_contacts_impl(game, defer_player_death);
}

void spawn_score_floaty(GameState& game, std::uint8_t control, Vec2i position) {
    ScoreFloaty& floaty = game.combat.score_floaties[game.combat.next_score_floaty];
    const bool world_space = game.rules.world == WorldPolicy::expanded_persistent;
    floaty = {
        .active = true,
        .control = control,
        .ttl = 0x20,
        .movement_phase = 0,
        .position = {world_space ? position.x : position.x - static_cast<int>(game.camera.stream_x),
                     position.y},
        .world_space = world_space,
    };
    game.combat.next_score_floaty =
        (game.combat.next_score_floaty + 1U) % game.combat.score_floaties.size();
}

void step_score_floaties(GameState& game) {
    step_floaties(game);
}

void apply_pending_actor_award(GameState& game) {
    if (game.combat.pending_score == 0)
        return;
    add_score(game, game.combat.pending_score);
    if (game.combat.pending_score_control != 0) {
        spawn_score_floaty(game, game.combat.pending_score_control,
                           game.combat.pending_score_position);
    }
    game.combat.pending_score = 0;
    game.combat.pending_score_control = 0;
}

void explode_all_actors(GameState& game) {
    explode_all(game);
}

void hit_actors_above_block(GameState& game) {
    const int player_x = game.player.position.x + 16;
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active || (entity.dimensions & 0x80U) != 0) {
            continue;
        }
        const int vertical_distance = game.player.position.y - entity.position.y;
        const int enemy_left = entity.position.x + 8;
        const int enemy_right = enemy_left + actor_width(entity);
        if (vertical_distance < 8 || vertical_distance > 14 || player_x - 6 >= enemy_right ||
            player_x + 6 < enemy_left) {
            continue;
        }
        const std::uint8_t control = base_score_control(entity.health);
        if (!apply_hit(game, entity, 1))
            continue;
        prepare_defeat_animation(entity);
        game.combat.pending_score += score_from_control(control);
        game.combat.pending_score_control = control;
        game.combat.pending_score_position = {game.player.position.x + 4,
                                              game.player.position.y - 10};
        if (entity.lifecycle != EntityLifecycle::active)
            release_original_slot(game.entities, entity);
    }
}

bool hit_actor_with_superball(GameState& game, Entity& entity) {
    if (entity.lifecycle != EntityLifecycle::active || (entity.dimensions & 0x80U) != 0) {
        return false;
    }
    if ((entity.health & 0x3F) != 0) {
        --entity.health;
        if (entity.actor == 0x08 || entity.actor == 0x32)
            game.events.items.push_back({EventType::boss_hit, entity.id, entity.health});
        game.events.items.push_back({EventType::superball_hit, entity.id, entity.health});
        return true;
    }
    const int health = entity.health;
    if (!apply_hit(game, entity, 3))
        return false;
    prepare_defeat_animation(entity);
    const std::uint8_t control = base_score_control(health);
    add_score(game, score_from_control(control));
    spawn_score_floaty(game, control, {entity.position.x, entity.position.y - 8});
    game.events.items.push_back({EventType::superball_hit, entity.id, health});
    if (entity.lifecycle != EntityLifecycle::active)
        release_original_slot(game.entities, entity);
    return true;
}

VehicleHit hit_actor_with_vehicle(GameState& game, Entity& entity,
                                  std::optional<Vec2i> defeat_position) {
    if (entity.lifecycle != EntityLifecycle::active || (entity.dimensions & 0x80U) != 0) {
        return VehicleHit::immune;
    }
    if ((entity.health & 0x3F) != 0) {
        --entity.health;
        if (entity.actor == 0x1A || entity.actor == 0x60 || entity.actor == 0x61)
            game.events.items.push_back({EventType::vehicle_boss_hit, entity.id, entity.health});
        if (entity.actor == 0x1A || entity.actor == 0x60 || entity.actor == 0x61)
            game.events.items.push_back({EventType::boss_hit, entity.id, entity.health});
        return VehicleHit::damaged;
    }

    const std::uint8_t defeated_actor = entity.actor;
    const int health = entity.health;
    if (!apply_hit(game, entity, 4))
        return VehicleHit::immune;
    prepare_defeat_animation(entity);
    const std::uint8_t control = base_score_control(health);
    add_score(game, score_from_control(control));
    spawn_score_floaty(game, control,
                       defeat_position.value_or(Vec2i{entity.position.x, entity.position.y - 8}));
    game.events.items.push_back({EventType::actor_defeated, entity.id, control});
    if (entity.lifecycle != EntityLifecycle::active)
        release_original_slot(game.entities, entity);
    if (defeated_actor == 0x60) {
        game.events.items.push_back({EventType::final_boss_defeated, entity.id});
        return VehicleHit::final_boss_defeated;
    }
    return VehicleHit::defeated;
}

void step_actors_after_contacts(GameState& game, bool settle_support) {
    std::vector<std::size_t> deferred_retirements;
    const auto step_entity = [&game, &deferred_retirements](std::size_t index) {
        if (index >= game.entities.entities.size())
            return;
        Entity& entity = game.entities.entities[index];
        entity.consumed_support_this_tick = false;
        if (entity.lifecycle == EntityLifecycle::entering) {
            step_entity_entrance(entity);
            return;
        }
        if (entity.lifecycle != EntityLifecycle::active)
            return;
        if (game.rules.world == WorldPolicy::expanded_persistent && entity.actor == 0x47 &&
            entity.lifetime_ticks != 0 && --entity.lifetime_ticks == 0) {
            spawn_block_fragments(game, {entity.position.x + 8, entity.position.y});
            entity.lifecycle = EntityLifecycle::completed;
            entity.visible = false;
            return;
        }
        tick_actor(game, entity);
        if (entity.lifecycle != EntityLifecycle::active) {
            release_original_slot(game.entities, entity);
            return;
        }
        if (game.rules.world != WorldPolicy::original_streaming) {
            constrain_expanded_vertical_cycle(entity);
            if (retire_expanded_child(game, entity))
                return;
            if (entity.position.y >= 176 || entity.position.y < -32) {
                if (entity.territory.response == TerritoryResponse::relaunch) {
                    entity.lifecycle = EntityLifecycle::waiting;
                    entity.position = entity.authored_position;
                    entity.command = 0;
                    entity.duration = 0;
                    entity.visible = false;
                } else if (entity.expanded_lifetime == ExpandedLifetime::transient ||
                           entity.expanded_lifetime == ExpandedLifetime::parented) {
                    entity.lifecycle = EntityLifecycle::completed;
                    entity.visible = false;
                } else {
                    entity.position.y = std::clamp(entity.position.y, -16, 175);
                    entity.orientation ^= 2U;
                }
            }
            return;
        }
        const int screen_x = entity.position.x - static_cast<int>(game.camera.stream_x) + 8;
        if (screen_x < 0 || screen_x >= 0xE0 || entity.position.y >= 176 ||
            entity.position.y < -16) {
            entity.lifecycle = EntityLifecycle::completed;
            deferred_retirements.push_back(index);
        }
    };

    if (game.rules.world == WorldPolicy::original_streaming) {
        // The cartridge dispatches physical slots in order. A parent can put
        // a child in an earlier free slot, in which case that child does not
        // receive its first interpreter tick until the next game step.
        for (std::size_t slot = 0; slot < game.entities.original.slots.size(); ++slot) {
            const std::optional<std::size_t> index = game.entities.original.slots[slot];
            if (index)
                step_entity(*index);
        }
        // The dedicated block-item actor and explicit test/debug fixtures do
        // not occupy one of the nine ordinary slots.
        const std::size_t count = game.entities.entities.size();
        for (std::size_t index = 0; index < count; ++index) {
            const Entity& entity = game.entities.entities[index];
            if (!entity.original_slot && (entity.lifecycle == EntityLifecycle::active ||
                                          entity.lifecycle == EntityLifecycle::entering)) {
                step_entity(index);
            }
        }
        for (const std::size_t index : deferred_retirements) {
            Entity& entity = game.entities.entities[index];
            release_original_slot(game.entities, entity);
            game.events.items.push_back({EventType::entity_retired, entity.id, entity.actor});
        }
    } else {
        for (std::size_t index = 0; index < game.entities.entities.size(); ++index)
            step_entity(index);
    }
    if (settle_support)
        settle_player_on_platform(game, false);
}

void settle_player_on_actor(GameState& game, bool include_moved_actors) {
    settle_player_on_platform(game, include_moved_actors);
}

void step_actors(GameState& game) {
    (void)resolve_actor_contacts(game);
    step_actors_after_contacts(game);
}

} // namespace sml
