#include "debug_commands.hpp"

#include "debug_menu.hpp"
#include "game/replay.hpp"

namespace sml {

DebugCommandResult apply_debug_commands(DebugUi& debug, Replay& replay, GameState& game,
                                        std::string_view rom_sha1) {
    DebugCommandResult result;
    const ReplayIdentity identity{
        .rom_sha1 = std::string(rom_sha1),
        .rules = game.rules,
    };

    switch (debug.replay_request) {
    case ReplayRequest::none: break;
    case ReplayRequest::record: begin_recording(replay, game, identity); break;
    case ReplayRequest::stop: stop_replay(replay); break;
    case ReplayRequest::play:
        if (!rewind_replay(replay, game, identity))
            result.error = DebugCommandError::replay_identity;
        else
            result.reset_host_state = true;
        break;
    case ReplayRequest::clear: clear_replay(replay); break;
    }
    debug.replay_request = ReplayRequest::none;

    if (!debug.setup_requested)
        return result;

    const bool setup_applied = apply_state_setup(game, debug.setup);
    const bool pipe_applied =
        !debug.pipe_route_requested ||
        (setup_applied && begin_pipe_route(game, static_cast<std::size_t>(debug.pipe_route)));
    if (setup_applied && pipe_applied) {
        clear_replay(replay);
        debug.paused = false;
        result.reset_host_state = true;
    } else if (debug.pipe_route_requested) {
        result.error = DebugCommandError::pipe_route;
    } else {
        result.error = DebugCommandError::state_setup;
    }
    debug.setup_requested = false;
    debug.pipe_route_requested = false;
    return result;
}

const char* message(DebugCommandError error) {
    switch (error) {
    case DebugCommandError::none: return "";
    case DebugCommandError::replay_identity:
        return "Replay identity does not match current ROM/rules";
    case DebugCommandError::state_setup: return "State setup is not valid for this campaign";
    case DebugCommandError::pipe_route: return "Pipe route is not valid for this level";
    }
    return "Unknown debug command error";
}

} // namespace sml
