#include "audio/driver.hpp"

#include <algorithm>

namespace sml::audio {
namespace {

const content::Song* active_song(const Driver& driver) {
    if (driver.catalog == nullptr || driver.active_music == 0 || driver.active_music > 19)
        return nullptr;
    return &driver.catalog->songs[static_cast<std::size_t>(driver.active_music - 1U)];
}

std::size_t loop_section(const content::MusicChannel& channel) {
    if (channel.loop_address < channel.list_address)
        return channel.sections.size();
    return static_cast<std::size_t>(channel.loop_address - channel.list_address) / 2U;
}

void apply_instrument(Driver& driver, std::size_t index, MusicChannelState& state,
                      const content::MusicCommand& command) {
    state.instrument = command.instrument;
    state.wave_index = command.wave_index;
    if (index == 2 && driver.catalog != nullptr && state.wave_index < driver.catalog->waves.size())
        driver.output.voices[index].wave_ram = driver.catalog->waves[state.wave_index];
}

void apply_vibrato(Driver& driver, std::size_t index, MusicChannelState& state) {
    if (driver.catalog == nullptr || state.resting || (state.instrument[2] & 0x0FU) == 0)
        return;
    const std::size_t position = state.vibrato_counter / 2U;
    if (position >= driver.catalog->vibrato.size())
        return;
    std::uint8_t packed = driver.catalog->vibrato[position];
    if ((state.vibrato_counter & 1U) == 0)
        packed = static_cast<std::uint8_t>(packed >> 4U);
    const std::uint8_t nibble = packed & 0x0FU;
    const int offset =
        (nibble & 8U) != 0 ? static_cast<int>(nibble) - 16 : static_cast<int>(nibble);
    const std::uint16_t period =
        static_cast<std::uint16_t>(static_cast<int>(state.base_period) + offset);
    driver.output.voices[index].registers[3] = static_cast<std::uint8_t>(period & 0xFFU);
    driver.output.voices[index].registers[4] = static_cast<std::uint8_t>(period >> 8U);
}

void play_note(Driver& driver, std::size_t index, MusicChannelState& state, std::uint8_t note) {
    state.note = note;
    if (index < 3)
        state.vibrato_counter = 0;
    state.resting = index < 3 && note == 1;
    gb_audio::Voice& voice = driver.output.voices[index];

    // Noise note opcodes are byte offsets into five-byte register records.
    if (index == 3) {
        if (driver.catalog != nullptr &&
            static_cast<std::size_t>(note) + 4U < driver.catalog->noise_notes.size()) {
            const auto& noise = driver.catalog->noise_notes;
            voice.registers = {noise[static_cast<std::size_t>(note) + 2U], noise[note],
                               noise[static_cast<std::size_t>(note) + 3U],
                               noise[static_cast<std::size_t>(note) + 4U], 0};
        }
        if (!state.locked) {
            voice.active = true;
            ++voice.trigger_id;
        }
        return;
    }
    if (state.resting) {
        if (!state.locked)
            voice.active = false;
        return;
    }

    // Pulse and wave note opcodes index the shared little-endian pitch table.
    const std::size_t pitch = static_cast<std::size_t>(note) / 2U;
    state.base_period = driver.catalog != nullptr && pitch < driver.catalog->pitches.size()
                            ? driver.catalog->pitches[pitch]
                            : 0;
    voice.registers[3] = static_cast<std::uint8_t>(state.base_period & 0xFFU);
    voice.registers[4] = static_cast<std::uint8_t>(state.base_period >> 8U);
    if (index < 2) {
        voice.registers[0] = 0;
        voice.registers[1] = state.instrument[2];
        voice.registers[2] = state.instrument[0];
    } else {
        voice.registers[0] = 0x80;
        voice.registers[1] = 0;
        voice.registers[2] = state.instrument[2];
    }
    if (!state.locked) {
        voice.active = true;
        ++voice.trigger_id;
    }
}

bool select_section(Driver& driver, std::size_t index, MusicChannelState& state) {
    const content::Song* song = active_song(driver);
    if (song == nullptr)
        return false;
    const content::MusicChannel& channel = song->channels[index];
    if (state.section < channel.sections.size())
        return true;
    const std::size_t loop = loop_section(channel);
    if (channel.loop_address != 0 && loop < channel.sections.size()) {
        state.section = loop;
        state.command = 0;
        return true;
    }

    // Any terminating channel ends the shared song, as PlayMusic clears DFE9.
    driver.requested_music = 0;
    stop_music(driver);
    return false;
}

void step_channel(Driver& driver, std::size_t index) {
    MusicChannelState& state = driver.music[index];
    if (!state.active)
        return;
    if (state.timer > 0)
        --state.timer;
    if (state.timer != 0) {
        if (index == 2 && (state.instrument[2] & 0x80U) != 0 && state.timer == 6 && !state.locked) {
            driver.output.voices[index].registers[2] = 0x40;
        }
        if (index < 3 && !state.locked)
            apply_vibrato(driver, index, state);
        return;
    }

    // Consume zero-time instrument and duration commands until a note starts.
    for (int guard = 0; guard < 128 && driver.active_music != 0; ++guard) {
        if (!select_section(driver, index, state))
            return;
        const content::Song& song = *active_song(driver);
        const content::MusicSection& section = song.channels[index].sections[state.section];
        if (state.command >= section.commands.size()) {
            ++state.section;
            state.command = 0;
            continue;
        }
        const content::MusicCommand& command = section.commands[state.command++];
        if (command.type == content::MusicCommandType::instrument) {
            apply_instrument(driver, index, state, command);
            continue;
        }
        if (command.type == content::MusicCommandType::duration) {
            state.duration = song.note_lengths[command.value & 0x0FU];
            continue;
        }
        play_note(driver, index, state, command.value);
        state.timer = std::max<std::uint8_t>(1, state.duration);
        return;
    }
    driver.requested_music = 0;
    stop_music(driver);
}

} // namespace

void start_music(Driver& driver, std::uint8_t music_id) {
    if (driver.catalog == nullptr || music_id == 0 || music_id > driver.catalog->songs.size()) {
        driver.requested_music = 0;
        stop_music(driver);
        return;
    }

    // Song changes mute omitted voices but retain channel-local instruments,
    // matching the original driver RAM initialization.
    for (gb_audio::Voice& voice : driver.output.voices)
        voice.active = false;
    driver.active_music = music_id;
    const content::Song& song = driver.catalog->songs[static_cast<std::size_t>(music_id - 1U)];
    for (std::size_t index = 0; index < driver.music.size(); ++index) {
        MusicChannelState state = driver.music[index];
        state.active = !song.channels[index].sections.empty();
        state.resting = true;
        state.timer = 1;
        state.duration = 1;
        state.section = 0;
        state.command = 0;
        if (index < 3)
            state.vibrato_counter = 0;
        driver.music[index] = state;
    }
    driver.pan_mode = song.stereo[0];
    driver.pan_interval = song.stereo[1];
    driver.pan_mask_one = song.stereo[2];
    driver.pan_mask_two = song.stereo[3];
    driver.pan_timer = 0;
    driver.pan_counter = 0;
    driver.output.stereo_mask = driver.pan_mask_one;
}

void stop_music(Driver& driver) {
    driver.active_music = 0;
    for (std::size_t index = 0; index < driver.music.size(); ++index) {
        driver.music[index].active = false;
        if (!driver.music[index].locked)
            driver.output.voices[index].active = false;
    }
    driver.output.stereo_mask = 0xFF;
}

void step_music(Driver& driver) {
    if (driver.active_music == 0)
        return;
    for (std::size_t index = 0; index < driver.music.size() && driver.active_music != 0; ++index)
        step_channel(driver, index);
    for (std::size_t index = 0; index < 3; ++index)
        ++driver.music[index].vibrato_counter;
}

void update_stereo(Driver& driver) {
    if (driver.active_music == 0 || driver.pan_mode == 1)
        return;
    if (driver.noise_effect.id == 1)
        driver.output.stereo_mask = (driver.pan_timer & 2U) == 0 ? 0xF7 : 0x7F;
    ++driver.pan_timer;
    if (driver.pan_timer != driver.pan_interval)
        return;
    driver.pan_timer = 0;
    ++driver.pan_counter;
    driver.output.stereo_mask =
        (driver.pan_counter & 1U) == 0 ? driver.pan_mask_one : driver.pan_mask_two;
}

} // namespace sml::audio
