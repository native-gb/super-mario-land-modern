#pragma once

#include "audio/director.hpp"
#include "gb_audio/game_boy_audio.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sml::audio {

struct PolyphonicVoice {
    bool active{};
    EffectKind kind{EffectKind::square};
    Driver driver;
    gb_audio::Synth synth;
    std::vector<float> samples;
};

// SDL ownership and synthesis state remain transparent like the other host
// domains. Operations below maintain the invariants; there is no hidden app.
struct Output {
    ~Output();

    Output() = default;
    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    bool initialize(const content::AudioCatalog& catalog);
    bool resume();
    void shutdown();
    void reset();
    void step(const GameState& game, std::uint8_t divider_sample, bool submit = true);
    void set_volume(float music, float effects);

    bool available() const;
    int queued_bytes() const;
    std::size_t polyphonic_voice_count() const;
    std::array<float, 4> music_meters() const;
    std::array<float, 4> effect_meters() const;
    void audition_music(std::uint8_t id);
    void audition_square(std::uint8_t id);
    void audition_noise(std::uint8_t id);
    void audition_wave();
    const Director& director() const;

    // Polyphonic effect and mixing operations.
    void start_polyphonic(const EffectRequest& request);
    void advance_polyphonic(std::uint8_t divider_sample);
    void clear_polyphonic();
    void update_mix_states();
    void render(bool submit);

    static constexpr int sample_rate = 48'000;
    static constexpr double game_steps_per_second = 59.7275;

    // Device and decoded-content ownership.
    const content::AudioCatalog* catalog_{};
    SDL_AudioStream* stream_{};
    bool owns_audio_{};

    // Cartridge audio director and synth state.
    Director director_;
    gb_audio::Synth music_synth_;
    gb_audio::Synth effect_synth_;
    gb_audio::State music_state_;
    gb_audio::State effect_state_;
    std::array<PolyphonicVoice, 32> polyphonic_voices_;
    std::size_t next_polyphonic_voice_{};

    // Per-step sample buffers and user mix policy.
    std::vector<float> music_samples_;
    std::vector<float> effect_samples_;
    std::vector<float> mixed_samples_;
    double sample_fraction_{};
    float music_volume_{0.8F};
    float effect_volume_{0.9F};
    bool polyphonic_{};
};

} // namespace sml::audio
