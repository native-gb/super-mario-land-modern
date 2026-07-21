#include "audio/driver.hpp"

namespace sml::audio {

void attach_driver(Driver& driver, const content::AudioCatalog& catalog) {
    driver.catalog = &catalog;
    reset_driver(driver);
}

void reset_driver(Driver& driver) {
    const content::AudioCatalog* catalog = driver.catalog;
    driver = {};
    driver.catalog = catalog;
    driver.output.master_volume = 0x77;
    driver.output.stereo_mask = 0xFF;
    driver.pan_mode = 1;
    driver.pan_mask_one = 0xFF;
    driver.pan_mask_two = 0xFF;
}

void set_music(Driver& driver, std::uint8_t music_id) {
    driver.requested_music = music_id <= 19 ? music_id : 0;
}

void trigger_square_effect(Driver& driver, std::uint8_t effect_id) {
    if (effect_id > 0 && effect_id <= 11)
        driver.pending_square_effect = effect_id;
}

void trigger_noise_effect(Driver& driver, std::uint8_t effect_id) {
    if (effect_id > 0 && effect_id <= 4)
        driver.pending_noise_effect = effect_id;
}

void trigger_wave_effect(Driver& driver) {
    driver.pending_wave_effect = true;
}

void clear_effects(Driver& driver) {
    driver.pending_square_effect = 0;
    driver.pending_noise_effect = 0;
    driver.pending_wave_effect = false;
    stop_square_effect(driver);
    stop_noise_effect(driver);
    stop_wave_effect(driver);
}

void pause_music(Driver& driver) {
    driver.pause_requested = true;
}

void unpause_music(Driver& driver) {
    driver.unpause_requested = true;
}

void step_driver(Driver& driver, std::uint8_t divider_sample) {
    if (driver.catalog == nullptr)
        return;

    // Pausing silences the driver and starts the original four-note pulse-two
    // phrase. The final timer value deliberately holds until unpause.
    if (driver.pause_requested) {
        driver.pause_requested = false;
        driver.paused = true;
        driver.pause_timer = 0x30;
        driver.square_effect = {};
        driver.noise_effect = {};
        for (gb_audio::Voice& voice : driver.output.voices)
            voice.active = false;
        gb_audio::Voice& pulse = driver.output.voices[1];
        pulse.registers = {0, 0xB2, 0xE3, 0x83, 0xC7};
        pulse.active = true;
        ++pulse.trigger_id;
        return;
    }
    if (driver.unpause_requested) {
        driver.unpause_requested = false;
        driver.paused = false;
        driver.pause_timer = 0;
    }
    if (driver.paused) {
        if (driver.pause_timer > 0)
            --driver.pause_timer;
        gb_audio::Voice& pulse = driver.output.voices[1];
        if (driver.pause_timer == 0x28 || driver.pause_timer == 0x18) {
            pulse.registers = {0, 0xB2, 0xE3, 0xC1, 0xC7};
            ++pulse.trigger_id;
        } else if (driver.pause_timer == 0x20) {
            pulse.registers = {0, 0xB2, 0xE3, 0x83, 0xC7};
            ++pulse.trigger_id;
        } else if (driver.pause_timer == 0x10) {
            ++driver.pause_timer;
        }
        return;
    }

    // Effects own their Game Boy channels before a new song request and the
    // music program advance, matching the cartridge dispatch order.
    step_effects(driver, divider_sample);
    if (driver.requested_music != driver.active_music) {
        if (driver.requested_music == 0)
            stop_music(driver);
        else
            start_music(driver, driver.requested_music);
    }
    step_music(driver);
    update_stereo(driver);
}

} // namespace sml::audio
