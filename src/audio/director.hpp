#pragma once

#include "audio/driver.hpp"
#include "game/state.hpp"

#include <cstdint>
#include <vector>

namespace sml::audio {

enum class EffectKind : std::uint8_t { square, noise, wave };

struct EffectRequest {
    EffectKind kind{EffectKind::square};
    std::uint8_t id{};
};

struct Director {
    Driver driver;
    std::vector<EffectRequest> effects;
    std::uint8_t selected_music{};
    GamePhase previous_phase{GamePhase::boot};
    BonusStage previous_bonus{BonusStage::none};
    BonusAwardStage previous_bonus_award{BonusAwardStage::none};
    std::uint8_t previous_flower_animation_step{};
    EndingStage previous_ending{EndingStage::none};
    std::uint8_t previous_lives{};
    bool previous_polyphonic{};
    bool have_snapshot{};
    double driver_fraction{};
    int driver_steps{1};
};

void attach_director(Director& director, const content::AudioCatalog& catalog);
void reset_director(Director& director);
void direct_audio(Director& director, const GameState& game);
void advance_director(Director& director, std::uint8_t divider_sample = 1);
std::uint8_t level_music(std::uint8_t level);

} // namespace sml::audio
