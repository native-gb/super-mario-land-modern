#pragma once

#include "content/provenance.hpp"
#include "content/rom.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sml::content {

enum class ActorCommandType : std::uint8_t {
    speed,
    wait,
    orientation,
    spawn_actor,
    flags,
    transform,
    fractional_timer,
    random_shot,
    halt_until_close,
    explode_all,
    sprite,
    noise_sound,
    pulse_sound,
    reset_until_close,
    screen_position,
    music,
    unknown,
    end,
};

struct ActorCommand {
    ActorCommandType type{ActorCommandType::end};
    std::uint8_t value{};
    std::uint8_t script_offset{};
    std::size_t rom_offset{};
};

struct ActorDefinition {
    std::uint8_t id{};
    std::uint8_t flags{};
    std::uint8_t dimensions{};
    std::uint8_t health{};
    std::array<std::uint8_t, 5> hit_replacements{};
    std::uint16_t script_address{};
    std::vector<ActorCommand> commands;
    Provenance source;
};

using ActorCatalog = std::array<ActorDefinition, 0x63>;

bool decode_actors(const Rom& rom, ActorCatalog& result, Provenance& source, std::string& error);
const char* name(ActorCommandType type);

} // namespace sml::content
