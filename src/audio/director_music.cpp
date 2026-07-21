#include "audio/director_internal.hpp"

#include <array>

namespace sml::audio::director_detail {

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

void request(Director& director, EffectKind kind, std::uint8_t id) {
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
        choose_music(director, event.bonus_prize == BonusPrize::flower &&
                                       game.player.form == PlayerForm::fire &&
                                       !game.rules.enhancements.duplicate_bonus_flower_reward
                                   ? 0x0E
                                   : 0x0D);
        return;
    case EventType::actor_music_requested: choose_music(director, event.music_cue.value); return;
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

} // namespace sml::audio::director_detail

namespace sml::audio {

std::uint8_t level_music(std::uint8_t level) {
    constexpr std::array<std::uint8_t, 12> music{{7, 7, 3, 8, 8, 5, 7, 3, 3, 6, 6, 5}};
    return level < music.size() ? music[level] : 0;
}

} // namespace sml::audio
