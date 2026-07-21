#include "audio/driver.hpp"

namespace sml::audio {
namespace {

bool square_blocked(const Driver& driver, std::uint8_t request) {
    const std::uint8_t current = driver.square_effect.id;
    if (request == 1 || request == 2)
        return current == 3 || current == 4 || current == 5 || current == 6 || current == 8 ||
               current == 11;
    if (request == 3 || request == 7 || request == 9)
        return current == 4 || current == 5 || current == 6 || current == 8 || current == 11;
    if (request == 5)
        return current == 4 || current == 6 || current == 8 || current == 11;
    return request == 6 && current == 8;
}

void load_square(Driver& driver, const std::array<std::uint8_t, 5>& registers) {
    gb_audio::Voice& voice = driver.output.voices[0];
    voice.registers = registers;
    voice.active = true;
    ++voice.trigger_id;
}

void load_noise(Driver& driver, const content::EffectDefinition& definition) {
    gb_audio::Voice& voice = driver.output.voices[3];
    voice.registers = definition.registers;
    voice.active = true;
    ++voice.trigger_id;
}

void start_square(Driver& driver, std::uint8_t id) {
    if (driver.catalog == nullptr || id == 0 || id > driver.catalog->square_effects.size() ||
        square_blocked(driver, id)) {
        return;
    }
    driver.square_effect = {.id = id};
    constexpr std::array<std::uint8_t, 11> intervals{
        0x10, 0x03, 0x08, 0x05, 0x04, 0x06, 0x08, 0x06, 0x0E, 0x03, 0x05,
    };
    driver.square_effect.interval = intervals[static_cast<std::size_t>(id - 1U)];
    if (id == 4)
        driver.square_effect.auxiliary = 0x10;
    else if (id == 11)
        driver.square_effect.auxiliary = 0x60;
    driver.music[0].locked = true;
    load_square(driver,
                driver.catalog->square_effects[static_cast<std::size_t>(id - 1U)].registers);
}

void start_noise(Driver& driver, std::uint8_t id) {
    if (driver.catalog == nullptr || id == 0 || id > driver.catalog->noise_effects.size())
        return;
    if ((id == 2 || id == 3) && driver.noise_effect.id == 1)
        return;
    constexpr std::array<std::uint8_t, 4> intervals{0x30, 0x15, 0x06, 0x16};
    driver.noise_effect = {
        .id = id,
        .interval = intervals[static_cast<std::size_t>(id - 1U)],
    };
    driver.music[3].locked = true;
    load_noise(driver, driver.catalog->noise_effects[static_cast<std::size_t>(id - 1U)]);
}

void start_wave(Driver& driver, std::uint8_t divider_sample) {
    if (driver.catalog == nullptr)
        return;
    driver.wave_effect = {
        .id = 1,
        .auxiliary = static_cast<std::uint8_t>(0xD0U + (divider_sample & 0x1FU)),
    };
    driver.music[2].locked = true;
    gb_audio::Voice& voice = driver.output.voices[2];
    voice.wave_ram = driver.catalog->wave_effect.wave;
    voice.registers = driver.catalog->wave_effect.registers;
    voice.active = true;
    ++voice.trigger_id;
}

void step_square(Driver& driver) {
    EffectState& effect = driver.square_effect;
    if (effect.id == 0 || driver.catalog == nullptr)
        return;
    ++effect.elapsed;
    gb_audio::Voice& voice = driver.output.voices[0];
    const content::EffectDefinition& definition =
        driver.catalog->square_effects[static_cast<std::size_t>(effect.id - 1U)];
    switch (effect.id) {
    case 1: {
        if (effect.elapsed >= effect.interval) {
            stop_square_effect(driver);
            return;
        }
        std::uint16_t period = static_cast<std::uint16_t>(
            voice.registers[3] | (static_cast<std::uint16_t>(voice.registers[4] & 7U) << 8U));
        period = static_cast<std::uint16_t>((period + 0x0FU) & 0x07FFU);
        voice.registers[3] = static_cast<std::uint8_t>(period & 0xFFU);
        voice.registers[4] = static_cast<std::uint8_t>(period >> 8U);
        return;
    }
    case 3:
        if (effect.elapsed < effect.interval)
            return;
        effect.elapsed = 0;
        if (effect.stage++ == 0 && !definition.stages.empty()) {
            load_square(driver, definition.stages[0]);
            return;
        }
        stop_square_effect(driver);
        return;
    case 4:
    case 11:
        if (effect.elapsed < effect.interval)
            return;
        effect.elapsed = 0;
        effect.auxiliary = static_cast<std::uint8_t>(effect.auxiliary + 0x10U);
        if (effect.auxiliary == 0xE0) {
            stop_square_effect(driver);
            return;
        }
        voice.registers[3] = effect.auxiliary;
        voice.registers[4] = 0x86;
        ++voice.trigger_id;
        return;
    case 5:
        if (effect.elapsed == 4 && !definition.stages.empty())
            load_square(driver, definition.stages[0]);
        if (effect.elapsed >= 0x18)
            stop_square_effect(driver);
        return;
    case 6:
        if (effect.elapsed < effect.interval)
            return;
        effect.elapsed = 0;
        if (effect.stage >= definition.modulation.size()) {
            stop_square_effect(driver);
            return;
        }
        voice.registers[2] = definition.modulation[effect.stage++];
        voice.registers[4] = 0x87;
        ++voice.trigger_id;
        return;
    case 8:
        if (effect.elapsed < effect.interval)
            return;
        effect.elapsed = 0;
        if (effect.stage >= definition.stages.size()) {
            stop_square_effect(driver);
            return;
        }
        load_square(driver, definition.stages[effect.stage++]);
        return;
    default:
        if (effect.elapsed >= effect.interval)
            stop_square_effect(driver);
        return;
    }
}

void step_noise(Driver& driver) {
    EffectState& effect = driver.noise_effect;
    if (effect.id == 0 || driver.catalog == nullptr)
        return;
    ++effect.elapsed;
    if (effect.id != 3) {
        if (effect.elapsed >= effect.interval)
            stop_noise_effect(driver);
        return;
    }
    if (effect.elapsed < effect.interval)
        return;
    effect.elapsed = 0;
    const auto& modulation = driver.catalog->noise_effects[2].modulation;
    if (effect.stage >= modulation.size()) {
        stop_noise_effect(driver);
        return;
    }
    driver.output.voices[3].registers[2] = modulation[effect.stage++];
}

void step_wave(Driver& driver, std::uint8_t divider_sample) {
    EffectState& effect = driver.wave_effect;
    if (effect.id == 0 || driver.catalog == nullptr)
        return;
    ++effect.elapsed;
    if (effect.elapsed < 0x0E) {
        effect.auxiliary = static_cast<std::uint8_t>(effect.auxiliary + 2U);
    } else if (effect.elapsed == driver.catalog->wave_effect.duration) {
        stop_wave_effect(driver);
        return;
    } else {
        effect.auxiliary = static_cast<std::uint8_t>(effect.auxiliary - 3U);
    }
    driver.output.voices[2].registers[3] =
        static_cast<std::uint8_t>((effect.auxiliary & 0xF8U) | (divider_sample & 7U));
}

} // namespace

void step_effects(Driver& driver, std::uint8_t divider_sample) {
    if (driver.pending_square_effect != 0) {
        const std::uint8_t request = driver.pending_square_effect;
        driver.pending_square_effect = 0;
        start_square(driver, request);
    } else {
        step_square(driver);
    }
    if (driver.pending_noise_effect != 0) {
        const std::uint8_t request = driver.pending_noise_effect;
        driver.pending_noise_effect = 0;
        start_noise(driver, request);
    } else {
        step_noise(driver);
    }
    if (driver.pending_wave_effect) {
        driver.pending_wave_effect = false;
        start_wave(driver, divider_sample);
    } else {
        step_wave(driver, divider_sample);
    }
}

void stop_square_effect(Driver& driver) {
    if (driver.square_effect.id == 0)
        return;
    driver.square_effect = {};
    driver.output.voices[0].active = false;
    driver.music[0].locked = false;
}

void stop_noise_effect(Driver& driver) {
    if (driver.noise_effect.id == 0)
        return;
    driver.noise_effect = {};
    driver.output.voices[3].active = false;
    driver.music[3].locked = false;
}

void stop_wave_effect(Driver& driver) {
    if (driver.wave_effect.id == 0)
        return;
    driver.wave_effect = {};
    gb_audio::Voice& voice = driver.output.voices[2];
    voice.active = false;
    driver.music[2].locked = false;
    if (driver.catalog == nullptr)
        return;
    const std::size_t wave = driver.music[2].wave_index;
    if (wave < driver.catalog->waves.size())
        voice.wave_ram = driver.catalog->waves[wave];
}

} // namespace sml::audio
