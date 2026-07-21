#pragma once

#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

enum class MusicCommandType : std::uint8_t { note, duration, instrument };

struct MusicCommand {
    MusicCommandType type{MusicCommandType::note};
    std::uint8_t value{};
    std::array<std::uint8_t, 3> instrument{};
    std::uint8_t wave_index{};
    RomSpan source;
};

struct MusicSection {
    std::uint16_t address{};
    std::vector<MusicCommand> commands;
    Provenance source;
};

struct MusicChannel {
    std::uint16_t list_address{};
    std::uint16_t loop_address{};
    std::vector<MusicSection> sections;
    Provenance source;
};

struct Song {
    std::uint8_t id{};
    std::uint16_t note_lengths_address{};
    std::array<std::uint8_t, 16> note_lengths{};
    std::array<std::uint8_t, 4> stereo{};
    std::array<MusicChannel, 4> channels;
    Provenance source;
};

struct EffectDefinition {
    std::uint8_t id{};
    std::array<std::uint8_t, 5> registers{};
    std::uint8_t register_count{};
    std::vector<std::array<std::uint8_t, 5>> stages;
    std::vector<std::uint8_t> modulation;
    Provenance source;
};

struct WaveEffectDefinition {
    std::array<std::uint8_t, 5> registers{};
    std::array<std::uint8_t, 16> wave{};
    std::uint8_t duration{};
    Provenance source;
};

struct AudioCatalog {
    std::array<Song, 19> songs;
    std::array<std::uint16_t, 73> pitches{};
    std::array<std::uint8_t, 55> vibrato{};
    std::array<std::uint8_t, 21> noise_notes{};
    std::array<std::array<std::uint8_t, 16>, 4> waves{};
    std::array<EffectDefinition, 11> square_effects;
    std::array<EffectDefinition, 4> noise_effects;
    WaveEffectDefinition wave_effect;
    Provenance shared_source;
};

bool decode_audio(const Rom& rom, AudioCatalog& result, std::string& error);

} // namespace sml::content
