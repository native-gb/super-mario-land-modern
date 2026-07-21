#include "game/powerups.hpp"

#include "game/actors.hpp"
#include "game/powerups_internal.hpp"
#include "game/state.hpp"

namespace sml::powerup_detail {
namespace {

constexpr std::uint8_t star_invulnerability_ticks = 248;
constexpr std::uint8_t growth_transition_ticks = 80;
constexpr int original_retirement_right = 224;
constexpr int original_retirement_bottom = 192;

} // namespace

bool overlaps_player(const GameState& game) {
    const PowerUp& item = game.power_up;
    const int player_x = game.player.position.x + 16;
    const int player_y = game.player.position.y + 22;
    const int player_top =
        player_y - (game.player.form != PlayerForm::small && !game.player.crouched ? 2 : 0);
    const int player_bottom = player_y + 6;
    const int player_left = player_x - 3;
    const int player_right = player_x + 2;
    return player_right >= item.position.x && player_left < item.position.x + 8 &&
           player_bottom >= item.position.y && player_top < item.position.y + 8;
}

void collect_power_up(GameState& game) {
    PowerUp& item = game.power_up;
    if (!item.active ||
        (item.kind != mushroom && item.kind != heart && item.kind != flower && item.kind != star) ||
        !overlaps_player(game)) {
        return;
    }
    const ActorKind kind = item.kind;
    item.active = false;
    game.events.items.push_back(actor_event(EventType::power_up_collected, {}, kind));
    if (kind == heart) {
        game.pending_life_award = 1;
        return;
    }
    if (kind == star) {
        game.player.invulnerability = star_invulnerability_ticks;
        game.player.invincibility_song_ticks = invincibility_song_ticks;
        game.player.invincibility_song_active = true;
        add_score(game, 1'000);
        spawn_score_floaty(game, ScoreKind::points_1000,
                           {game.player.position.x + 4, game.player.position.y - 10});
        game.events.items.push_back({EventType::invincibility_started});
        return;
    }
    if (kind == flower && game.player.form != PlayerForm::small) {
        game.player.form = PlayerForm::fire;
    } else if (game.player.form == PlayerForm::small) {
        game.player.power_transition = PowerTransition::growing;
        game.player.power_transition_ticks = growth_transition_ticks;
    }
    add_score(game, 1'000);
    spawn_score_floaty(game, ScoreKind::points_1000,
                       {game.player.position.x + 4, game.player.position.y - 10});
}

void retire_original_power_up(GameState& game) {
    if (!game.power_up.active || game.rules.world != WorldPolicy::original_streaming)
        return;
    const int screen_x = game.power_up.position.x - static_cast<int>(game.camera.stream_x);
    if (screen_x < 0 || screen_x >= original_retirement_right || game.power_up.position.y < 0 ||
        game.power_up.position.y >= original_retirement_bottom) {
        game.power_up.active = false;
    }
}

} // namespace sml::powerup_detail

namespace sml {

void spawn_power_up(GameState& game, const BlockState& block) {
    if (block.authored.content.kind != BlockContentKind::actor)
        return;
    const ActorKind source = block.authored.content.actor;
    if (source != ActorKind::mushroom_emerging && source != ActorKind::heart_emerging &&
        source != ActorKind::star_emerging) {
        return;
    }
    const ActorKind kind =
        source == ActorKind::mushroom_emerging && game.player.form != PlayerForm::small
            ? ActorKind::flower_growing
            : source;
    if (game.rules.world == WorldPolicy::original_streaming &&
        !game.rules.enhancements.independent_block_actors) {
        // The cartridge's tenth actor record is shared by ordinary block
        // contents and the 07/13/14 lift sequence.
        for (std::size_t index = game.entities.authored_count;
             index < game.entities.entities.size(); ++index) {
            Entity& entity = game.entities.entities[index];
            if (!entity.parent &&
                (entity.actor == ActorKind::platform_source || entity.actor == ActorKind::lift ||
                 entity.actor == ActorKind::ascending_lift)) {
                entity.lifecycle = EntityLifecycle::completed;
                entity.visible = false;
            }
        }
    }
    const Vec2i previous_speed = game.power_up.speed;
    const bool previously_right = game.power_up.moving_right;
    const bool previously_down = game.power_up.moving_down;
    const PowerUpFrame previous_frame = game.power_up.frame;
    game.power_up = {
        .active = true,
        .source = source,
        .kind = kind,
        .speed = previous_speed,
        .moving_right = previously_right,
        .moving_down = previously_down,
        .frame = previous_frame,
        .movement = {.horizontal_collision = kind == ActorKind::mushroom_emerging
                                                 ? HorizontalCollision::reverse
                                                 : HorizontalCollision::pass,
                     .downward_collision = kind == ActorKind::mushroom_emerging
                                               ? VerticalCollision::ignore_contact
                                               : VerticalCollision::pass},
        .position = {static_cast<int>(block.authored.column * tile_size) + 8,
                     level_top + static_cast<int>(block.authored.row * tile_size) + 15},
    };
}

void step_power_up_counter(GameState& game) {
    if (game.player.power_transition_ticks != 0)
        --game.player.power_transition_ticks;
}

void collect_player_power_up(GameState& game) {
    powerup_detail::collect_power_up(game);
}

void step_power_up_actor(GameState& game) {
    powerup_detail::tick_power_up(game);
    powerup_detail::retire_original_power_up(game);
}

void step_player_power_transition(GameState& game) {
    powerup_detail::tick_player_power_transition(game);
}

void step_player_invincibility(GameState& game) {
    powerup_detail::tick_player_invincibility(game);
}

void step_power_up_after_actors(GameState& game) {
    step_power_up_actor(game);
    step_player_power_transition(game);
    step_player_invincibility(game);
}

} // namespace sml
