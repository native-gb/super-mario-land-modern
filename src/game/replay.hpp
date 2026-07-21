#pragma once

#include "game/state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sml {

struct ReplayIdentity {
    std::uint32_t schema{1};
    std::string rom_sha1;
    GameRules rules;

    bool operator==(const ReplayIdentity&) const = default;
};

struct Replay {
    std::optional<GameState> initial;
    ReplayIdentity identity;
    std::vector<StepInput> inputs;
    std::size_t position{};
    bool recording{};
    bool playing{};
};

void begin_recording(Replay& replay, const GameState& game, ReplayIdentity identity);
void append_replay_input(Replay& replay, const StepInput& input);
void stop_replay(Replay& replay);
bool rewind_replay(Replay& replay, GameState& game, const ReplayIdentity& expected);
std::optional<StepInput> next_replay_input(Replay& replay);
std::optional<StepInput> next_step_input(Replay& replay, ButtonBuffer& live_input);
void clear_replay(Replay& replay);

} // namespace sml
