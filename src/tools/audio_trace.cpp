#include "audio/driver.hpp"
#include "content/catalog.hpp"
#include "content/rom.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

struct Options {
    std::filesystem::path rom;
    std::filesystem::path output;
    int music{-1};
    int ticks{};
};

bool parse_integer(std::string_view text, int& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parse_options(int argc, char** argv, Options& options) {
    for (int index = 1; index < argc; ++index) {
        if (index + 1 >= argc)
            return false;
        const std::string_view argument = argv[index] == nullptr ? "" : argv[index];
        const char* value = argv[++index] == nullptr ? "" : argv[index];
        if (argument == "--rom")
            options.rom = value;
        else if (argument == "--output")
            options.output = value;
        else if (argument == "--music") {
            if (!parse_integer(value, options.music))
                return false;
        } else if (argument == "--ticks") {
            if (!parse_integer(value, options.ticks))
                return false;
        } else {
            return false;
        }
    }
    return !options.rom.empty() && !options.output.empty() && options.music >= 1 &&
           options.music <= 19 && options.ticks > 0;
}

std::uint16_t list_address(const sml::content::MusicChannel& channel,
                           const sml::audio::MusicChannelState& state) {
    return static_cast<std::uint16_t>(channel.list_address + state.section * 2U);
}

std::uint16_t stream_address(const sml::content::MusicChannel& channel,
                             const sml::audio::MusicChannelState& state) {
    if (state.section >= channel.sections.size())
        return 0;
    const sml::content::MusicSection& section = channel.sections[state.section];
    std::uint16_t address = section.address;
    const std::size_t count = std::min(state.command, section.commands.size());
    for (std::size_t index = 0; index < count; ++index) {
        address = static_cast<std::uint16_t>(
            address +
            (section.commands[index].type == sml::content::MusicCommandType::instrument ? 4U : 1U));
    }
    return address;
}

void write_registers(std::ofstream& output, std::size_t index,
                     const sml::audio::MusicChannelState& channel, const gb_audio::Voice& voice) {
    if (index == 3) {
        output << '[' << static_cast<unsigned>(voice.registers[1]) << ",0,"
               << static_cast<unsigned>(voice.registers[0]) << ','
               << static_cast<unsigned>(voice.registers[2]) << ','
               << static_cast<unsigned>(voice.registers[3]) << ']';
        return;
    }
    output << '[' << static_cast<unsigned>(channel.instrument[0]) << ','
           << static_cast<unsigned>(channel.instrument[1]) << ','
           << static_cast<unsigned>(channel.instrument[2]) << ','
           << static_cast<unsigned>(channel.base_period & 0xFFU) << ','
           << static_cast<unsigned>(channel.base_period >> 8U) << ']';
}

void write_channel(std::ofstream& output, std::size_t index,
                   const sml::content::MusicChannel& definition,
                   const sml::audio::MusicChannelState& channel, const gb_audio::Voice& voice) {
    output << "{\"active\":" << (channel.active ? "true" : "false")
           << ",\"resting\":" << (channel.resting ? "true" : "false")
           << ",\"locked\":" << (channel.locked ? "true" : "false")
           << ",\"timer\":" << static_cast<unsigned>(channel.timer)
           << ",\"duration\":" << static_cast<unsigned>(channel.duration)
           << ",\"period\":" << channel.base_period
           << ",\"vibrato_counter\":" << static_cast<unsigned>(channel.vibrato_counter)
           << ",\"list_address\":" << list_address(definition, channel)
           << ",\"stream_address\":" << stream_address(definition, channel) << ",\"instrument\":["
           << static_cast<unsigned>(channel.instrument[0]) << ','
           << static_cast<unsigned>(channel.instrument[1]) << ','
           << static_cast<unsigned>(channel.instrument[2]) << "]" << ",\"registers\":";
    write_registers(output, index, channel, voice);
    output << '}';
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parse_options(argc, argv, options)) {
        std::fprintf(stderr, "usage: %s --rom file --output trace.jsonl --music 1..19 --ticks N\n",
                     argc > 0 ? argv[0] : "sml-modern-audio-trace");
        return 2;
    }

    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::string error;
    if (!sml::content::load_rom(options.rom, rom, error) ||
        !sml::content::extract_catalog(rom, catalog, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }

    sml::audio::Driver driver;
    sml::audio::attach_driver(driver, catalog.audio);
    sml::audio::set_music(driver, static_cast<std::uint8_t>(options.music));
    const sml::content::Song& song =
        catalog.audio.songs[static_cast<std::size_t>(options.music - 1)];

    std::ofstream output(options.output);
    if (!output) {
        std::fprintf(stderr, "could not create modern audio trace\n");
        return 1;
    }
    output << "{\"kind\":\"metadata\",\"schema\":\"native-gb-sml.audio.v1\","
           << "\"music\":" << options.music << "}\n";
    for (int tick = 0; tick < options.ticks; ++tick) {
        sml::audio::step_driver(driver);
        output << "{\"kind\":\"tick\",\"tick\":" << tick
               << ",\"playing\":" << (driver.active_music != 0 ? "true" : "false")
               << ",\"music\":" << static_cast<unsigned>(driver.active_music)
               << ",\"stereo\":" << static_cast<unsigned>(driver.output.stereo_mask)
               << ",\"channels\":[";
        for (std::size_t index = 0; index < driver.music.size(); ++index) {
            if (index != 0)
                output << ',';
            write_channel(output, index, song.channels[index], driver.music[index],
                          driver.output.voices[index]);
        }
        output << "]}\n";
    }
    return output ? 0 : 1;
}
