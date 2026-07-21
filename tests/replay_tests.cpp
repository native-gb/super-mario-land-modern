#include "game/replay.hpp"
#include "test_assert.hpp"

namespace {

sml::StepInput input(bool right, bool jump) {
    return {
        .held = {.right = right, .jump = jump},
        .pressed = {.right = right, .jump = jump},
    };
}

void typed_state_round_trip() {
    sml::GameState game;
    game.phase = sml::GamePhase::playing;
    game.player.position = {42, 64};
    game.rules = sml::enhanced_rules();
    game.rules.world = sml::WorldPolicy::expanded_persistent;
    game.rules.view = sml::ViewLayout::fullscreen;
    game.rules.zoom = 0.5F;
    const sml::ReplayIdentity identity{.rom_sha1 = "supported", .rules = game.rules};

    sml::Replay replay;
    sml::begin_recording(replay, game, identity);
    sml::append_replay_input(replay, input(true, false));
    sml::append_replay_input(replay, input(true, true));
    game.player.position = {};
    assert(sml::rewind_replay(replay, game, identity));
    assert(game.player.position == (sml::Vec2i{42, 64}));
    assert(sml::next_replay_input(replay) == input(true, false));
    assert(sml::next_replay_input(replay) == input(true, true));
    assert(!replay.playing);
    assert(!sml::next_replay_input(replay));
}

void policy_mismatch_is_rejected() {
    sml::GameState game;
    const sml::ReplayIdentity original{.rom_sha1 = "supported", .rules = game.rules};
    sml::Replay replay;
    sml::begin_recording(replay, game, original);
    sml::append_replay_input(replay, {});
    sml::ReplayIdentity changed = original;
    changed.rules.world = sml::WorldPolicy::expanded_persistent;
    assert(!sml::rewind_replay(replay, game, changed));
    changed = original;
    changed.rules.zoom = 0.5F;
    assert(!sml::rewind_replay(replay, game, changed));
}

} // namespace

int main() {
    typed_state_round_trip();
    policy_mismatch_is_rejected();
    return 0;
}
