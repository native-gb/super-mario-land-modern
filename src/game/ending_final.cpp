#include "game/ending_internal.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"
#include "game/title.hpp"

#include <array>

namespace sml::ending_detail {
namespace {

constexpr std::array<int, 6> letter_start_x{{204, 212, 220, 236, 244, 252}};
constexpr std::array<int, 6> letter_target_x{{60, 68, 76, 92, 100, 108}};
constexpr std::size_t credits_page_count = 11;
constexpr int scene_floor_y = 126;

void step_clouds(GameState& game) {
    for (EndingCloud& cloud : game.ending.clouds) {
        if (cloud.kind == EndingCloudKind::none)
            continue;
        cloud.x = wrap_scene_coordinate(cloud.x - 1);
        if (cloud.x == 1) {
            cloud.x = 254;
            continue;
        }
        if (cloud.x != 224)
            continue;
        cloud.y =
            static_cast<int>((game.frame_cadence + static_cast<std::uint64_t>(cloud.y)) % 128U);
        if (cloud.y < 104)
            cloud.y %= 64;
        cloud.x = 0;
    }
}

void return_to_title(GameState& game) {
    game.session.level = 0;
    game.session.continues = 0;
    game.player.form = PlayerForm::small;
    game.player.body = PlayerBody::small;
    game.player.pose = PlayerPose::standing;
    game.player.power_transition = PowerTransition::none;
    game.vehicle = {};
    game.completion = {};
    game.ending = {};
    prepare_title(game);
}

bool any_pressed(const Buttons& buttons) {
    return buttons.left || buttons.right || buttons.up || buttons.down || buttons.jump ||
           buttons.run || buttons.powerball || buttons.start || buttons.select;
}

} // namespace

void step_final_ending(GameState& game, const StepInput& input) {
    EndingState& ending = game.ending;
    if (ending.stage >= EndingStage::hangar_exit)
        step_clouds(game);

    switch (ending.stage) {
    // The terminal Tatanga actor disintegrates the current level in eight
    // waves before the Sky Pop crosses the right edge.
    case EndingStage::tatanga_dying:
        if (!game.resources.actors.empty())
            step_actors_after_contacts(game);
        if (ending.effect_timer != 0)
            --ending.effect_timer;
        if (ending.effect_timer == 0) {
            game.events.items.push_back(ending_effect_request(EndingEffect::explosion));
            ending.effect_timer = 32;
        }
        if ((ending.timer & 3U) == 0)
            ending.scroll_y = ending.scroll_y == 0 ? 4 : 0;
        if (ending.timer != 0)
            --ending.timer;
        if (ending.timer >= 128 || (ending.timer & 31U) != 0)
            return;
        ++ending.counter;
        if (ending.counter < 8U) {
            ending.timer = 63;
            return;
        }
        ending.scroll_y = 0;
        set_stage(game, EndingStage::tatanga_walk_off);
        return;
    case EndingStage::tatanga_walk_off:
        ++ending.player_x;
        if (ending.player_x >= 192)
            set_stage(game, EndingStage::hangar_setup, 32);
        return;

    // The hangar is a presentation-only decoded map. Mario and Daisy retain
    // transparent scene coordinates while messages reveal at ROM cadence.
    case EndingStage::hangar_setup:
        ending.scroll_x = 0;
        ending.scroll_y = 0;
        ending.player_x = 56;
        ending.player_y = scene_floor_y;
        ending.daisy_x = 120;
        ending.daisy_y = scene_floor_y;
        ending.player_visible = true;
        ending.daisy_visible = true;
        ending.plane_visible = false;
        ending.message_characters = 0;
        game.player.position.x = static_cast<int>(game.camera.stream_x) + 40;
        game.player.position.y = 104;
        game.player.form = PlayerForm::super;
        game.player.body = PlayerBody::large;
        game.player.movement = MovementMode::stopped;
        game.player.pose = PlayerPose::standing;
        game.player.animation_counter = 0;
        game.player.grounded = true;
        set_stage(game, EndingStage::daisy_greeting);
        return;
    case EndingStage::daisy_greeting:
        if (reveal_message(game, 14)) {
            ending.message_characters = 0;
            set_stage(game, EndingStage::daisy_approach);
        }
        return;
    case EndingStage::daisy_approach:
        (void)reveal_message(game, 16);
        if ((game.frame_cadence & 3U) != 0)
            return;
        if (ending.daisy_x >= 68) {
            --ending.daisy_x;
            return;
        }
        ending.heart_x = 58;
        ending.heart_y = 112;
        set_stage(game, EndingStage::kiss);
        return;
    case EndingStage::kiss:
        if ((game.frame_cadence & 1U) != 0)
            return;
        --ending.heart_y;
        if (ending.heart_y < 32) {
            ending.message_characters = 0;
            set_stage(game, EndingStage::quest_message);
            return;
        }
        if (ending.effect_timer == 0) {
            --ending.heart_x;
            if (ending.heart_x < 48)
                ending.effect_timer = 1;
        } else {
            ++ending.heart_x;
            if (ending.heart_x >= 80)
                ending.effect_timer = 0;
        }
        return;
    case EndingStage::quest_message:
        if (!reveal_message(game, 20))
            return;
        ending.plane_x = 192;
        ending.plane_y = scene_floor_y;
        ending.plane_visible = true;
        set_stage(game, EndingStage::walk_to_plane);
        return;

    // Mario and Daisy meet the plane while its opposing motion recreates the
    // cartridge's compact boarding animation.
    case EndingStage::walk_to_plane:
        walk_player_right(game);
        ++ending.daisy_x;
        --ending.plane_x;
        if (ending.plane_x == 80)
            ending.player_visible = false;
        if (ending.plane_x == 64) {
            ending.daisy_visible = false;
            set_stage(game, EndingStage::prepare_takeoff, 64);
        }
        return;
    case EndingStage::prepare_takeoff:
        if (ending.timer != 0) {
            --ending.timer;
            return;
        }
        ending.player_visible = false;
        set_stage(game, EndingStage::takeoff);
        return;
    case EndingStage::takeoff:
        if ((game.frame_cadence & 1U) != 0)
            return;
        --ending.plane_y;
        if (ending.plane_y == 88) {
            set_stage(game, EndingStage::hangar_flight);
            ending.counter = 4;
        }
        return;

    // Four full 8-bit scroll wraps carry the plane through the hangar. The
    // final 33 columns clear into the sky and install deterministic clouds.
    case EndingStage::hangar_flight:
        ending.scroll_x = wrap_scene_coordinate(ending.scroll_x + 1);
        if (ending.scroll_x != 0)
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter != 0)
            return;
        set_stage(game, EndingStage::hangar_exit);
        ending.counter = 33;
        ending.clouds = {{
            {.x = 208, .y = 48, .kind = EndingCloudKind::small},
            {.x = 16, .y = 112, .kind = EndingCloudKind::large},
            {.x = 112, .y = 64, .kind = EndingCloudKind::small},
        }};
        return;
    case EndingStage::hangar_exit:
        ending.scroll_x = wrap_scene_coordinate(ending.scroll_x + 2);
        if ((ending.scroll_x & 7) != 0)
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter != 0)
            return;
        ending.scroll_x = 0;
        ending.scroll_y = 0;
        ending.credits_page = 0;
        set_stage(game, EndingStage::credits_prepare, 240);
        return;

