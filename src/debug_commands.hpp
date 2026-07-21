#pragma once

#include <string_view>

namespace sml {

struct DebugUi;
struct GameState;
struct Replay;

enum class DebugCommandError {
    none,
    replay_identity,
    state_setup,
    pipe_route,
};

struct DebugCommandResult {
    DebugCommandError error{DebugCommandError::none};
    bool reset_host_state{};
};

DebugCommandResult apply_debug_commands(DebugUi& debug, Replay& replay, GameState& game,
                                        std::string_view rom_sha1);
const char* message(DebugCommandError error);

} // namespace sml
