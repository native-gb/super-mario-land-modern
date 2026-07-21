#include "game/vehicle.hpp"

#include "game/actors.hpp"
#include "game/flow.hpp"
#include "game/items.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace sml {
namespace {

constexpr std::uint8_t boss_switch_tile = 0xE1;
constexpr std::uint8_t exit_tile = 0x83;
constexpr std::uint8_t coin_tile = 0xF4;
constexpr std::uint8_t first_solid_tile = 0x60;
constexpr int vehicle_top = 0x30;
constexpr int vehicle_bottom = 0x94;
constexpr int vehicle_left = 0x10;
constexpr int vehicle_right = 0xA0;
constexpr int projectile_end = 0xA9;

enum class ProbeResult { passable, collected_coin, blocked, complete };

int stream_x(const GameState& game) {
    return static_cast<int>(std::floor(game.camera.stream_x));
}

int player_screen_x(const GameState& game) {
    return game.player.position.x - stream_x(game);
}

bool expanded_vehicle_arena(const GameState& game) {
    return game.rules.world == WorldPolicy::expanded_persistent &&
           game.rules.view != ViewLayout::original_frame;
}

int visible_stage_left(const GameState& game) {
    return std::clamp(static_cast<int>(std::floor(game.camera.x)), 0, world_width(game.world));
}

int visible_stage_right(const GameState& game) {
    return std::clamp(static_cast<int>(std::ceil(game.camera.x)) + game.camera.logical_width, 0,
                      world_width(game.world));
}

int vehicle_left_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? visible_stage_left(game) - stream_x(game) + 16
                                        : vehicle_left;
}

int vehicle_right_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? visible_stage_right(game) - stream_x(game)
                                        : vehicle_right;
}

int projectile_right_bound(const GameState& game) {
    return expanded_vehicle_arena(game) ? vehicle_right_bound(game) + 9 : projectile_end;
}

std::optional<TilePosition> tile_position(const GameState& game, int x, int y) {
    if (x < 0 || y < level_top || x >= world_width(game.world))
        return std::nullopt;
    const auto column = static_cast<std::size_t>(x / tile_size);
    const auto row = static_cast<std::size_t>((y - level_top) / tile_size);
    if (row >= level_rows)
        return std::nullopt;
    return TilePosition{column, row};
}

ProbeResult probe(GameState& game, int raw_screen_x, int raw_y, bool accepts_exit) {
    const int world_x = stream_x(game) + raw_screen_x - 8;
    const int world_y = raw_y - 16;
    const std::uint8_t tile = tile_at_pixel(game.world, {world_x, world_y});
    if (tile == coin_tile) {
        const std::optional<TilePosition> position = tile_position(game, world_x, world_y);
        if (position && game.pending_coin_award == 0) {
            (void)set_tile(game.world, position->column, position->row, 0x2C);
            game.pending_coin_award = 1;
        }
        return ProbeResult::collected_coin;
    }
    if (accepts_exit && (tile == boss_switch_tile || tile == exit_tile))
        return ProbeResult::complete;
    return tile >= first_solid_tile ? ProbeResult::blocked : ProbeResult::passable;
}

bool permits(ProbeResult result) {
    return result == ProbeResult::passable || result == ProbeResult::collected_coin;
}

void advance_autoscroll(GameState& game, bool& completion_due) {
    game.vehicle.scroll_phase ^= 1U;
    if (game.vehicle.scroll_phase != 0)
        return;
    const int maximum = std::max(world_width(game.world) - original_view_width, 0);
    if (stream_x(game) >= maximum)
        return;

    game.camera.stream_x += 1.0F;
    const int anchor_x = player_screen_x(game) + 16;
    const int anchor_y = game.player.position.y + 22;
    const ProbeResult first = probe(game, anchor_x + 8, anchor_y + 5, true);
    const ProbeResult second =
        first == ProbeResult::passable ? probe(game, anchor_x + 8, anchor_y + 2, true) : first;
    completion_due = first == ProbeResult::complete || second == ProbeResult::complete;
    if (!completion_due && permits(first) && permits(second)) {
        ++game.player.position.x;
        if (expanded_vehicle_arena(game))
            game.player.position.x =
                std::min(game.player.position.x, visible_stage_right(game) - 16);
    }
}

