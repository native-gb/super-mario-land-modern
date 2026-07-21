#include "audio/output.hpp"

#include <algorithm>
#include <cmath>

namespace sml::audio {
namespace {

std::size_t effect_voice(EffectKind kind) {
    switch (kind) {
    case EffectKind::square: return 0;
    case EffectKind::wave: return 2;
    case EffectKind::noise: return 3;
    }
    return 0;
}

bool effect_active(const Driver& driver, EffectKind kind) {
    switch (kind) {
    case EffectKind::square: return driver.square_effect.id != 0;
    case EffectKind::wave: return driver.wave_effect.id != 0;
    case EffectKind::noise: return driver.noise_effect.id != 0;
    }
    return false;
}

void trigger(Driver& driver, const EffectRequest& request) {
    switch (request.kind) {
    case EffectKind::square: trigger_square_effect(driver, request.id); return;
    case EffectKind::noise: trigger_noise_effect(driver, request.id); return;
    case EffectKind::wave: trigger_wave_effect(driver); return;
    }
}

gb_audio::State isolated_effect(const Driver& driver, EffectKind kind) {
    gb_audio::State state;
    state.master_volume = driver.output.master_volume;
    state.stereo_mask = driver.output.stereo_mask;
    const std::size_t index = effect_voice(kind);
    state.voices[index] = driver.output.voices[index];
    return state;
}

} // namespace

void Output::start_polyphonic(const EffectRequest& request) {
    if (catalog_ == nullptr)
        return;
    auto slot = std::ranges::find_if(polyphonic_voices_,
                                     [](const PolyphonicVoice& voice) { return !voice.active; });
    if (slot == polyphonic_voices_.end()) {
        slot = polyphonic_voices_.begin() + static_cast<std::ptrdiff_t>(next_polyphonic_voice_);
        next_polyphonic_voice_ = (next_polyphonic_voice_ + 1U) % polyphonic_voices_.size();
    }
    slot->active = false;
    slot->kind = request.kind;
    attach_driver(slot->driver, *catalog_);
    slot->synth.reset(sample_rate);
    slot->samples.clear();
    trigger(slot->driver, request);
    slot->active = true;
}

void Output::advance_polyphonic(std::uint8_t divider_sample) {
    for (PolyphonicVoice& voice : polyphonic_voices_) {
        if (!voice.active)
            continue;
        for (int step = 0; step < director_.driver_steps; ++step) {
            step_driver(voice.driver, static_cast<std::uint8_t>(divider_sample + step));
        }
        if (!effect_active(voice.driver, voice.kind))
            voice.active = false;
    }
}

void Output::clear_polyphonic() {
    for (PolyphonicVoice& voice : polyphonic_voices_) {
        voice.active = false;
        voice.driver = {};
        voice.samples.clear();
    }
    next_polyphonic_voice_ = 0;
}

void Output::update_mix_states() {
    const Driver& driver = director_.driver;
    music_state_ = driver.output;
    effect_state_ = {};
    effect_state_.master_volume = driver.output.master_volume;
    effect_state_.stereo_mask = driver.output.stereo_mask;

    // Driver locks determine whether a physical channel belongs to music or
    // an original effect for this sample interval.
    for (std::size_t index = 0; index < music_state_.voices.size(); ++index) {
        if (driver.paused || driver.music[index].locked)
            music_state_.voices[index].active = false;
    }
    if (driver.paused) {
        effect_state_.voices[1] = driver.output.voices[1];
    } else if (!polyphonic_) {
        if (driver.square_effect.id != 0)
            effect_state_.voices[0] = driver.output.voices[0];
        if (driver.wave_effect.id != 0)
            effect_state_.voices[2] = driver.output.voices[2];
        if (driver.noise_effect.id != 0)
            effect_state_.voices[3] = driver.output.voices[3];
    }
}

void Output::render(bool submit) {
    sample_fraction_ += static_cast<double>(sample_rate) / game_steps_per_second;
    const int frames = static_cast<int>(sample_fraction_);
    sample_fraction_ -= static_cast<double>(frames);
    const std::size_t sample_count = static_cast<std::size_t>(frames) * 2U;
    music_samples_.assign(sample_count, 0.0F);
    effect_samples_.assign(sample_count, 0.0F);
    mixed_samples_.resize(sample_count);
    music_synth_.render(music_state_, music_samples_);
    effect_synth_.render(effect_state_, effect_samples_);

    const std::size_t voices = polyphonic_voice_count();
    const float polyphonic_gain =
        voices == 0 ? 0.0F : 0.70F / std::sqrt(static_cast<float>(voices));
    for (PolyphonicVoice& voice : polyphonic_voices_) {
        if (!voice.active)
            continue;
        voice.samples.assign(sample_count, 0.0F);
        const gb_audio::State state = isolated_effect(voice.driver, voice.kind);
        voice.synth.render(state, voice.samples);
    }
    for (std::size_t index = 0; index < sample_count; ++index) {
        float effects = effect_samples_[index];
        for (const PolyphonicVoice& voice : polyphonic_voices_) {
            if (voice.active)
                effects += voice.samples[index] * polyphonic_gain;
        }
        mixed_samples_[index] = std::clamp(
            music_samples_[index] * music_volume_ + effects * effect_volume_, -1.0F, 1.0F);
    }
    if (submit) {
        (void)SDL_PutAudioStreamData(stream_, mixed_samples_.data(),
                                     static_cast<int>(sample_count * sizeof(float)));
    }
}

} // namespace sml::audio
