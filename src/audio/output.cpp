#include "audio/output.hpp"

#include <algorithm>

namespace sml::audio {

Output::~Output() {
    shutdown();
}

bool Output::initialize(const content::AudioCatalog& catalog) {
    shutdown();
    catalog_ = &catalog;
    attach_director(director_, catalog);
    music_synth_.reset(sample_rate);
    effect_synth_.reset(sample_rate);
    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            shutdown();
            return false;
        }
        owns_audio_ = true;
    }

    // A single floating-point stream receives the independently scaled music
    // and effect synths after native four-channel ownership is resolved.
    const SDL_AudioSpec specification{SDL_AUDIO_F32, 2, sample_rate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &specification, nullptr,
                                        nullptr);
    if (stream_ == nullptr || !SDL_ResumeAudioStreamDevice(stream_)) {
        shutdown();
        return false;
    }
    music_samples_.reserve(2048);
    effect_samples_.reserve(2048);
    mixed_samples_.reserve(2048);
    return true;
}

bool Output::resume() {
    return stream_ != nullptr && SDL_ResumeAudioStreamDevice(stream_);
}

void Output::shutdown() {
    if (stream_ != nullptr)
        SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
    if (owns_audio_)
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    owns_audio_ = false;
    catalog_ = nullptr;
    director_ = {};
    music_state_ = {};
    effect_state_ = {};
    clear_polyphonic();
    sample_fraction_ = 0.0;
    polyphonic_ = false;
}

void Output::reset() {
    if (catalog_ != nullptr)
        attach_director(director_, *catalog_);
    if (stream_ != nullptr)
        (void)SDL_ClearAudioStream(stream_);
    music_synth_.reset(sample_rate);
    effect_synth_.reset(sample_rate);
    music_state_ = {};
    effect_state_ = {};
    clear_polyphonic();
    sample_fraction_ = 0.0;
}

void Output::step(const GameState& game, std::uint8_t divider_sample, bool submit) {
    if (catalog_ == nullptr)
        return;
    direct_audio(director_, game);
    const bool requested_polyphony = game.rules.enhancements.polyphonic_effects;
    if (requested_polyphony != polyphonic_) {
        clear_polyphonic();
        polyphonic_ = requested_polyphony;
    }
    if (game.paused)
        clear_polyphonic();
    if (polyphonic_) {
        for (const EffectRequest& request : director_.effects)
            start_polyphonic(request);
    }

    // Every independent effect receives the same 64 Hz-derived driver count
    // as the original driver before this game step is synthesized.
    advance_director(director_, divider_sample);
    if (polyphonic_)
        advance_polyphonic(divider_sample);
    update_mix_states();
    render(submit && stream_ != nullptr);
}

void Output::set_volume(float music, float effects) {
    music_volume_ = std::clamp(music, 0.0F, 1.0F);
    effect_volume_ = std::clamp(effects, 0.0F, 1.0F);
}

bool Output::available() const {
    return stream_ != nullptr;
}

int Output::queued_bytes() const {
    return stream_ == nullptr ? 0 : SDL_GetAudioStreamQueued(stream_);
}

std::size_t Output::polyphonic_voice_count() const {
    return static_cast<std::size_t>(std::ranges::count_if(
        polyphonic_voices_, [](const PolyphonicVoice& voice) { return voice.active; }));
}

std::array<float, 4> Output::music_meters() const {
    return {music_synth_.channel_meter(gb_audio::Channel::Pulse1),
            music_synth_.channel_meter(gb_audio::Channel::Pulse2),
            music_synth_.channel_meter(gb_audio::Channel::Wave),
            music_synth_.channel_meter(gb_audio::Channel::Noise)};
}

std::array<float, 4> Output::effect_meters() const {
    std::array meters{effect_synth_.channel_meter(gb_audio::Channel::Pulse1),
                      effect_synth_.channel_meter(gb_audio::Channel::Pulse2),
                      effect_synth_.channel_meter(gb_audio::Channel::Wave),
                      effect_synth_.channel_meter(gb_audio::Channel::Noise)};
    for (const PolyphonicVoice& voice : polyphonic_voices_) {
        if (!voice.active)
            continue;
        meters[0] = std::max(meters[0], voice.synth.channel_meter(gb_audio::Channel::Pulse1));
        meters[1] = std::max(meters[1], voice.synth.channel_meter(gb_audio::Channel::Pulse2));
        meters[2] = std::max(meters[2], voice.synth.channel_meter(gb_audio::Channel::Wave));
        meters[3] = std::max(meters[3], voice.synth.channel_meter(gb_audio::Channel::Noise));
    }
    return meters;
}

void Output::audition_music(std::uint8_t id) {
    director_.selected_music = id;
    set_music(director_.driver, id);
}

void Output::audition_square(std::uint8_t id) {
    trigger_square_effect(director_.driver, id);
}

void Output::audition_noise(std::uint8_t id) {
    trigger_noise_effect(director_.driver, id);
}

void Output::audition_wave() {
    trigger_wave_effect(director_.driver);
}

const Director& Output::director() const {
    return director_;
}

} // namespace sml::audio
