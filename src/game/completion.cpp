#include "game/completion.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"

#include <algorithm>

namespace sml {
namespace {

constexpr std::uint16_t gate_hold_ticks = 240;
constexpr std::uint16_t countdown_lead_ticks = 64;
constexpr std::uint16_t completion_delay_ticks = 38;
constexpr int bonus_upper_exit = 96;
constexpr int bonus_lower_exit = 160;

bool foot_touches(const GameState& game, TerrainRole terrain) {
    if (game.player.jump == JumpPhase::rising)
        return false;

    const int y = game.player.position.y + 17;
    return terrain_at_pixel(game.world, {game.player.position.x + 6, y}) == terrain ||
           terrain_at_pixel(game.world, {game.player.position.x + 10, y}) == terrain;
}

} // namespace

void begin_level_completion(GameState& game) {
    if (game.phase != GamePhase::playing)
        return;

    // Only stable powered Mario survives a goal. Transitions collapse to the
    // small form before completion freezes ordinary player updates.
    if (game.player.power_transition != PowerTransition::none) {
        game.player.form = PlayerForm::small;
        game.player.body = PlayerBody::small;
        game.player.power_transition = PowerTransition::none;
        game.player.power_transition_ticks = 0;
        game.player.crouched = false;
    }
    game.player.visible = true;
    game.player.pose = PlayerPose::standing;
    game.completion = {
        .stage = CompletionStage::gate,
        .timer = gate_hold_ticks,
    };
    game.phase = GamePhase::level_complete;
    game.events.items.push_back({EventType::level_completed, {}, game.session.level});
}

bool player_touches_boss_switch(const GameState& game) {
    return foot_touches(game, TerrainRole::boss_switch);
}

void step_completion(GameState& game, const StepInput& input) {
    CompletionState& completion = game.completion;
    switch (completion.stage) {
    case CompletionStage::none: return;
    case CompletionStage::gate:
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;
        if (game.vehicle.final_boss_defeated && game.session.level == 11) {
            begin_final_ending(game);
            return;
        }
        completion.stage = CompletionStage::score_countdown;
        completion.timer = countdown_lead_ticks;
        game.session.timer_warning = TimerWarning::none;
        if ((game.session.level % 3U) == 2U)
            explode_all_actors(game);
        return;
    case CompletionStage::score_countdown:
        if ((game.session.level % 3U) == 2U)
            step_actors_after_contacts(game, false);
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;
        if (game.session.time != 0) {
            const int conversion =
                game.rules.enhancements.fast_score_conversion ? std::min(game.session.time, 10) : 1;
            game.session.time -= conversion;
            add_score(game, static_cast<std::uint32_t>(conversion * 10));
            completion.timer = game.rules.enhancements.fast_score_conversion ? 0 : 1;
            return;
        }
        completion.stage = CompletionStage::delay;
        completion.timer = completion_delay_ticks;
        return;
    case CompletionStage::delay: {
        if (completion.timer != 0)
            --completion.timer;
        if (completion.timer != 0)
            return;

        // Upper and bottom exits enter the bonus game. Middle exits advance
        // directly; every third stage follows its authored boss ending route.
        if ((game.session.level % 3U) == 2U) {
            begin_boss_ending(game);
            return;
        }
        const int original_y = game.player.position.y + 22;
        completion.stage = original_y < bonus_upper_exit || original_y >= bonus_lower_exit
                               ? CompletionStage::bonus
                               : CompletionStage::next_level;
        completion.timer = 0;
        if (completion.stage == CompletionStage::bonus)
            begin_bonus(game);
        return;
    }
    case CompletionStage::bonus: step_bonus(game, input); return;
    case CompletionStage::next_level: {
        if (completion.timer == 0) {
            const std::uint8_t next_level = static_cast<std::uint8_t>(game.session.level + 1U);
            const bool available =
                std::ranges::any_of(game.resources.levels, [next_level](const auto& level) {
                    return level.index == next_level;
                });
            if (!available)
                return;
            game.session.level = next_level;
            completion.timer = 1;
            return;
        }
        if (!completion.bonus_transition && ++completion.timer < 5)
            return;

        const Player old_player = game.player;
        const float old_stream_x = game.camera.stream_x;
        const float old_camera_x = game.camera.x;
        const float old_camera_y = game.camera.y;
        const PlayerForm form = game.player.form;
        if (!load_level(game, game.session.level, game.session.expert_mode)) {
            ++game.session.wins;
            game.session.expert_mode = true;
            game.phase = GamePhase::ending;
            return;
        }
        game.player = old_player;
        game.player.form = form;
        game.camera.stream_x = old_stream_x;
        game.camera.x = old_camera_x;
        game.camera.y = old_camera_y;
        game.session.time = 0;
        game.level_start = {
            .delay = 2,
            .timer_start_delay = 0,
        };
        game.phase = GamePhase::level_start;
        return;
    }
    case CompletionStage::ending: return;
    }
}

} // namespace sml