    // Each of the eleven immutable credit pages enters, holds, and exits on
    // the same four-tick vertical cadence.
    case EndingStage::credits_prepare:
        if (ending.timer != 0) {
            --ending.timer;
            return;
        }
        set_stage(game, EndingStage::credits_enter);
        return;
    case EndingStage::credits_enter:
        if ((game.frame_cadence & 3U) != 0)
            return;
        ++ending.scroll_y;
        if (ending.scroll_y == 32)
            set_stage(game, EndingStage::credits_hold, 80);
        return;
    case EndingStage::credits_hold:
        if (ending.timer != 0) {
            --ending.timer;
            return;
        }
        set_stage(game, EndingStage::credits_exit);
        return;
    case EndingStage::credits_exit:
        if ((game.frame_cadence & 3U) != 0)
            return;
        ++ending.scroll_y;
        if (ending.scroll_y != 80)
            return;
        ending.scroll_y = 0;
        if (ending.credits_page + 1U < credits_page_count) {
            ++ending.credits_page;
            set_stage(game, EndingStage::credits_prepare);
        } else {
            set_stage(game, EndingStage::plane_leaves);
        }
        return;

    // Win/expert state changes exactly once when the plane clears the scene.
    // THE END then converges six letters sequentially before accepting input.
    case EndingStage::plane_leaves:
        ++ending.plane_x;
        if (ending.plane_x != 208)
            return;
        ending.plane_visible = false;
        ending.letter_x = letter_start_x;
        ++game.session.wins;
        game.session.expert_mode = true;
        set_stage(game, EndingStage::the_end, 144);
        return;
    case EndingStage::the_end:
        if (ending.timer != 0) {
            --ending.timer;
            return;
        }
        for (std::size_t index = 0; index < ending.letter_x.size(); ++index) {
            if (ending.letter_x[index] == letter_target_x[index])
                continue;
            ending.letter_x[index] -= 3;
            return;
        }
        if (any_pressed(input.pressed))
            return_to_title(game);
        return;

    case EndingStage::none:
    case EndingStage::boss_load:
    case EndingStage::boss_gate_wait:
    case EndingStage::boss_gate_opening:
    case EndingStage::boss_gate_open:
    case EndingStage::walk_off:
    case EndingStage::prepare_fake_daisy:
    case EndingStage::scroll_to_fake_daisy:
    case EndingStage::approach_fake_daisy:
    case EndingStage::fake_daisy_message:
    case EndingStage::fake_daisy_morph:
    case EndingStage::fake_daisy_monster_leaves: return;
    }
}

} // namespace sml::ending_detail
