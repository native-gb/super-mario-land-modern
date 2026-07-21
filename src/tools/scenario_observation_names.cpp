#include "tools/scenario_observation_internal.hpp"

#include <array>

namespace sml::scenario::observation_detail {

const char* phase_name(GamePhase phase) {
    switch (phase) {
    case GamePhase::boot: return "Boot";
    case GamePhase::title: return "Title";
    case GamePhase::level_start: return "LevelStart";
    case GamePhase::playing: return "Playing";
    case GamePhase::player_dying: return "Dead";
    case GamePhase::level_complete:
    case GamePhase::ending: return "Complete";
    case GamePhase::game_over: return "GameOver";
    }
    return "Unknown";
}

const char* completion_name(CompletionStage stage) {
    switch (stage) {
    case CompletionStage::none: return "None";
    case CompletionStage::gate: return "Gate";
    case CompletionStage::score_countdown: return "Score countdown";
    case CompletionStage::delay: return "Completion delay";
    case CompletionStage::next_level: return "Next level";
    case CompletionStage::bonus: return "Bonus";
    case CompletionStage::ending: return "Ending";
    }
    return "Unknown";
}

const char* death_name(const GameState& game) {
    if (game.phase == GamePhase::game_over)
        return "Game over";
    switch (game.death.stage) {
    case DeathStage::none: return "None";
    case DeathStage::pre_death: return "Pre-death";
    case DeathStage::falling: return "Falling";
    case DeathStage::restart_delay: return "Restart delay";
    case DeathStage::time_up: return "Time up";
    }
    return "Unknown";
}

const char* timer_name(TimerWarning warning) {
    switch (warning) {
    case TimerWarning::none: return "Normal";
    case TimerWarning::under_100: return "Under 100";
    case TimerWarning::under_50: return "Under 50";
    case TimerWarning::expired: return "Expired";
    case TimerWarning::timeout: return "Timeout";
    }
    return "Unknown";
}

const char* pipe_name(PipeTransition transition) {
    switch (transition) {
    case PipeTransition::none: return "None";
    case PipeTransition::entering: return "Entering";
    case PipeTransition::loading_room: return "Loading room";
    case PipeTransition::leaving_room: return "Leaving room";
    case PipeTransition::emerging: return "Emerging";
    }
    return "Unknown";
}

const char* vehicle_name(VehicleMode mode) {
    switch (mode) {
    case VehicleMode::none: return "None";
    case VehicleMode::marine_pop: return "Marine Pop";
    case VehicleMode::sky_pop: return "Sky Pop";
    }
    return "Unknown";
}

const char* bonus_name(BonusStage stage) {
    switch (stage) {
    case BonusStage::none: return "None";
    case BonusStage::setup: return "Setup";
    case BonusStage::draw: return "Draw";
    case BonusStage::player_setup: return "Player setup";
    case BonusStage::waiting: return "Waiting";
    case BonusStage::ladder: return "Ladder";
    case BonusStage::walking: return "Walking";
    case BonusStage::descending: return "Descending";
    case BonusStage::ascending: return "Ascending";
    case BonusStage::award: return "Award";
    case BonusStage::exit: return "Exit";
    }
    return "Unknown";
}

const char* ending_name(EndingStage stage) {
    constexpr std::array<const char*, 30> names{{
        "None",
        "Boss load",
        "Boss gate wait",
        "Boss gate opening",
        "Boss gate open",
        "Walk off",
        "Prepare fake Daisy",
        "Scroll to fake Daisy",
        "Approach fake Daisy",
        "Fake Daisy message",
        "Fake Daisy morph",
        "Monster leaves",
        "Tatanga dying",
        "Tatanga walk off",
        "Hangar setup",
        "Daisy greeting",
        "Daisy approach",
        "Kiss",
        "Quest message",
        "Walk to plane",
        "Prepare takeoff",
        "Takeoff",
        "Hangar flight",
        "Hangar exit",
        "Credits prepare",
        "Credits enter",
        "Credits hold",
        "Credits exit",
        "Plane leaves",
        "The End",
    }};
    const std::size_t index = static_cast<std::size_t>(stage);
    return index < names.size() ? names[index] : "Unknown";
}

std::uint8_t button_bits(const Buttons& buttons) {
    return static_cast<std::uint8_t>(
        (buttons.jump ? 1U : 0U) | (buttons.run || buttons.powerball ? 2U : 0U) |
        (buttons.select ? 4U : 0U) | (buttons.start ? 8U : 0U) | (buttons.right ? 16U : 0U) |
        (buttons.left ? 32U : 0U) | (buttons.up ? 64U : 0U) | (buttons.down ? 128U : 0U));
}

std::uint8_t player_power_state(const Player& player) {
    switch (player.power_transition) {
    case PowerTransition::growing: return 1;
    case PowerTransition::shrinking: return 3;
    case PowerTransition::hurt: return 4;
    case PowerTransition::none: return player.form == PlayerForm::small ? 0 : 2;
    }
    return 0;
}

std::uint8_t direction_value(DirectionState direction) {
    switch (direction) {
    case DirectionState::none: return 0;
    case DirectionState::reversing: return 1;
    case DirectionState::right: return 0x10;
    case DirectionState::left: return 0x20;
    }
    return 0;
}

bool loading_virtual_coordinates(const GameState& game) {
    return game.world.location == WorldLocation::overworld &&
           game.pipe.transition == PipeTransition::loading_room && game.pipe.redraw_ticks != 0;
}

int observed_camera(const GameState& game) {
    return loading_virtual_coordinates(game) ? game.pipe.entry_camera_x
                                             : static_cast<int>(game.camera.stream_x);
}

int observed_player_screen_x(const GameState& game) {
    if (loading_virtual_coordinates(game))
        return game.player.position.x + 16;
    return game.player.position.x - static_cast<int>(game.camera.stream_x) + 16;
}

int observed_scroll(const GameState& game, int camera) {
    if (game.phase == GamePhase::title && game.title.setup_delay != 0 &&
        game.title.setup_delay < 5) {
        return 0;
    }
    if (game.pipe.route && !game.pipe.restored_overworld &&
        (game.pipe.transition == PipeTransition::entering ||
         game.pipe.transition == PipeTransition::loading_room)) {
        return game.pipe.entry_scroll_x;
    }
    if (game.pipe.restored_overworld && game.pipe.route &&
        game.world.location == WorldLocation::overworld) {
        return camera - game.pipe.route->exit_camera_x;
    }
    return camera;
}

} // namespace sml::scenario::observation_detail
