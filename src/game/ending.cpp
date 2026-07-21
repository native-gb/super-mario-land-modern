#include "game/ending.hpp"
#include "game/ending_internal.hpp"

#include "game/actors.hpp"
#include "game/bonus.hpp"
#include "game/state.hpp"
#include "game/title.hpp"

#include <algorithm>
#include <array>

namespace sml {
namespace ending_detail {

constexpr std::uint8_t monster_curve_apex = 127;
constexpr int scene_floor_y = 126;

constexpr std::array<std::uint8_t, 27> monster_jump_curve{{
    4, 4, 3, 3, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 1, 1, 1, 1, 1,
    1, 1, 0, 1, 0, 1, 0, 0, monster_curve_apex,
}};
bool timer_elapsed(std::uint16_t& timer) {
    // The interrupt decrements the hardware timer before dispatch, so one
    // expires on this update without an extra zero-valued wait.
    if (timer == 0)
        return true;
    --timer;
    return timer == 0;
}

void set_stage(GameState& game, EndingStage stage, std::uint16_t timer) {
    game.ending.stage = stage;
    game.ending.timer = timer;
    game.ending.counter = 0;
    game.ending.effect_timer = 0;
    game.events.items.push_back({EventType::ending_stage_changed, {}, static_cast<int>(stage)});
}

bool reveal_message(GameState& game, std::size_t character_count) {
    EndingState& ending = game.ending;
    if (!timer_elapsed(ending.timer))
        return false;
    if (ending.message_characters >= character_count)
        return true;
    ++ending.message_characters;
    ending.timer = 12;
    return false;
}

void walk_player_right(GameState& game) {
    EndingState& ending = game.ending;
    advance_player_animation(game.player);
    game.player.movement_phase ^= 1U;
    game.player.direction = DirectionState::right;
    game.player.facing_left = false;
    ++game.player.position.x;
    ++game.player.animation_counter;
    ending.player_x = game.player.position.x - static_cast<int>(game.camera.stream_x) + 16;

    // The partially streamed bank-three transition contains two short
    // landings separated by gaps before the Fake Daisy scene.
    int floor_anchor = scene_floor_y;
    if (ending.stage == EndingStage::walk_off) {
        if (ending.player_x <= 154)
            floor_anchor = 94;
        else if (ending.player_x < 158)
            floor_anchor = 0;
        else if (ending.player_x <= 170)
            floor_anchor = 102;
        else if (ending.player_x < 179)
            floor_anchor = 0;
    }
    if (floor_anchor != 0) {
        game.player.position.y = floor_anchor - 22;
        game.player.grounded = true;
        if (game.player.momentum >= 7)
            game.player.momentum = 6;
    } else {
        game.player.position.y += 3;
        game.player.grounded = false;
    }
    ending.player_y = game.player.position.y + 22;
}

void finish_fake_daisy(GameState& game) {
    game.ending = {};
    game.completion.stage = CompletionStage::bonus;
    game.phase = GamePhase::level_complete;
    begin_bonus(game);
}

} // namespace ending_detail

using ending_detail::finish_fake_daisy;
using ending_detail::monster_jump_curve;
using ending_detail::reveal_message;
using ending_detail::scene_floor_y;
using ending_detail::set_stage;
using ending_detail::timer_elapsed;
using ending_detail::walk_player_right;
using ending_detail::wrap_scene_coordinate;

void begin_boss_ending(GameState& game) {
    // World-three exits turn every remaining actor into the shared explosion
    // script before the gate begins opening.
    game.completion.stage = CompletionStage::ending;
    game.phase = GamePhase::ending;
    const int maximum_origin = std::max(game.camera.logical_width - original_view_width, 0);
    const int current_origin = static_cast<int>(game.camera.stream_x - game.camera.x);
    game.ending = {
        .stage = EndingStage::boss_load,
        .timer = 6,
        .player_x = game.player.position.x - static_cast<int>(game.camera.stream_x) + 16,
        .player_y = game.player.position.y + 22,
        .scene_origin_x = std::clamp(current_origin, 0, maximum_origin),
        .player_visible = true,
        .morph_tile = 6,
    };
    explode_all_actors(game);
    game.events.items.push_back({EventType::ending_started, {}, game.session.level});
}

void begin_final_ending(GameState& game) {
    // Tatanga's terminal hit enters the ending directly; it does not run the
    // ordinary score countdown or Fake Daisy route.
    game.completion.stage = CompletionStage::ending;
    game.phase = GamePhase::ending;
    game.ending = {
        .stage = EndingStage::tatanga_dying,
        .timer = 255,
        .effect_timer = 1,
        .player_x = game.player.position.x - static_cast<int>(game.camera.stream_x) + 16,
        .player_y = game.player.position.y + 22,
        .player_visible = true,
        .morph_tile = 6,
    };
    game.events.items.push_back({EventType::ending_started, {}, game.session.level});
}

void step_ending(GameState& game, const StepInput& input) {
    EndingState& ending = game.ending;
    if (ending.stage >= EndingStage::tatanga_dying) {
        ending_detail::step_final_ending(game, input);
        return;
    }
    switch (ending.stage) {
    case EndingStage::none: return;

    // Preserve actor updates while the four gate rows disappear at eight-tick
    // intervals, then walk across the partially replaced terrain.
    case EndingStage::boss_load:
        if (!game.resources.actors.empty())
            step_actors_after_contacts(game);
        if (timer_elapsed(ending.timer))
            set_stage(game, EndingStage::boss_gate_wait, 64);
        return;
    case EndingStage::boss_gate_wait:
        if (!game.resources.actors.empty())
            step_actors_after_contacts(game);
        if (timer_elapsed(ending.timer)) {
            set_stage(game, EndingStage::boss_gate_opening, 8);
            ending.counter = 5;
        }
        return;
    case EndingStage::boss_gate_opening:
        if (!timer_elapsed(ending.timer))
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter == 0) {
            set_stage(game, EndingStage::boss_gate_open, 16);
            return;
        }
        ending.timer = 8;
        game.events.items.push_back(ending_effect_request(EndingEffect::gate_pulse));
        return;
    case EndingStage::boss_gate_open:
        if (timer_elapsed(ending.timer)) {
            game.player.jump = JumpPhase::none;
            set_stage(game, EndingStage::walk_off);
        }
        return;
    case EndingStage::walk_off:
        walk_player_right(game);
        if (ending.player_x >= 192)
            set_stage(game, EndingStage::prepare_fake_daisy, 32);
        return;
    case EndingStage::prepare_fake_daisy:
        if (!timer_elapsed(ending.timer))
            return;
        ending.player_x = 176;
        ending.player_y = scene_floor_y;
        ending.daisy_x = 0;
        ending.daisy_y = scene_floor_y;
        ending.daisy_visible = true;
        game.player.position.x = static_cast<int>(game.camera.stream_x) + ending.player_x - 16;
        game.player.position.y = ending.player_y - 22;
        game.player.pose = PlayerPose::standing;
        set_stage(game, EndingStage::scroll_to_fake_daisy, 161);
        return;

    // The same player and camera world coordinates scroll into the Fake Daisy
    // encounter; the ending does not install a second gameplay level.
    case EndingStage::scroll_to_fake_daisy:
        if (timer_elapsed(ending.timer)) {
            set_stage(game, EndingStage::approach_fake_daisy);
            return;
        }
        ending.scroll_x = wrap_scene_coordinate(ending.scroll_x + 1);
        game.camera.stream_x += 1.0F;
        follow_scripted_stream(game.camera, game.rules, world_width(game.world));
        ending.player_x = game.player.position.x - static_cast<int>(game.camera.stream_x) + 16;
        ending.daisy_x = wrap_scene_coordinate(ending.daisy_x - 1);
        return;
    case EndingStage::approach_fake_daisy:
        walk_player_right(game);
        if (ending.player_x < 76)
            return;
        ending.player_x = 76;
        game.player.pose = PlayerPose::standing;
        ending.message_characters = 0;
        set_stage(game, EndingStage::fake_daisy_message);
        return;
    case EndingStage::fake_daisy_message:
        if (!reveal_message(game, 25))
            return;
        ending.message_characters = 0;
        ending.daisy_visible = false;
        ending.morph_visible = false;
        set_stage(game, EndingStage::fake_daisy_morph, 8);
        ending.counter = 8;
        return;

    // Eight alternating morph frames reveal the world-specific monster. Its
    // inherited jump curve includes the original 64-tick ground pauses.
    case EndingStage::fake_daisy_morph:
        if (!timer_elapsed(ending.timer))
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter == 0) {
            ending.morph_visible = false;
            ending.daisy_visible = true;
            set_stage(game, EndingStage::fake_daisy_monster_leaves);
            ending.daisy_y = scene_floor_y;
            ending.counter = 52;
            return;
        }
        ending.morph_visible = true;
        ending.morph_tile = (ending.counter & 1U) != 0 ? 6 : 7;
        if ((ending.counter & 1U) == 0)
            game.events.items.push_back(ending_effect_request(EndingEffect::morph_noise));
        ending.timer = 8;
        return;
    case EndingStage::fake_daisy_monster_leaves: {
        if (ending.effect_timer != 0) {
            --ending.effect_timer;
            if (ending.effect_timer != 0)
                return;
        }
        const std::size_t curve = ending.counter % 53U;
        if (curve < 26U)
            ending.daisy_y -= monster_jump_curve[curve];
        else if (curve > 26U)
            ending.daisy_y += monster_jump_curve[52U - curve];
        ++ending.counter;
        if (ending.counter == 53U) {
            ending.counter = 0;
            ending.daisy_y = scene_floor_y;
            ending.effect_timer = 64;
        }
        if ((curve & 1U) == 0)
            ++ending.daisy_x;
        if (ending.daisy_x >= 208) {
            ending.daisy_visible = false;
            finish_fake_daisy(game);
        }
        return;
    }
    case EndingStage::tatanga_dying:
    case EndingStage::tatanga_walk_off:
    case EndingStage::hangar_setup:
    case EndingStage::daisy_greeting:
    case EndingStage::daisy_approach:
    case EndingStage::kiss:
    case EndingStage::quest_message:
    case EndingStage::walk_to_plane:
    case EndingStage::prepare_takeoff:
    case EndingStage::takeoff:
    case EndingStage::hangar_flight:
    case EndingStage::hangar_exit:
    case EndingStage::credits_prepare:
    case EndingStage::credits_enter:
    case EndingStage::credits_hold:
    case EndingStage::credits_exit:
    case EndingStage::plane_leaves:
    case EndingStage::the_end: return;
    }
}

std::uint8_t ending_gate_rows_removed(const EndingState& ending) {
    if (ending.stage != EndingStage::boss_gate_opening)
        return ending.stage > EndingStage::boss_gate_opening ? 4 : 0;
    return static_cast<std::uint8_t>(5U - ending.counter);
}

std::uint8_t ending_disintegration_step(const EndingState& ending) {
    if (ending.stage == EndingStage::tatanga_walk_off)
        return 8;
    if (ending.stage != EndingStage::tatanga_dying)
        return 0;
    return static_cast<std::uint8_t>(ending.counter < 8U ? ending.counter : 8U);
}

std::uint8_t ending_hangar_columns_cleared(const EndingState& ending) {
    if (ending.stage > EndingStage::hangar_exit)
        return 33;
    if (ending.stage != EndingStage::hangar_exit)
        return 0;
    return static_cast<std::uint8_t>(33U - ending.counter);
}

bool ending_monster_grounded(const EndingState& ending) {
    return ending.stage == EndingStage::fake_daisy_monster_leaves && ending.effect_timer != 0;
}

} // namespace sml
