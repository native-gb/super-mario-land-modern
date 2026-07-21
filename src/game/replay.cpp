#include "game/replay.hpp"

#include <utility>

namespace sml {

void begin_recording(Replay& replay, const GameState& game, ReplayIdentity identity) {
    // Capture semantic state and typed policy identity, never object bytes.
    replay.initial = game;
    replay.identity = std::move(identity);
    replay.inputs.clear();
    replay.position = 0;
    replay.recording = true;
    replay.playing = false;
}

void append_replay_input(Replay& replay, const StepInput& input) {
    if (!replay.recording)
        return;
    replay.inputs.push_back(input);
    replay.position = replay.inputs.size();
}

void stop_replay(Replay& replay) {
    replay.recording = false;
    replay.playing = false;
}

bool rewind_replay(Replay& replay, GameState& game, const ReplayIdentity& expected) {
    // Refuse playback under a different ROM, behavior preset, world policy,
    // view layout, zoom, or granular enhancement set.
    if (!replay.initial || replay.inputs.empty() || replay.identity != expected)
        return false;
    game = *replay.initial;
    replay.position = 0;
    replay.recording = false;
    replay.playing = true;
    return true;
}

std::optional<StepInput> next_replay_input(Replay& replay) {
    if (!replay.playing || replay.position >= replay.inputs.size()) {
        replay.playing = false;
        return std::nullopt;
    }
    const StepInput input = replay.inputs[replay.position++];
    if (replay.position == replay.inputs.size())
        replay.playing = false;
    return input;
}

std::optional<StepInput> next_step_input(Replay& replay, ButtonBuffer& live_input) {
    return replay.playing ? next_replay_input(replay)
                          : std::optional<StepInput>{consume_buttons(live_input)};
}

void clear_replay(Replay& replay) {
    replay = {};
}

} // namespace sml
