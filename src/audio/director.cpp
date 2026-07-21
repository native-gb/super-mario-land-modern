#include "audio/director.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sml::audio {
namespace {

constexpr double game_steps_per_second = 59.7275;
constexpr double normal_driver_rate = 64.0;
constexpr double under_100_driver_rate = 16'384.0 / 208.0;
constexpr double under_50_driver_rate = 16'384.0 / 176.0;

void choose_music(Director& director, std::uint8_t music) {
    if (music == director.selected_music)
        return;
    director.selected_music = music;
    set_music(director.driver, music);
}

std::uint8_t restored_level_music(const GameState& game) {
    if (game.player.invincibility_song_active)
        return 0x0C;
    return game.world.location == WorldLocation::auxiliary_room ? 4
                                                                : level_music(game.session.level);
}

void request(Director& director, EffectKind kind, std::uint8_t id = 0) {
    director.effects.push_back({kind, id});
}

void route_music_event(Director& director, const GameState& game, const GameEvent& event) {
    switch (event.type) {
    case EventType::title_entered:
    case EventType::demo_ended:
    case EventType::software_reset: choose_music(director, 0); return;
    case EventType::level_prepared: choose_music(director, 0); return;
    case EventType::level_started:
        choose_music(director, level_music(static_cast<std::uint8_t>(event.value)));
        return;
    case EventType::room_entered:
        choose_music(director, game.player.invincibility_song_active ? 0x0C : 4);
        return;
    case EventType::room_exited:
    case EventType::invincibility_ended: choose_music(director, restored_level_music(game)); return;
    case EventType::invincibility_started: choose_music(director, 0x0C); return;
    case EventType::player_died: choose_music(director, 2); return;
    case EventType::level_completed:
        if (game.vehicle.final_boss_defeated)
            choose_music(director, 0);
        return;
    case EventType::game_over: choose_music(director, 0x10); return;
    case EventType::bonus_started: choose_music(director, 9); return;
    case EventType::bonus_completed: choose_music(director, 0); return;
    case EventType::bonus_prize_awarded:
        choose_music(director, event.value == 0xE5 && game.player.form == PlayerForm::fire &&
                                       !game.rules.enhancements.duplicate_bonus_flower_reward
                                   ? 0x0E
                                   : 0x0D);
        return;
    case EventType::actor_music_requested:
        choose_music(director, static_cast<std::uint8_t>(event.value));
        return;
    case EventType::final_boss_defeated:
    case EventType::ending_started:
        if (game.ending.stage >= EndingStage::tatanga_dying)
            choose_music(director, 0);
        return;
    default: return;
    }
}

void route_ending_music(Director& director, EndingStage stage) {
    switch (stage) {
    case EndingStage::boss_gate_open:
    case EndingStage::tatanga_dying: choose_music(director, 0); return;
    case EndingStage::scroll_to_fake_daisy:
    case EndingStage::daisy_greeting: choose_music(director, 0x0F); return;
    case EndingStage::fake_daisy_morph: choose_music(director, 0x12); return;
    default: return;
    }
}

double driver_rate(const GameState& game) {
    if (game.phase != GamePhase::playing)
        return normal_driver_rate;
    switch (game.session.timer_warning) {
    case TimerWarning::under_100: return under_100_driver_rate;
    case TimerWarning::under_50:
    case TimerWarning::expired: return under_50_driver_rate;
    case TimerWarning::timeout: return normal_driver_rate;
    case TimerWarning::none: return normal_driver_rate;
    }
    return normal_driver_rate;
}

} // namespace

