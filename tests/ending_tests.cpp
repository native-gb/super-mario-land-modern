#include "game/encounter.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <cstdlib>

namespace {

void expect(bool condition) {
    if (!condition)
        std::abort();
}

sml::LevelResource level(std::uint8_t index) {
    sml::LevelResource result;
    result.index = index;
    result.world = static_cast<std::uint8_t>(index / 3U + 1U);
    result.columns.resize(200);
    for (sml::AuthoredColumn& column : result.columns) {
        column.tiles.fill(0x2C);
        if (index != 11) {
            column.tiles[14] = 0x60;
            column.tiles[15] = 0x61;
        }
    }
    return result;
}

sml::GameResources campaign() {
    return {
        .levels = {level(2), level(3), level(11)},
        .actors = {},
        .demos = {},
    };
}

void enter_boss_ending(sml::GameState& game) {
    sml::begin_level_completion(game);
    game.session.time = 0;
    game.completion.timer = 0;
    sml::step_game(game);
    expect(game.completion.stage == sml::CompletionStage::score_countdown);
    game.completion.timer = 0;
    sml::step_game(game);
    expect(game.completion.stage == sml::CompletionStage::delay);
    game.completion.timer = 0;
    sml::step_game(game);
    expect(game.phase == sml::GamePhase::ending &&
           game.ending.stage == sml::EndingStage::boss_load);
}

void expect_same_boss_script(const sml::GameState& first, const sml::GameState& second) {
    expect(first.phase == second.phase && first.completion.stage == second.completion.stage &&
           first.completion.timer == second.completion.timer &&
           first.ending.stage == second.ending.stage && first.ending.timer == second.ending.timer &&
           first.ending.counter == second.ending.counter &&
           first.ending.message_characters == second.ending.message_characters &&
           first.ending.scroll_x == second.ending.scroll_x &&
           first.ending.player_x == second.ending.player_x &&
           first.ending.player_y == second.ending.player_y &&
           first.ending.daisy_x == second.ending.daisy_x &&
           first.ending.daisy_y == second.ending.daisy_y &&
           first.player.position == second.player.position &&
           first.camera.stream_x == second.camera.stream_x);
}

} // namespace

