#include "game/actors_internal.hpp"

#include "game/items.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

namespace sml::actor_detail {
namespace {

constexpr std::uint8_t stomp_rebound_curve = 13;
constexpr std::uint8_t damage_transition_ticks = 80;

} // namespace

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
        const int enemy_top = entity.position.y + 24 - entity.bounds.height;
        const int enemy_bottom = entity.position.y + 24;
        if (player_right < enemy_left || player_left >= enemy_right || player_bottom < enemy_top ||
            player_top >= enemy_bottom) {
            continue;
        }

        if (game.player.position.y < entity.position.y - 9) {
            const ScoreKind score = entity.reward;
            if (entity.bounds.supports_player || !apply_hit(game, entity, ActorHit::stomp))
                continue;
            award_defeat(game, entity, score);
            game.player.grounded = false;
            game.player.coyote_ticks = 0;
            game.player.jump = JumpPhase::rising;
            game.player.jump_curve = stomp_rebound_curve;
            game.player.jump_restore = 0;
            game.events.items.push_back({EventType::player_stomped, entity.id});
            if (entity.lifecycle != EntityLifecycle::active)
                release_original_slot(game.entities, entity);
            continue;
        }

        if (game.player.invulnerability != 0) {
            const ScoreKind score = entity.reward;
            if (!apply_hit(game, entity, ActorHit::vehicle_or_star))
                continue;
            award_defeat(game, entity,
                         game.rules.enhancements.star_score_feedback_fix ? score : ScoreKind::none);
            if (entity.lifecycle != EntityLifecycle::active)
                release_original_slot(game.entities, entity);
            continue;
        }

        const ActorResource* actor = definition(game, entity.actor);
        if (actor == nullptr)
            continue;
        const HitResponse touch = actor->hit_responses[static_cast<std::size_t>(ActorHit::touch)];
        if (touch.kind == HitResponseKind::none)
            continue;
        if (touch.kind == HitResponseKind::transform) {
            transform_actor(game, entity, touch.actor);
            continue;
        }
        if (game.player.power_transition == PowerTransition::shrinking ||
            game.player.power_transition == PowerTransition::hurt) {
            continue;
        }
        if (game.player.form != PlayerForm::small ||
            game.player.power_transition == PowerTransition::growing) {
            game.player.power_transition = PowerTransition::shrinking;
            game.player.power_transition_ticks = damage_transition_ticks;
            game.player.crouched = false;
            game.player.pose = PlayerPose::standing;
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

} // namespace sml::actor_detail

namespace sml {

ActorContacts resolve_actor_contacts(GameState& game, bool defer_player_death) {
    return actor_detail::resolve_actor_contacts_impl(game, defer_player_death);
}

} // namespace sml