std::uint8_t level_music(std::uint8_t level) {
    constexpr std::array<std::uint8_t, 12> music{{7, 7, 3, 8, 8, 5, 7, 3, 3, 6, 6, 5}};
    return level < music.size() ? music[level] : 0;
}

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
            choose_music(director, restored_level_music(game));
        else if (game.phase == GamePhase::game_over)
            choose_music(director, 0x10);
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
        route_music_event(director, game, event);
        switch (event.type) {
        case EventType::pause_changed:
            if (event.value != 0)
                pause_music(director.driver);
            else
                unpause_music(director.driver);
            break;
        case EventType::player_jumped:
            jump = true;
            request(director, EffectKind::square, 1);
            break;
        case EventType::superball_fired:
        case EventType::vehicle_shot_fired:
            superball = true;
            request(director, EffectKind::square, 2);
            break;
        case EventType::player_stomped:
            stomp = true;
            request(director, EffectKind::square, 3);
            break;
        case EventType::coin_collected:
            coin = true;
            request(director, EffectKind::square, 5);
            break;
        case EventType::player_damaged:
        case EventType::player_died:
            damage = true;
            request(director, EffectKind::square, 6);
            break;
        case EventType::block_hit:
            bump = true;
            request(director, EffectKind::square, 7);
            break;
        case EventType::block_broken:
            brick = true;
            request(director, EffectKind::noise, 2);
            break;
        case EventType::explosion_requested:
            explosion = true;
            request(director, EffectKind::noise, 1);
            break;
        case EventType::boss_hit:
            boss = true;
            request(director, EffectKind::wave);
            break;
        case EventType::vehicle_boss_hit:
            // Vehicle bosses also emit the cross-controller boss_hit fact.
            break;
        case EventType::power_up_collected:
            one_up = event.value == 0x2B;
            grow = event.value == 0x29 || event.value == 0x2E;
            if (one_up)
                request(director, EffectKind::square, 8);
            else if (grow)
                request(director, EffectKind::square, 4);
            break;
        case EventType::actor_noise_requested:
            raw_noise = static_cast<std::uint8_t>(event.value);
            request(director, EffectKind::noise, raw_noise);
            break;
        case EventType::actor_pulse_requested:
            raw_square = static_cast<std::uint8_t>(event.value);
            request(director, EffectKind::square, raw_square);
            break;
        case EventType::ending_effect_requested:
            if (event.value == 0x0B)
                raw_square = 0x0B;
            else if (event.value == 3)
                raw_noise = 3;
            else if (event.value == 1)
                explosion = true;
            if (event.value == 0x0B)
                request(director, EffectKind::square, 0x0B);
            else if (event.value == 3)
                request(director, EffectKind::noise, 3);
            else if (event.value == 1)
                request(director, EffectKind::noise, 1);
            break;
        case EventType::ending_stage_changed:
            route_ending_music(director, static_cast<EndingStage>(event.value));
            break;
        default: break;
        }
    }

    // Life increases not already identified by a collection are the original
    // 100-coin and bonus-game one-up sound requests.
    if (director.have_snapshot && game.session.lives > director.previous_lives && !one_up) {
        one_up = true;
        request(director, EffectKind::square, 8);
    }
    if (director.previous_bonus == BonusStage::walking && game.bonus.stage == BonusStage::walking &&
        director.selected_music == 9)
        choose_music(director, 0x0A);
    if (director.previous_bonus == BonusStage::setup && game.bonus.stage == BonusStage::draw)
        choose_music(director, 9);
    if (director.previous_phase == GamePhase::level_complete &&
        game.phase == GamePhase::level_complete &&
        game.completion.stage <= CompletionStage::delay && !game.vehicle.final_boss_defeated &&
        director.selected_music != 1) {
        choose_music(director, 1);
    }
    if (director.previous_bonus_prize == 0x10 && game.bonus.prize_state == 0x11 && !grow) {
        grow = true;
        request(director, EffectKind::square, 4);
    }
    if (game.ending.stage == EndingStage::hangar_flight && director.driver.active_music == 0)
        choose_music(director, 0x11);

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

    director.driver_fraction += driver_rate(game) / game_steps_per_second;
    director.driver_steps = std::max(1, static_cast<int>(std::floor(director.driver_fraction)));
    director.driver_fraction -= static_cast<double>(director.driver_steps);
    director.previous_phase = game.phase;
    director.previous_bonus = game.bonus.stage;
    director.previous_bonus_prize = game.bonus.prize_state;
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
