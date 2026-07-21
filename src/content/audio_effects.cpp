#include "content/audio_internal.hpp"

#include <utility>

namespace sml::content::audio_detail {
namespace {

bool terminated_bytes(const Rom& rom, std::uint16_t address, std::size_t maximum,
                      std::vector<std::uint8_t>& result, RomSpan& source, std::string& error) {
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    for (std::size_t index = 0; index < maximum; ++index) {
        std::uint8_t value = 0;
        if (!byte(rom, static_cast<std::uint16_t>(address + index), value, error))
            return false;
        if (value == 0) {
            source = {begin, begin + index + 1U};
            return true;
        }
        result.push_back(value);
    }
    error = "effect modulation data lacks its terminator";
    return false;
}

bool square_stage(const Rom& rom, std::uint16_t address, std::array<std::uint8_t, 5>& result,
                  std::string& error) {
    return copy_bytes(rom, address, result, error);
}

bool append_span(std::uint16_t address, std::size_t size, Provenance& source, std::string& error) {
    std::size_t begin = 0;
    if (!offset(address, begin, error))
        return false;
    source.spans.push_back({begin, begin + size});
    return true;
}

} // namespace

bool decode_effects(const Rom& rom, AudioCatalog& decoded, std::string& error) {
    for (std::size_t index = 0; index < decoded.square_effects.size(); ++index) {
        EffectDefinition effect;
        effect.id = static_cast<std::uint8_t>(index + 1U);
        effect.register_count = 5;
        if (!copy_bytes(rom, square_data[index], effect.registers, error))
            return false;
        std::size_t begin = 0;
        if (!offset(square_data[index], begin, error))
            return false;
        effect.source = provenance("square-effect-" + std::to_string(index + 1U),
                                   {begin, begin + 5U}, "sml-effect-registers", 5, 5);
        decoded.square_effects[index] = effect;
    }
    if (!square_stage(rom, 0x6838, decoded.square_effects[2].stages.emplace_back(), error) ||
        !append_span(0x6838, 5, decoded.square_effects[2].source, error) ||
        !square_stage(rom, 0x680E, decoded.square_effects[4].stages.emplace_back(), error) ||
        !append_span(0x680E, 5, decoded.square_effects[4].source, error)) {
        return false;
    }
    constexpr std::array<std::uint16_t, 5> one_up_stages{{
        0x68FD,
        0x6902,
        0x6907,
        0x690C,
        0x6911,
    }};
    for (const std::uint16_t address : one_up_stages) {
        if (!square_stage(rom, address, decoded.square_effects[7].stages.emplace_back(), error))
            return false;
        if (!append_span(address, 5, decoded.square_effects[7].source, error))
            return false;
    }
    RomSpan injury_source;
    if (!terminated_bytes(rom, 0x68B6, 32, decoded.square_effects[5].modulation, injury_source,
                          error)) {
        return false;
    }
    decoded.square_effects[5].source.spans.push_back(injury_source);
    for (std::size_t index = 0; index < decoded.noise_effects.size(); ++index) {
        EffectDefinition effect;
        effect.id = static_cast<std::uint8_t>(index + 1U);
        effect.register_count = 4;
        for (std::size_t value = 0; value < 4U; ++value) {
            if (!byte(rom, static_cast<std::uint16_t>(noise_data[index] + value),
                      effect.registers[value], error))
                return false;
        }
        std::size_t begin = 0;
        if (!offset(noise_data[index], begin, error))
            return false;
        effect.source = provenance("noise-effect-" + std::to_string(index + 1U),
                                   {begin, begin + 4U}, "sml-effect-registers", 4, 4);
        decoded.noise_effects[index] = effect;
    }
    RomSpan death_source;
    if (!terminated_bytes(rom, 0x696A, 64, decoded.noise_effects[2].modulation, death_source,
                          error)) {
        return false;
    }
    decoded.noise_effects[2].source.spans.push_back(death_source);
    decoded.wave_effect.registers = {0x80, 0x3A, 0x20, 0xB0, 0xC6};
    decoded.wave_effect.wave = decoded.waves[3];
    decoded.wave_effect.duration = 0x1E;
    decoded.wave_effect.source = provenance(
        "boss-cry-wave-effect", {{0xE705, 0xE70A}, {0xEF4B, 0xEF5B}}, "sml-wave-effect", 21, 21);
    decoded.shared_source =
        provenance("audio-shared-tables",
                   {{0xEE3D, 0xEE74}, {0xEE74, 0xEF06}, {0xEF06, 0xEF1B}, {0xEF1B, 0xEF5B}},
                   "sml-audio-tables", 4, 4);
    return true;
}

} // namespace sml::content::audio_detail
