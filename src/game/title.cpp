#include "game/title.hpp"

#include "game/state.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr std::uint8_t right_mask = 1U << 0U;
constexpr std::uint8_t left_mask = 1U << 1U;
constexpr std::uint8_t up_mask = 1U << 2U;
constexpr std::uint8_t down_mask = 1U << 3U;
constexpr std::uint8_t jump_mask = 1U << 4U;
constexpr std::uint8_t run_mask = 1U << 5U;
constexpr std::uint8_t select_mask = 1U << 6U;
constexpr std::uint8_t start_mask = 1U << 7U;
constexpr std::uint8_t demo_start_ticks = 80;
constexpr std::uint8_t title_attract_ticks = 40;

Buttons demo_buttons(std::uint8_t mask) {
    return {
        .left = (mask & left_mask) != 0,
        .right = (mask & right_mask) != 0,
        .up = (mask & up_mask) != 0,
        .down = (mask & down_mask) != 0,
        .jump = (mask & jump_mask) != 0,
        .run = (mask & run_mask) != 0,
        .powerball = (mask & run_mask) != 0,
        .start = (mask & start_mask) != 0,
        .select = (mask & select_mask) != 0,
    };
}

void start_demo(GameState& game) {
    if (game.resources.demos.empty())
        return;
    const std::size_t selection =
        static_cast<std::size_t>(game.title.demo.selection) % game.resources.demos.size();
    const DemoResource& resource = game.resources.demos[selection];
    const bool expert_before = game.session.expert_mode;
    if (!load_level(game, resource.level, false))
        return;

    // The recording exists beside ordinary input and uses the same immutable
    // level content. One LevelStart observation precedes its first command.
    game.title.demo = {
        .active = true,
        .selection = static_cast<std::uint8_t>(selection),
        .timer = demo_start_ticks,
        .timer_divider = 15,
        .input_index = 0,
        .input_timer = 0,
        .held = {},
        .expert_before = expert_before,
    };
    game.session.timer_start_delay = 0;
    game.level_start.timer_start_delay = 0;
    game.phase = GamePhase::level_start;
    game.events.items.push_back({EventType::demo_started, {}, static_cast<int>(selection)});
}

void return_from_demo(GameState& game) {
    const bool expert = game.title.demo.expert_before;
    game.title.demo.active = false;
    game.session.expert_mode = expert;
    game.events.items.push_back({EventType::demo_ended});
    prepare_title(game);
}

void start_title_selection(GameState& game) {
    std::uint8_t selected = game.session.wins >= 2 ? game.title.selected_level : 0;
    if (game.title.continue_selected && game.session.continues != 0) {
        --game.session.continues;
        selected = game.session.continue_level;
    } else {
        game.session.continues = 0;
    }

    // A title selection begins a fresh displayed run while retaining the
    // unlocked expert flag and persistent top score.
    game.session.score = 0;
    game.session.coins = 0;
    game.session.lives = 2;
    game.title.continue_selected = false;
    game.title.demo.active = false;
    if (!load_level(game, selected, game.session.expert_mode))
        return;
    game.phase = GamePhase::level_start;
    game.events.items.push_back({EventType::game_started, {}, static_cast<int>(selected)});
}

} // namespace

void prepare_title(GameState& game) {
    game.session.top_score = std::max(game.session.top_score, game.session.score);
    game.phase = GamePhase::title;
    game.paused = false;
    game.title.attract_timer = title_attract_ticks;
    game.title.attract_divider = 16;
    game.title.setup_delay = 0;
    game.title.selected_level = game.session.level;
    game.title.continue_selected = false;
    game.title.demo.input_index = 0;
    game.title.demo.input_timer = 0;
    game.title.demo.held = {};
    game.title.demo.active = false;
    game.death_music_started = false;
    const std::size_t count = game.resources.demos.empty() ? 3U : game.resources.demos.size();
    game.title.demo.selection = static_cast<std::uint8_t>(
        (static_cast<std::size_t>(game.title.demo.selection) + 1U) % count);
    game.events.items.push_back({EventType::title_entered});
}

void prepare_title_after_game_over(GameState& game) {
    game.phase = GamePhase::title;
    game.paused = false;
    game.title.setup_delay = 5;
    game.title.selected_level = game.session.level;
    game.title.continue_selected = false;
    game.title.demo.active = false;
    game.events.items.push_back({EventType::title_entered});
}

void step_title(GameState& game, const StepInput& input) {
    if (game.title.setup_delay != 0) {
        if (game.title.setup_delay == 3) {
            game.camera.stream_x = 0.0F;
            game.camera.x = 0.0F;
            game.player.position = {34, 112};
        }
        --game.title.setup_delay;
        if (game.title.setup_delay == 0)
            prepare_title(game);
        return;
    }

    if (input.pressed.select && game.session.continues != 0)
        game.title.continue_selected = !game.title.continue_selected;
    if (input.pressed.start) {
        start_title_selection(game);
        return;
    }
    if (game.session.wins >= 2 && input.pressed.jump) {
        game.title.selected_level = static_cast<std::uint8_t>(
            (static_cast<unsigned>(game.title.selected_level) + 1U) % 12U);
    }

    if (game.title.attract_divider != 0)
        --game.title.attract_divider;
    if (game.title.attract_divider != 0)
        return;
    game.title.attract_divider = 16;
    if (game.title.attract_timer != 0)
        --game.title.attract_timer;
    if (game.title.attract_timer == 0)
        start_demo(game);
}

bool dispatch_demo_input(GameState& game, const StepInput& host_input, StepInput& dispatched) {
    if (!game.title.demo.active)
        return true;
    if (game.phase == GamePhase::playing && host_input.held.start) {
        return_from_demo(game);
        return false;
    }

    DemoPlayback& playback = game.title.demo;
    if (playback.timer_divider != 0)
        --playback.timer_divider;
    if (playback.timer_divider == 0 && playback.timer == 0 && game.phase == GamePhase::playing) {
        return_from_demo(game);
        return false;
    }
    if (playback.timer_divider == 0 && playback.timer != 0) {
        --playback.timer;
        playback.timer_divider = 16;
    }
    if (game.phase != GamePhase::playing)
        return true;

    const DemoResource& demo = game.resources.demos[playback.selection];
    if (playback.input_timer != 0) {
        --playback.input_timer;
    } else if (playback.input_index < demo.inputs.size()) {
        const DemoInputResource& input = demo.inputs[playback.input_index++];
        playback.held = demo_buttons(input.held_buttons);
        playback.input_timer = input.duration;
    } else {
        playback.held = {};
    }
    dispatched = {.held = playback.held, .pressed = playback.held};
    return true;
}

} // namespace sml
