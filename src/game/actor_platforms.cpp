#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace sml::actor_detail {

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
        if (entity.lifecycle != EntityLifecycle::active || !entity.bounds.supports_player ||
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
        if (apply_hit(game, entity, ActorHit::stomp) &&
            entity.lifecycle != EntityLifecycle::active) {
            release_original_slot(game.entities, entity);
        }
        return;
    }
}

} // namespace sml::actor_detail
