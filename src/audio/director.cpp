#include "audio/director_internal.hpp"

#include <algorithm>
#include <cmath>

namespace sml::audio {

void attach_director(Director& director, const content::AudioCatalog& catalog) {
    director = {};
    attach_driver(director.driver, catalog);
}

void reset_director(Director& director) {
    const content::AudioCatalog* catalog = director.driver.catalog;
    director = {};
    if (catalog != nullptr)
        attach_driver(director.driver, *catalog);
}

void direct_audio(Director& director, const GameState& game) {
    director.effects.clear();
    if (director.driver.catalog == nullptr)
        return;

    // The first observation establishes audible state without inventing a
    // transition event. SML's title is silent; active levels select by index.
    if (!director.have_snapshot) {
        if (game.phase == GamePhase::playing)
            director_detail::choose_music(director, director_detail::restored_level_music(game));
        else if (game.phase == GamePhase::game_over)
            director_detail::choose_music(director, 0x10);
    }

    bool jump = false;
    bool superball = false;
    bool stomp = false;
    bool grow = false;
    bool coin = false;
    bool damage = false;
    bool bump = false;
    bool one_up = false;
    bool explosion = false;
    bool brick = false;
    bool boss = false;
    std::uint8_t raw_square = 0;
    std::uint8_t raw_noise = 0;
    for (const GameEvent& event : game.events.items) {
        director_detail::route_music_event(director, game, event);
        switch (event.type) {
        case EventType::pause_changed:
            if (event.value != 0)
                pause_music(director.driver);
            else
                unpause_music(director.driver);
            break;
        case EventType::player_jumped:
            jump = true;
            director_detail::request(director, EffectKind::square, 1);
            break;
        case EventType::superball_fired:
        case EventType::vehicle_shot_fired:
            superball = true;
            director_detail::request(director, EffectKind::square, 2);
            break;
        case EventType::player_stomped:
            stomp = true;
            director_detail::request(director, EffectKind::square, 3);
            break;
        case EventType::coin_collected:
            coin = true;
            director_detail::request(director, EffectKind::square, 5);
            break;
        case EventType::player_damaged:
        case EventType::player_died:
            damage = true;
            director_detail::request(director, EffectKind::square, 6);
            break;
        case EventType::block_hit:
            bump = true;
            director_detail::request(director, EffectKind::square, 7);
            break;
        case EventType::block_broken:
            brick = true;
            director_detail::request(director, EffectKind::noise, 2);
            break;
        case EventType::explosion_requested:
            explosion = true;
            director_detail::request(director, EffectKind::noise, 1);
            break;
        case EventType::boss_hit:
            boss = true;
            director_detail::request(director, EffectKind::wave);
            break;
        case EventType::vehicle_boss_hit:
            // Vehicle bosses also emit the cross-controller boss_hit fact.
            break;
        case EventType::power_up_collected:
            one_up = event.actor == ActorKind::heart;
            grow = event.actor == ActorKind::mushroom || event.actor == ActorKind::flower;
            if (one_up)
                director_detail::request(director, EffectKind::square, 8);
            else if (grow)
                director_detail::request(director, EffectKind::square, 4);
            break;
        case EventType::actor_noise_requested:
            raw_noise = event.noise_cue.value;
            director_detail::request(director, EffectKind::noise, raw_noise);
            break;
        case EventType::actor_pulse_requested:
            raw_square = event.pulse_cue.value;
            director_detail::request(director, EffectKind::square, raw_square);
            break;
        case EventType::ending_effect_requested:
            if (event.ending_effect == EndingEffect::gate_pulse) {
                raw_square = pulse_cues::scripted_lift.value;
                director_detail::request(director, EffectKind::square, raw_square);
            } else if (event.ending_effect == EndingEffect::morph_noise) {
                raw_noise = noise_cues::ending_morph.value;
                director_detail::request(director, EffectKind::noise, raw_noise);
            } else {
                explosion = true;
                director_detail::request(director, EffectKind::noise, noise_cues::explosion.value);
            }
            break;
        case EventType::ending_stage_changed:
            director_detail::route_ending_music(director, static_cast<EndingStage>(event.value));
            break;
        default: break;
        }
    }

    // Life increases not already identified by a collection are the original
    // 100-coin and bonus-game one-up sound requests.
    if (director.have_snapshot && game.session.lives > director.previous_lives && !one_up) {
        one_up = true;
        director_detail::request(director, EffectKind::square, 8);
    }
    if (director.previous_bonus == BonusStage::walking && game.bonus.stage == BonusStage::walking &&
        director.selected_music == 9)
        director_detail::choose_music(director, 0x0A);
    if (director.previous_bonus == BonusStage::setup && game.bonus.stage == BonusStage::draw)
        director_detail::choose_music(director, 9);
    if (director.previous_phase == GamePhase::level_complete &&
        game.phase == GamePhase::level_complete &&
        game.completion.stage <= CompletionStage::delay && !game.vehicle.final_boss_defeated &&
        director.selected_music != 1) {
        director_detail::choose_music(director, 1);
    }
    if (director.previous_bonus_award == BonusAwardStage::flower &&
        director.previous_flower_animation_step == 0 &&
        game.bonus.award_stage == BonusAwardStage::flower &&
        game.bonus.flower_animation_step == 1 && !grow) {
        grow = true;
        director_detail::request(director, EffectKind::square, 4);
    }
    if (game.ending.stage == EndingStage::hangar_flight && director.driver.active_music == 0)
        director_detail::choose_music(director, 0x11);

    // Original mode collapses simultaneous requests through the cartridge's
    // fixed square priority. Enhanced mode consumes the ordered list above.
    const bool polyphonic = game.rules.enhancements.polyphonic_effects;
    if (polyphonic != director.previous_polyphonic)
        clear_effects(director.driver);
    if (!polyphonic) {
        if (one_up)
            trigger_square_effect(director.driver, 8);
        else if (grow)
            trigger_square_effect(director.driver, 4);
        else if (damage)
            trigger_square_effect(director.driver, 6);
        else if (coin)
            trigger_square_effect(director.driver, 5);
        else if (stomp)
            trigger_square_effect(director.driver, 3);
        else if (bump)
            trigger_square_effect(director.driver, 7);
        else if (superball)
            trigger_square_effect(director.driver, 2);
        else if (jump)
            trigger_square_effect(director.driver, 1);
        if (brick)
            trigger_noise_effect(director.driver, 2);
        if (explosion)
            trigger_noise_effect(director.driver, 1);
        if (boss)
            trigger_wave_effect(director.driver);
        if (raw_noise != 0)
            trigger_noise_effect(director.driver, raw_noise);
        if (raw_square != 0)
            trigger_square_effect(director.driver, raw_square);
    }

    director.driver_fraction +=
        director_detail::driver_rate(game) / director_detail::game_steps_per_second;
    director.driver_steps = std::max(1, static_cast<int>(std::floor(director.driver_fraction)));
    director.driver_fraction -= static_cast<double>(director.driver_steps);
    director.previous_phase = game.phase;
    director.previous_bonus = game.bonus.stage;
    director.previous_bonus_award = game.bonus.award_stage;
    director.previous_flower_animation_step = game.bonus.flower_animation_step;
    director.previous_ending = game.ending.stage;
    director.previous_lives = game.session.lives;
    director.previous_polyphonic = polyphonic;
    director.have_snapshot = true;
}

void advance_director(Director& director, std::uint8_t divider_sample) {
    for (int step = 0; step < director.driver_steps; ++step)
        step_driver(director.driver, static_cast<std::uint8_t>(divider_sample + step));
}

} // namespace sml::audio