void move_vehicle(GameState& game, const StepInput& input, bool& completion_due) {
    int anchor_x = player_screen_x(game) + 16;
    int anchor_y = game.player.position.y + 22;
    if (input.held.up) {
        const int y = anchor_y - 3;
        const ProbeResult first = probe(game, anchor_x + 2, y, false);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x - 4, y, false) : first;
        if (anchor_y >= vehicle_top && permits(first) && permits(second))
            --game.player.position.y;
    } else if (input.held.down) {
        const int y = anchor_y + 10;
        const ProbeResult first = probe(game, anchor_x - 2, y, false);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x + 2, y, true) : first;
        completion_due = second == ProbeResult::complete;
        if (!completion_due && anchor_y < vehicle_bottom && permits(first) && permits(second)) {
            ++game.player.position.y;
        }
    }

    anchor_y = game.player.position.y + 22;
    if (input.held.right) {
        const ProbeResult first = probe(game, anchor_x + 8, anchor_y + 5, true);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x + 8, anchor_y + 2, true) : first;
        completion_due =
            completion_due || first == ProbeResult::complete || second == ProbeResult::complete;
        if (!completion_due && anchor_x < vehicle_right_bound(game) && permits(first) &&
            permits(second)) {
            ++game.player.position.x;
            if (expanded_vehicle_arena(game))
                game.player.position.x =
                    std::min(game.player.position.x, visible_stage_right(game) - 16);
        }
    } else if (input.held.left) {
        const ProbeResult first = probe(game, anchor_x - 6, anchor_y + 5, true);
        const ProbeResult second =
            first == ProbeResult::passable ? probe(game, anchor_x - 6, anchor_y + 2, true) : first;
        completion_due =
            completion_due || first == ProbeResult::complete || second == ProbeResult::complete;
        if (!completion_due && anchor_x >= vehicle_left_bound(game) && permits(first) &&
            permits(second)) {
            game.player.position.x -= 2;
            if (expanded_vehicle_arena(game))
                game.player.position.x = std::max(game.player.position.x, visible_stage_left(game));
        }
    }
}

int actor_width(const Entity& entity) {
    return std::max(8, static_cast<int>((entity.dimensions & 0x70U) >> 1U));
}

int actor_height(const Entity& entity) {
    return std::max(8, static_cast<int>(entity.dimensions & 0x0FU) * 8);
}

bool projectile_hits_actor(GameState& game, VehicleProjectile& projectile) {
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active)
            continue;
        const int left = entity.position.x - stream_x(game) + 8;
        const int top = entity.position.y + 24 - actor_height(entity);
        if (projectile.screen_x + 4 < left || projectile.screen_x >= left + actor_width(entity) ||
            projectile.y + 3 < top || projectile.y >= top + actor_height(entity)) {
            continue;
        }
        const VehicleHit result = hit_actor_with_vehicle(
            game, entity, Vec2i{stream_x(game) + projectile.screen_x - 8, projectile.y - 24});
        if (result == VehicleHit::immune)
            continue;
        if (result == VehicleHit::final_boss_defeated)
            game.vehicle.final_boss_defeated = true;
        projectile = {};
        return true;
    }
    return false;
}

void step_projectiles(GameState& game) {
    for (std::size_t slot = 0; slot < game.vehicle.projectiles.size(); ++slot) {
        VehicleProjectile& projectile = game.vehicle.projectiles[slot];
        if (!game.rules.enhancements.extended_vehicle_projectiles && slot >= 3U) {
            projectile = {};
            continue;
        }
        if (!projectile.active)
            continue;
        projectile.screen_x += 2;
        if (projectile.screen_x >= projectile_right_bound(game)) {
            projectile = {};
            continue;
        }

        const int x = stream_x(game) + projectile.screen_x - 6;
        const int y = projectile.y - 10;
        const std::uint8_t tile = tile_at_pixel(game.world, {x, y});
        if (tile == 0x80 || tile == 0x82) {
            const std::optional<TilePosition> position = tile_position(game, x, y);
            if (position)
                break_block_with_projectile(
                    game, *position, {stream_x(game) + projectile.screen_x, projectile.y + 6});
        }
        if (tile >= first_solid_tile) {
            projectile = {};
            continue;
        }
        (void)projectile_hits_actor(game, projectile);
    }
}

