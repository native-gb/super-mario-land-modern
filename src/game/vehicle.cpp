#include "game/vehicle.hpp"

#include "game/actors.hpp"
#include "game/completion.hpp"
#include "game/death.hpp"
#include "game/items.hpp"
#include "game/powerups.hpp"
#include "game/state.hpp"
#include "game/vehicle_internal.hpp"

namespace sml {
namespace {

constexpr int original_vehicle_death_right = 237;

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
    vehicle_detail::advance_autoscroll(game, completion_due);
    collect_player_power_up(game);

    // Contact observes the post-scroll anchor but lethal damage is committed
    // only after movement, projectiles, actors, and item scripts finish.
    const ActorContacts actor_contacts = resolve_actor_contacts(game, true);
    if (game.phase != GamePhase::playing)
        return;

    vehicle_detail::move_vehicle(game, input, completion_due);
    vehicle_detail::step_projectiles(game);
    vehicle_detail::fire_projectile(game, input);

    step_block_effects_before_player(game);
    if (!game.resources.actors.empty()) {
        activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                          game.player.position.x, vehicle_detail::stream_x(game),
                          game.resources.actors, game.events);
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

    const int anchor_x = vehicle_detail::player_screen_x(game) + 16;
    const int death_left =
        vehicle_detail::expanded_vehicle_arena(game)
            ? vehicle_detail::visible_stage_left(game) - vehicle_detail::stream_x(game)
            : 0;
    const int death_right =
        vehicle_detail::expanded_vehicle_arena(game)
            ? vehicle_detail::visible_stage_right(game) - vehicle_detail::stream_x(game) + 16
            : original_vehicle_death_right;
    if (anchor_x <= death_left || anchor_x >= death_right) {
        begin_player_death(game, DeathCause::pit);
        return;
    }
    if (completion_due)
        begin_level_completion(game);
}

} // namespace sml
