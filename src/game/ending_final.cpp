#include "game/ending_internal.hpp"

#include "game/actors.hpp"
#include "game/state.hpp"
#include "game/title.hpp"

#include <array>

namespace sml::ending_detail {
namespace {

constexpr std::array<int, 6> letter_start_x{{0xCC, 0xD4, 0xDC, 0xEC, 0xF4, 0xFC}};
constexpr std::array<int, 6> letter_target_x{{0x3C, 0x44, 0x4C, 0x5C, 0x64, 0x6C}};
constexpr std::size_t credits_page_count = 11;

void step_clouds(GameState& game) {
    for (EndingCloud& cloud : game.ending.clouds) {
        if (cloud.sprite == 0)
            continue;
        cloud.x = (cloud.x - 1) & 0xFF;
        if (cloud.x == 1) {
            cloud.x = 0xFE;
            continue;
        }
        if (cloud.x != 0xE0)
            continue;
        cloud.y =
            static_cast<int>((game.frame_cadence + static_cast<std::uint64_t>(cloud.y)) & 0x7FU);
        if (cloud.y < 0x68)
            cloud.y &= 0x3F;
        cloud.x = 0;
    }
}

void return_to_title(GameState& game) {
    game.session.level = 0;
    game.session.continues = 0;
    game.player.form = PlayerForm::small;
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
            game.events.items.push_back({EventType::ending_effect_requested, {}, 1});
            ending.effect_timer = 0x20;
        }
        if ((ending.timer & 3U) == 0)
            ending.scroll_y = ending.scroll_y == 0 ? 4 : 0;
        if (ending.timer != 0)
            --ending.timer;
        if (ending.timer >= 0x80 || (ending.timer & 0x1FU) != 0)
            return;
        ++ending.counter;
        if (ending.counter < 8U) {
            ending.timer = 0x3F;
            return;
        }
        ending.scroll_y = 0;
        set_stage(game, EndingStage::tatanga_walk_off);
        return;
    case EndingStage::tatanga_walk_off:
        ++ending.player_x;
        if (ending.player_x >= 0xC0)
            set_stage(game, EndingStage::hangar_setup, 0x20);
        return;

    // The hangar is a presentation-only decoded map. Mario and Daisy retain
    // transparent scene coordinates while messages reveal at ROM cadence.
    case EndingStage::hangar_setup:
        ending.scroll_x = 0;
        ending.scroll_y = 0;
        ending.player_x = 0x38;
        ending.player_y = 0x7E;
        ending.daisy_x = 0x78;
        ending.daisy_y = 0x7E;
        ending.player_visible = true;
        ending.daisy_visible = true;
        ending.plane_visible = false;
        ending.message_characters = 0;
        game.player.position.x = static_cast<int>(game.camera.stream_x) + 0x28;
        game.player.position.y = 0x68;
        game.player.form = PlayerForm::super;
        game.player.movement = MovementMode::stopped;
        game.player.animation = 0x10;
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
        if (ending.daisy_x >= 0x44) {
            --ending.daisy_x;
            return;
        }
        ending.heart_x = 0x3A;
        ending.heart_y = 0x70;
        set_stage(game, EndingStage::kiss);
        return;
    case EndingStage::kiss:
        if ((game.frame_cadence & 1U) != 0)
            return;
        --ending.heart_y;
        if (ending.heart_y < 0x20) {
            ending.message_characters = 0;
            set_stage(game, EndingStage::quest_message);
            return;
        }
        if (ending.effect_timer == 0) {
            --ending.heart_x;
            if (ending.heart_x < 0x30)
                ending.effect_timer = 1;
        } else {
            ++ending.heart_x;
            if (ending.heart_x >= 0x50)
                ending.effect_timer = 0;
        }
        return;
    case EndingStage::quest_message:
        if (!reveal_message(game, 20))
            return;
        ending.plane_x = 0xC0;
        ending.plane_y = 0x7E;
        ending.plane_visible = true;
        set_stage(game, EndingStage::walk_to_plane);
        return;

    // Mario and Daisy meet the plane while its opposing motion recreates the
    // cartridge's compact boarding animation.
    case EndingStage::walk_to_plane:
        walk_player_right(game);
        ++ending.daisy_x;
        --ending.plane_x;
        if (ending.plane_x == 0x50)
            ending.player_visible = false;
        if (ending.plane_x == 0x40) {
            ending.daisy_visible = false;
            set_stage(game, EndingStage::prepare_takeoff, 0x40);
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
        if (ending.plane_y == 0x58) {
            set_stage(game, EndingStage::hangar_flight);
            ending.counter = 4;
        }
        return;

    // Four full 8-bit scroll wraps carry the plane through the hangar. The
    // final 33 columns clear into the sky and install deterministic clouds.
    case EndingStage::hangar_flight:
        ending.scroll_x = (ending.scroll_x + 1) & 0xFF;
        if (ending.scroll_x != 0)
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter != 0)
            return;
        set_stage(game, EndingStage::hangar_exit);
        ending.counter = 0x21;
        ending.clouds = {{
            {.x = 0xD0, .y = 0x30, .sprite = 0x29},
            {.x = 0x10, .y = 0x70, .sprite = 0x2A},
            {.x = 0x70, .y = 0x40, .sprite = 0x29},
        }};
        return;
    case EndingStage::hangar_exit:
        ending.scroll_x = (ending.scroll_x + 2) & 0xFF;
        if ((ending.scroll_x & 7) != 0)
            return;
        if (ending.counter != 0)
            --ending.counter;
        if (ending.counter != 0)
            return;
        ending.scroll_x = 0;
        ending.scroll_y = 0;
        ending.credits_page = 0;
        set_stage(game, EndingStage::credits_prepare, 0xF0);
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
        if (ending.scroll_y == 0x20)
            set_stage(game, EndingStage::credits_hold, 0x50);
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
        if (ending.scroll_y != 0x50)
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
        if (ending.plane_x != 0xD0)
            return;
        ending.plane_visible = false;
        ending.letter_x = letter_start_x;
        ++game.session.wins;
        game.session.expert_mode = true;
        set_stage(game, EndingStage::the_end, 0x90);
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
