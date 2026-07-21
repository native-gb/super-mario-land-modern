#include "content/actors.hpp"

#include <utility>

namespace sml::content {
namespace {

constexpr std::size_t hit_table = 0x3186;
constexpr std::size_t config_table = 0x3375;
constexpr std::size_t script_pointer_table = 0x349E;

ActorCommandType special_command(std::uint8_t opcode) {
    switch (opcode) {
    case 0xF0: return ActorCommandType::orientation;
    case 0xF1: return ActorCommandType::spawn_actor;
    case 0xF2: return ActorCommandType::flags;
    case 0xF3: return ActorCommandType::transform;
    case 0xF4: return ActorCommandType::fractional_timer;
    case 0xF5: return ActorCommandType::random_shot;
    case 0xF6: return ActorCommandType::halt_until_close;
    case 0xF7: return ActorCommandType::explode_all;
    case 0xF8: return ActorCommandType::sprite;
    case 0xF9: return ActorCommandType::noise_sound;
    case 0xFA: return ActorCommandType::pulse_sound;
    case 0xFB: return ActorCommandType::reset_until_close;
    case 0xFC: return ActorCommandType::screen_position;
    case 0xFD: return ActorCommandType::music;
    default: return ActorCommandType::unknown;
    }
}

bool decode_script(const Rom& rom, ActorDefinition& actor, RomSpan& source, std::string& error) {
    std::size_t cursor = actor.script_address;
    for (std::size_t count = 0; count < 256U; ++count) {
        if (cursor >= rom.bytes.size()) {
            error = "actor script leaves ROM bank 0";
            return false;
        }

        // Decode one command while retaining its exact byte location. A
        // transform is terminal because execution continues in the new actor's
        // script rather than bytes which happen to follow this one.
        const std::size_t command_offset = cursor;
        const std::uint8_t opcode = rom.bytes[cursor++];
        const std::size_t relative_offset = command_offset - actor.script_address;
        if (relative_offset > 0xFFU) {
            error = "actor script offset exceeds its one-byte runtime representation";
            return false;
        }
        const auto stored_offset = static_cast<std::uint8_t>(relative_offset);

        if (opcode == 0xFF) {
            actor.commands.push_back({
                .type = ActorCommandType::end,
                .script_offset = stored_offset,
                .rom_offset = command_offset,
            });
            source = {actor.script_address, cursor};
            return true;
        }
        if ((opcode & 0xF0U) == 0xF0U) {
            if (cursor >= rom.bytes.size()) {
                error = "actor special command has no argument";
                return false;
            }
            const ActorCommandType type = special_command(opcode);
            actor.commands.push_back({
                .type = type,
                .value = rom.bytes[cursor++],
                .script_offset = stored_offset,
                .rom_offset = command_offset,
            });
            if (type == ActorCommandType::transform) {
                source = {actor.script_address, cursor};
                return true;
            }
            continue;
        }
        if ((opcode & 0xE0U) == 0xE0U) {
            actor.commands.push_back({
                .type = ActorCommandType::wait,
                .value = static_cast<std::uint8_t>(opcode & 0x0FU),
                .script_offset = stored_offset,
                .rom_offset = command_offset,
            });
            continue;
        }
        actor.commands.push_back({
            .type = ActorCommandType::speed,
            .value = opcode,
            .script_offset = stored_offset,
            .rom_offset = command_offset,
        });
    }
    error = "actor script has no terminal command within 256 commands";
    return false;
}

} // namespace

// GBRE: sml.actor_catalog_and_runtime
bool decode_actors(const Rom& rom, ActorCatalog& result, Provenance& source, std::string& error) {
    error.clear();
    constexpr std::size_t actor_count = std::tuple_size_v<ActorCatalog>;
    const std::size_t config_end = config_table + actor_count * 3U;
    const std::size_t hit_end = hit_table + actor_count * 5U;
    const std::size_t pointer_end = script_pointer_table + actor_count * 2U;
    if (rom.bytes.size() < 0x4000U || config_end > rom.bytes.size() || hit_end > rom.bytes.size() ||
        pointer_end > rom.bytes.size()) {
        error = "actor catalog tables leave ROM bank 0";
        return false;
    }

    ActorCatalog decoded;
    std::vector<RomSpan> spans{
        {hit_table, hit_end}, {config_table, config_end}, {script_pointer_table, pointer_end}};
    for (std::size_t index = 0; index < decoded.size(); ++index) {
        ActorDefinition actor;
        actor.id = static_cast<std::uint8_t>(index);
        const std::size_t config = config_table + index * 3U;
        const std::size_t hits = hit_table + index * 5U;
        const std::size_t pointer = script_pointer_table + index * 2U;
        actor.flags = rom.bytes[config];
        actor.dimensions = rom.bytes[config + 1U];
        actor.health = rom.bytes[config + 2U];
        for (std::size_t hit = 0; hit < actor.hit_replacements.size(); ++hit)
            actor.hit_replacements[hit] = rom.bytes[hits + hit];
        actor.script_address = static_cast<std::uint16_t>(
            rom.bytes[pointer] | (static_cast<std::uint16_t>(rom.bytes[pointer + 1U]) << 8U));
        if (actor.script_address >= 0x4000U) {
            error = "actor script pointer leaves ROM bank 0";
            return false;
        }

        RomSpan script_source;
        if (!decode_script(rom, actor, script_source, error))
            return false;
        spans.push_back(script_source);
        actor.source = {
            .id = "actor-" + std::to_string(index),
            .decoder = "sml-actor-definition",
            .spans = {{config, config + 3U},
                      {hits, hits + 5U},
                      {pointer, pointer + 2U},
                      script_source},
            .expected_count = 1,
            .decoded_count = 1,
            .validated = true,
        };
        decoded[index] = std::move(actor);
    }

    result = std::move(decoded);
    source = {
        .id = "actor-catalog",
        .decoder = "sml-actor-catalog",
        .spans = std::move(spans),
        .expected_count = actor_count,
        .decoded_count = result.size(),
        .validated = result.size() == actor_count,
    };
    return true;
}

const char* name(ActorCommandType type) {
    switch (type) {
    case ActorCommandType::speed: return "speed";
    case ActorCommandType::wait: return "wait";
    case ActorCommandType::orientation: return "orientation";
    case ActorCommandType::spawn_actor: return "spawn actor";
    case ActorCommandType::flags: return "flags";
    case ActorCommandType::transform: return "transform";
    case ActorCommandType::fractional_timer: return "fractional timer";
    case ActorCommandType::random_shot: return "random shot";
    case ActorCommandType::halt_until_close: return "halt until close";
    case ActorCommandType::explode_all: return "explode all";
    case ActorCommandType::sprite: return "sprite";
    case ActorCommandType::noise_sound: return "noise sound";
    case ActorCommandType::pulse_sound: return "pulse sound";
    case ActorCommandType::reset_until_close: return "reset until close";
    case ActorCommandType::screen_position: return "screen position";
    case ActorCommandType::music: return "music";
    case ActorCommandType::unknown: return "unknown";
    case ActorCommandType::end: return "end";
    }
    return "unknown";
}

} // namespace sml::content
