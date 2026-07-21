#pragma once

#include "game/types.hpp"

#include <cstdint>

namespace sml {

struct GameState;

enum class EncounterKind : std::uint8_t {
    traversal,
    boss_arena,
    vehicle_autoscroll,
    completion_gate,
    boss_ending,
    final_boss_ending,
    final_cinematic,
};

enum class StreamDriver : std::uint8_t {
    player_forward,
    vehicle_autoscroll,
    held,
    ending_script,
};

enum class EncounterComposition : std::uint8_t {
    world_coordinates,
    centered_native_scene,
};

// Special encounters select a simulation stream driver and a presentation
// composition independently. Neither choice changes actor identity or content.
struct EncounterPolicy {
    EncounterKind kind{EncounterKind::traversal};
    StreamDriver stream{StreamDriver::player_forward};
    EncounterComposition composition{EncounterComposition::world_coordinates};
};

EncounterPolicy encounter_policy(const GameState& game);
Vec2i encounter_scene_origin(const GameState& game);

} // namespace sml