void fire_projectile(GameState& game, const StepInput& input) {
    if (game.vehicle.fire_timer != 0)
        --game.vehicle.fire_timer;
    const bool new_shot = input.pressed.jump || input.pressed.powerball;
    const bool held_marine_trigger = input.held.jump;
    if (game.vehicle.fire_timer != 0 || (!new_shot && !held_marine_trigger))
        return;
    auto last = game.vehicle.projectiles.begin() +
                (game.rules.enhancements.extended_vehicle_projectiles
                     ? static_cast<std::ptrdiff_t>(game.vehicle.projectiles.size())
                     : 3);
    const auto free = std::find_if(game.vehicle.projectiles.begin(), last,
                                   [](const VehicleProjectile& shot) { return !shot.active; });
    if (free == last)
        return;
    const bool firing_left = input.held.left;
    const int anchor_x = player_screen_x(game) + 16;
    *free = {
        .active = true,
        .status = static_cast<std::uint8_t>(firing_left ? 0x0A : 0x09),
        .screen_x = anchor_x + (firing_left ? -8 : 2),
        .y = game.player.position.y + 20,
    };
    game.vehicle.fire_timer = 13;
    game.events.items.push_back({EventType::vehicle_shot_fired});
}

} // namespace

void configure_vehicle(VehicleState& vehicle, std::uint8_t level) {
    vehicle = {};
    vehicle.mode = level == 5    ? VehicleMode::marine_pop
                   : level == 11 ? VehicleMode::sky_pop
                                 : VehicleMode::none;
}

void step_vehicle(GameState& game, const StepInput& input) {
    // Root bookkeeping precedes the vehicle controller. The optional fix only
    // advances damage recovery; Original preserves the cartridge's stuck
    // transition, including a collected mushroom's growth state.
    step_score_floaties(game);
    apply_pending_actor_award(game);
    step_pending_item_awards(game);
    if (game.vehicle.final_boss_defeated) {
        begin_level_completion(game);
        game.completion.timer = 0;
        return;
    }
    const bool recovering = game.player.power_transition == PowerTransition::shrinking ||
                            game.player.power_transition == PowerTransition::hurt;
    if (game.rules.enhancements.vehicle_damage_fix && recovering) {
        step_power_up_counter(game);
        step_player_power_transition(game);
    }

    bool completion_due = false;
    advance_autoscroll(game, completion_due);
    collect_player_power_up(game);

    // Contact observes the post-scroll anchor but lethal damage is committed
    // only after movement, projectiles, actors, and item scripts finish.
    const ActorContacts actor_contacts = resolve_actor_contacts(game, true);
    if (game.phase != GamePhase::playing)
        return;

    move_vehicle(game, input, completion_due);
    step_projectiles(game);
    fire_projectile(game, input);

    step_block_effects_before_player(game);
    if (!game.resources.actors.empty()) {
        activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                          game.player.position.x, stream_x(game), game.resources.actors,
                          game.events);
        step_actors_after_contacts(game);
    }
    step_power_up_actor(game);
    follow_scripted_stream(game.camera, game.rules, world_width(game.world));
    update_entity_visibility(game.entities, visible_world(game.camera), game.rules.world);

    if (actor_contacts.player_death_due) {
        begin_player_death(game, DeathCause::contact);
        game.death.sprite_y = actor_contacts.death_sprite_y;
        return;
    }

    step_timer(game);
    step_player_invincibility(game);
    if (game.phase != GamePhase::playing)
        return;

    const int anchor_x = player_screen_x(game) + 16;
    const int death_left =
        expanded_vehicle_arena(game) ? visible_stage_left(game) - stream_x(game) : 0;
    const int death_right =
        expanded_vehicle_arena(game) ? visible_stage_right(game) - stream_x(game) + 16 : 0xED;
    if (anchor_x <= death_left || anchor_x >= death_right) {
        begin_player_death(game, DeathCause::pit);
        return;
    }
    if (completion_due)
        begin_level_completion(game);
}

} // namespace sml