int main() {
    sml::GameState world_boss;
    sml::start_game(world_boss, campaign());
    expect(sml::start_level(world_boss, 2));
    enter_boss_ending(world_boss);
    expect(sml::encounter_policy(world_boss).kind == sml::EncounterKind::boss_ending &&
           sml::encounter_policy(world_boss).stream == sml::StreamDriver::held &&
           sml::encounter_policy(world_boss).composition ==
               sml::EncounterComposition::centered_native_scene);

    bool saw_gate = false;
    bool saw_message = false;
    bool saw_morph_six = false;
    bool saw_morph_seven = false;
    bool saw_monster = false;
    for (int tick = 0; tick < 4'000 && world_boss.completion.stage != sml::CompletionStage::bonus;
         ++tick) {
        sml::step_game(world_boss);
        saw_gate = saw_gate || world_boss.ending.stage == sml::EndingStage::boss_gate_opening;
        saw_message =
            saw_message || world_boss.ending.stage == sml::EndingStage::fake_daisy_message;
        if (world_boss.ending.stage == sml::EndingStage::fake_daisy_morph &&
            world_boss.ending.morph_visible) {
            saw_morph_six = saw_morph_six || world_boss.ending.morph_tile == 6;
            saw_morph_seven = saw_morph_seven || world_boss.ending.morph_tile == 7;
        }
        saw_monster =
            saw_monster || world_boss.ending.stage == sml::EndingStage::fake_daisy_monster_leaves;
    }
    expect(saw_gate && saw_message && saw_morph_six && saw_morph_seven && saw_monster);
    expect(world_boss.phase == sml::GamePhase::level_complete &&
           world_boss.completion.stage == sml::CompletionStage::bonus &&
           world_boss.ending.stage == sml::EndingStage::none);

    // The gate/Fake Daisy script owns a virtual 160-pixel stream, never the
    // expanded view. A freely panned camera leaves every script state
    // identical and remains where the user put it while that stream advances.
    sml::GameState faithful_script;
    sml::start_game(faithful_script, campaign());
    expect(sml::start_level(faithful_script, 2));
    enter_boss_ending(faithful_script);

    sml::GameRules free_rules = sml::original_rules();
    free_rules.world = sml::WorldPolicy::expanded_persistent;
    free_rules.view = sml::ViewLayout::free_debug;
    sml::GameState free_script;
    sml::start_game(free_script, campaign(), free_rules);
    expect(sml::start_level(free_script, 2));
    sml::configure_camera(free_script.camera, free_script.rules, 320, 144);
    free_script.camera.x = 17.0F;
    enter_boss_ending(free_script);

    bool saw_script_scroll = false;
    for (int tick = 0;
         tick < 4'000 && faithful_script.completion.stage != sml::CompletionStage::bonus; ++tick) {
        expect_same_boss_script(faithful_script, free_script);
        if (faithful_script.ending.stage == sml::EndingStage::scroll_to_fake_daisy) {
            saw_script_scroll = true;
            expect(sml::encounter_policy(faithful_script).stream ==
                       sml::StreamDriver::ending_script &&
                   free_script.camera.x == 17.0F);
        }
        sml::step_game(faithful_script);
        sml::step_game(free_script);
    }
    expect(saw_script_scroll);
    expect_same_boss_script(faithful_script, free_script);

    // Entering the widescreen boss ending retains the presentation alignment
    // from the final gameplay frame instead of snapping the virtual scene to a
    // different horizontal origin.
    sml::GameRules aligned_rules = sml::enhanced_rules();
    aligned_rules.world = sml::WorldPolicy::expanded_persistent;
    aligned_rules.view = sml::ViewLayout::expanded_follow;
    aligned_rules.camera_follow = sml::CameraFollow::smw_directional;
    sml::GameState aligned_script;
    sml::start_game(aligned_script, campaign(), aligned_rules);
    expect(sml::start_level(aligned_script, 2));
    sml::configure_camera(aligned_script.camera, aligned_script.rules, 1'280, 720);
    aligned_script.camera.stream_x = 600.0F;
    aligned_script.camera.x = 557.0F;
    aligned_script.player.position.x = 700;
    enter_boss_ending(aligned_script);
    expect(aligned_script.ending.scene_origin_x == 43 &&
           sml::encounter_scene_origin(aligned_script).x == 43);

    // Tatanga's route is distinct: it skips score conversion and drives the
    // complete hangar, Daisy, takeoff, credits, and THE END state sequence.
    sml::GameState final;
    sml::start_game(final, campaign());
    expect(sml::start_level(final, 11));
    final.vehicle.final_boss_defeated = true;
    sml::begin_level_completion(final);
    final.completion.timer = 0;
    sml::step_game(final);
    expect(final.phase == sml::GamePhase::ending &&
           final.ending.stage == sml::EndingStage::tatanga_dying);
    expect(sml::encounter_policy(final).kind == sml::EncounterKind::final_boss_ending);

    bool saw_disintegration = false;
    bool saw_hangar = false;
    bool saw_greeting = false;
    bool saw_takeoff = false;
    bool saw_cloud_motion = false;
    bool saw_credits = false;
    int first_cloud_x = -1;
    for (int tick = 0; tick < 12'000 && final.ending.stage != sml::EndingStage::the_end; ++tick) {
        sml::step_game(final);
        saw_disintegration =
            saw_disintegration || sml::ending_disintegration_step(final.ending) == 8;
        saw_hangar = saw_hangar || final.ending.stage == sml::EndingStage::hangar_setup;
        saw_greeting = saw_greeting || final.ending.stage == sml::EndingStage::daisy_greeting;
        saw_takeoff = saw_takeoff || final.ending.stage == sml::EndingStage::takeoff;
        saw_credits = saw_credits || final.ending.stage == sml::EndingStage::credits_hold;
        if (final.ending.clouds.front().kind != sml::EndingCloudKind::none) {
            if (first_cloud_x < 0)
                first_cloud_x = final.ending.clouds.front().x;
            else
                saw_cloud_motion =
                    saw_cloud_motion || final.ending.clouds.front().x != first_cloud_x;
        }
    }
    expect(saw_disintegration && saw_hangar && saw_greeting && saw_takeoff && saw_cloud_motion &&
           saw_credits);
    expect(final.ending.stage == sml::EndingStage::the_end && final.session.wins == 1 &&
           final.session.expert_mode);
    expect(sml::encounter_policy(final).composition ==
           sml::EncounterComposition::centered_native_scene);

    // THE END waits for its timer and six sequential letters, then accepts
    // any newly pressed control without clearing expert unlock or win count.
    for (int tick = 0; tick < 1'000; ++tick)
        sml::step_game(final);
    expect(final.phase == sml::GamePhase::ending);
    sml::step_game(final, {.held = {.jump = true}, .pressed = {.jump = true}});
    expect(final.phase == sml::GamePhase::title && final.session.level == 0 &&
           final.session.wins == 1 && final.session.expert_mode);

    return 0;
}
