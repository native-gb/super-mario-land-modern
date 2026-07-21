#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {

bool direction_belongs_to_cycle(ActorKind actor) {
    // These actors select horizontal direction at a semantic cycle boundary.
    // Generic territory collision must not flip them halfway through it.
    switch (actor) {
    case ActorKind::kumo:
    case ActorKind::yurarin:
    case ActorKind::batadon:
    case ActorKind::roketon:
    case ActorKind::chicken:
    case ActorKind::pionpi: return true;
    default: return false;
    }
}

constexpr int kumo_chase_range = 80;
constexpr int batadon_chase_range = 96;

bool horizontally_near(const GameState& game, const Entity& entity, int range) {
    const int actor_center = entity.position.x + actor_width(entity) / 2;
    const int player_center = game.player.position.x + 8;
    return std::abs(player_center - actor_center) <= range;
}

void set_horizontal(Entity& entity, bool right) {
    entity.moving_right = right;
}

void set_vertical_toward(Entity& entity, int target_y) {
    entity.moving_down = entity.position.y + 16 < target_y;
}

void choose_territory_heading(Entity& entity, bool previously_right) {
    if (entity.position.x <= entity.territory.left)
        set_horizontal(entity, true);
    else if (entity.position.x >= entity.territory.right)
        set_horizontal(entity, false);
    else
        set_horizontal(entity, previously_right);
}

void apply_expanded_orientation(const GameState& game, Entity& entity, const ActorHeading& heading,
                                bool previously_right, bool begins_jump) {
    if (entity.actor == ActorKind::kumo && heading.aim_horizontal) {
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

    if (entity.actor == ActorKind::batadon && heading.aim_horizontal) {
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

    const bool forced_left_with_vertical_aim =
        heading.aim_vertical && heading.set_horizontal && !heading.right;
    if (entity.actor == ActorKind::yurarin && forced_left_with_vertical_aim) {
        // Yurarin keep the selected swim heading across their forced-left
        // restart. Distant swimmers steer vertically back toward home.
        choose_territory_heading(entity, previously_right);
        const int target_y = horizontally_near(game, entity, 128) ? game.player.position.y + 22
                                                                  : entity.authored_position.y + 16;
        set_vertical_toward(entity, target_y);
        return;
    }

    if (entity.actor == ActorKind::roketon && heading.set_horizontal && !heading.right) {
        // Roketon attack left and visibly return right. The return half of the
        // circuit also steers back toward its authored altitude.
        choose_territory_heading(entity, previously_right);
        if (heading.aim_vertical) {
            const int target_y =
                !entity.moving_right && horizontally_near(game, entity, flyer_aggro_range)
                    ? game.player.position.y + 22
                    : entity.authored_position.y + 16;
            set_vertical_toward(entity, target_y);
        }
        return;
    }

    if (entity.actor == ActorKind::chicken && !entity.parent && forced_left_with_vertical_aim) {
        // Authored Chicken mirror their cruise/swoop at local territory edges.
        // Boss-spawned Chicken retain their one-way cartridge attack.
        choose_territory_heading(entity, previously_right);
        const int target_y = horizontally_near(game, entity, 96) ? game.player.position.y + 22
                                                                 : entity.authored_position.y + 16;
        set_vertical_toward(entity, target_y);
        return;
    }

    if ((entity.actor == ActorKind::yurarin_boo || entity.actor == ActorKind::gao_or_nyololin) &&
        heading.aim_horizontal && !horizontally_near(game, entity, flyer_aggro_range)) {
        // Distant vertical shooters keep their facing until their encounter is
        // close enough to aim and release a horizontal projectile.
        set_horizontal(entity, previously_right);
        return;
    }

    if (entity.actor == ActorKind::pionpi && heading.aim_horizontal) {
        if (entity.position.x <= entity.territory.left)
            set_horizontal(entity, true);
        else if (entity.position.x >= entity.territory.right)
            set_horizontal(entity, false);
    }
}

void orient_actor(const GameState& game, Entity& entity, const ActorHeading& heading,
                  bool begins_jump) {
    const bool previously_right = entity.moving_right;
    if (heading.aim_vertical)
        entity.moving_down = entity.position.y + 16 < game.player.position.y + 22;
    if (heading.aim_horizontal) {
        entity.moving_right =
            entity.position.x + entity.bounds.aim_offset < game.player.position.x + 8;
    }
    if (heading.flip_vertical)
        entity.moving_down = !entity.moving_down;
    if (heading.flip_horizontal)
        entity.moving_right = !entity.moving_right;
    if (heading.set_vertical)
        entity.moving_down = heading.down;
    if (heading.set_horizontal)
        entity.moving_right = heading.right;

    if (world_rules(game).persistent_entities)
        apply_expanded_orientation(game, entity, heading, previously_right, begins_jump);
    entity.facing_right = entity.moving_right;
}

} // namespace sml::actor_detail
