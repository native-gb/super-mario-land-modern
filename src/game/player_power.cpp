#include "game/powerups_internal.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"

namespace sml::powerup_detail {
namespace {

constexpr std::uint8_t hurt_flash_ticks = 64;

} // namespace

void tick_player_power_transition(GameState& game) {
    Player& player = game.player;
    if (player.power_transition == PowerTransition::growing) {
        player.visible = true;
        if (player.power_transition_ticks == 0) {
            player.form = PlayerForm::super;
            player.body = PlayerBody::large;
            player.power_transition = PowerTransition::none;
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.body = player.body == PlayerBody::small ? PlayerBody::large : PlayerBody::small;
        }
    } else if (player.power_transition == PowerTransition::shrinking) {
        if (player.power_transition_ticks == 0) {
            player.form = PlayerForm::small;
            player.body = PlayerBody::small;
            player.power_transition = PowerTransition::hurt;
            player.power_transition_ticks = hurt_flash_ticks;
            player.crouched = false;
            player.pose = PlayerPose::standing;
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.body = player.body == PlayerBody::small ? PlayerBody::large : PlayerBody::small;
        }
    } else if (player.power_transition == PowerTransition::hurt) {
        if (player.power_transition_ticks == 0) {
            player.power_transition = PowerTransition::none;
            player.visible = true;
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.visible = !player.visible;
        }
    }
}

void tick_player_invincibility(GameState& game) {
    Player& player = game.player;

    // The non-looping star song can end before the fallback counter. Model its
    // measured semantic lifetime here so headless outcomes do not depend on
    // host audio cadence or whether an output device exists.
    if (player.invincibility_song_active && player.invincibility_song_ticks != 0)
        --player.invincibility_song_ticks;

    // Bank 0 gates the star counter and song-completion observation at one
    // update per four game steps. The renderer consumes `visible`, so the
    // original flashing cadence remains simulation-owned.
    if (player.invulnerability == 0 || (game.frame_cadence & 3U) != 1U)
        return;
    if (player.invulnerability == 1 ||
        (player.invincibility_song_active && player.invincibility_song_ticks == 0)) {
        player.invulnerability = 0;
        player.invincibility_song_ticks = 0;
        player.invincibility_song_active = false;
        player.visible = true;
        game.events.items.push_back({EventType::invincibility_ended});
        return;
    }
    --player.invulnerability;
    player.visible = !player.visible;
}

} // namespace sml::powerup_detail
