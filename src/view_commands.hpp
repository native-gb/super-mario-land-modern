#pragma once

namespace sml {

struct GameState;
struct WindowInput;

void apply_view_commands(GameState& game, const WindowInput& input, bool captured);

} // namespace sml
