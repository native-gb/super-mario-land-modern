#pragma once

#include "game/input.hpp"
#include "game/resources.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace sml {

struct GameState;

enum class PipeTransition : std::uint8_t {
    none,
    entering,
    loading_room,
    leaving_room,
    emerging,
};

struct PipeState {
    PipeTransition transition{PipeTransition::none};
    std::optional<PipeRoute> route;
    int target{};
    int entry_camera_x{};
    int entry_scroll_x{};
    std::uint8_t redraw_ticks{};
    bool music_pending{};
    bool restored_overworld{};
};

bool begin_pipe_route(GameState& game, std::size_t route_index);
bool try_begin_pipe_entry(GameState& game, const StepInput& input);
bool try_begin_room_exit(GameState& game, const StepInput& input);
void step_pipe_transition(GameState& game, const StepInput& input);

} // namespace sml
