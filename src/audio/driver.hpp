#pragma once

#include "content/audio.hpp"
#include "gb_audio/game_boy_audio.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace sml::audio {

struct MusicChannelState {
    bool active{};
    bool resting{true};
    bool locked{};
    std::uint8_t note{};
    std::uint8_t timer{1};
    std::uint8_t duration{1};
    std::uint8_t vibrato_counter{};
    std::uint16_t base_period{};
    std::array<std::uint8_t, 3> instrument{};
    std::uint8_t wave_index{};
    std::size_t section{};
    std::size_t command{};
};

struct EffectState {
    std::uint8_t id{};
    std::uint8_t elapsed{};
    std::uint8_t interval{};
    std::uint8_t stage{};
    std::uint8_t auxiliary{};
};

struct Driver {
    const content::AudioCatalog* catalog{};
    gb_audio::State output;
    std::array<MusicChannelState, 4> music{};
    std::uint8_t requested_music{};
    std::uint8_t active_music{};
    std::uint8_t pan_mode{1};
    std::uint8_t pan_interval{};
    std::uint8_t pan_mask_one{0xFF};
    std::uint8_t pan_mask_two{0xFF};
    std::uint8_t pan_timer{};
    std::uint8_t pan_counter{};
    EffectState square_effect;
    EffectState noise_effect;
    EffectState wave_effect;
    std::uint8_t pending_square_effect{};
    std::uint8_t pending_noise_effect{};
    bool pending_wave_effect{};
    bool pause_requested{};
    bool unpause_requested{};
    bool paused{};
    std::uint8_t pause_timer{};
};

void attach_driver(Driver& driver, const content::AudioCatalog& catalog);
void reset_driver(Driver& driver);
void set_music(Driver& driver, std::uint8_t music_id);
void trigger_square_effect(Driver& driver, std::uint8_t effect_id);
void trigger_noise_effect(Driver& driver, std::uint8_t effect_id);
void trigger_wave_effect(Driver& driver);
void clear_effects(Driver& driver);
void pause_music(Driver& driver);
void unpause_music(Driver& driver);
void step_driver(Driver& driver, std::uint8_t divider_sample = 1);

// Music and effects are split only to keep each implementation cohesive.
void start_music(Driver& driver, std::uint8_t music_id);
void stop_music(Driver& driver);
void step_music(Driver& driver);
void update_stereo(Driver& driver);
void step_effects(Driver& driver, std::uint8_t divider_sample);
void stop_square_effect(Driver& driver);
void stop_noise_effect(Driver& driver);
void stop_wave_effect(Driver& driver);

} // namespace sml::audio
