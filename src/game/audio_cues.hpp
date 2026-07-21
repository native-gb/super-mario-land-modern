#pragma once

#include <cstdint>

namespace sml {

struct NoiseCueId {
    std::uint8_t value{};
    bool operator==(const NoiseCueId&) const = default;
};

struct PulseCueId {
    std::uint8_t value{};
    bool operator==(const PulseCueId&) const = default;
};

struct MusicCueId {
    std::uint8_t value{};
    bool operator==(const MusicCueId&) const = default;
};

namespace noise_cues {
inline constexpr NoiseCueId explosion{1};
inline constexpr NoiseCueId brick_break{2};
inline constexpr NoiseCueId ending_morph{3};
inline constexpr NoiseCueId dragon_fire{4};
} // namespace noise_cues

namespace pulse_cues {
inline constexpr PulseCueId scripted_lift{11};
} // namespace pulse_cues

namespace music_cues {
inline constexpr MusicCueId auxiliary_room{4};
inline constexpr MusicCueId scripted_boss{11};
} // namespace music_cues

enum class EndingEffect : std::uint8_t { explosion, morph_noise, gate_pulse };

} // namespace sml
