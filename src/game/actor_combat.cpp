#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

namespace sml {

using namespace actor_detail;

void explode_all_actors(GameState& game) {
    explode_all(game);
}

void hit_actors_above_block(GameState& game) {
    const int player_x = game.player.position.x + 16;
    for (Entity& entity : game.entities.entities) {
        if (entity.lifecycle != EntityLifecycle::active || entity.bounds.supports_player)
            continue;

        const int vertical_distance = game.player.position.y - entity.position.y;
        const int enemy_left = entity.position.x + 8;
        const int enemy_right = enemy_left + actor_width(entity);
        if (vertical_distance < 8 || vertical_distance > 14 || player_x - 6 >= enemy_right ||
            player_x + 6 < enemy_left) {
            continue;
        }

        const ScoreKind score = entity.reward;
        if (!apply_hit(game, entity, ActorHit::block))
            continue;
        prepare_defeat_animation(entity);
        game.combat.pending_points += score_value(score);
        game.combat.pending_score = score;
        game.combat.pending_score_position = {game.player.position.x + 4,
                                              game.player.position.y - 10};
        if (entity.lifecycle != EntityLifecycle::active)
            release_original_slot(game.entities, entity);
    }
}

bool hit_actor_with_superball(GameState& game, Entity& entity) {
    if (entity.lifecycle != EntityLifecycle::active || entity.bounds.supports_player)
        return false;

    if (entity.health != 0) {
        --entity.health;
        if (entity.actor == ActorKind::king_totomesu || entity.actor == ActorKind::hiyoihoi)
            game.events.items.push_back({EventType::boss_hit, entity.id, entity.health});
        game.events.items.push_back({EventType::superball_hit, entity.id, entity.health});
        return true;
    }

    const ScoreKind score = entity.reward;
    if (!apply_hit(game, entity, ActorHit::superball))
        return false;
    prepare_defeat_animation(entity);
    add_score(game, score_value(score));
    spawn_score_floaty(game, score, {entity.position.x, entity.position.y - 8});
    game.events.items.push_back({EventType::superball_hit, entity.id, 0});
    if (entity.lifecycle != EntityLifecycle::active)
        release_original_slot(game.entities, entity);
    return true;
}

VehicleHit hit_actor_with_vehicle(GameState& game, Entity& entity,
                                  std::optional<Vec2i> defeat_position) {
    if (entity.lifecycle != EntityLifecycle::active || entity.bounds.supports_player)
        return VehicleHit::immune;

    if (entity.health != 0) {
        --entity.health;
        const bool boss = entity.actor == ActorKind::dragonzamasu ||
                          entity.actor == ActorKind::tatanga ||
                          entity.actor == ActorKind::biokinton;
        if (boss) {
            game.events.items.push_back({EventType::vehicle_boss_hit, entity.id, entity.health});
            game.events.items.push_back({EventType::boss_hit, entity.id, entity.health});
        }
        return VehicleHit::damaged;
    }

    const ActorKind defeated_actor = entity.actor;
    const ScoreKind score = entity.reward;
    if (!apply_hit(game, entity, ActorHit::vehicle_or_star))
        return VehicleHit::immune;
    prepare_defeat_animation(entity);
    add_score(game, score_value(score));
    spawn_score_floaty(game, score,
                       defeat_position.value_or(Vec2i{entity.position.x, entity.position.y - 8}));
    game.events.items.push_back(score_event(EventType::actor_defeated, entity.id, score));
    if (entity.lifecycle != EntityLifecycle::active)
        release_original_slot(game.entities, entity);
    if (defeated_actor != ActorKind::tatanga)
        return VehicleHit::defeated;

    game.events.items.push_back({EventType::final_boss_defeated, entity.id});
    return VehicleHit::final_boss_defeated;
}

} // namespace sml
