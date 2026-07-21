#include "tools/scenario_observation_internal.hpp"

namespace sml::scenario {
namespace {

std::uint8_t observed_bonus_prize(BonusPrize prize) {
    switch (prize) {
    case BonusPrize::none: return 0;
    case BonusPrize::blank: return 0x2C;
    case BonusPrize::one_life: return 1;
    case BonusPrize::two_lives: return 2;
    case BonusPrize::three_lives: return 3;
    case BonusPrize::flower: return 0xE5;
    }
    return 0;
}

std::uint8_t observed_bonus_award(const BonusState& bonus) {
    switch (bonus.award_stage) {
    case BonusAwardStage::none: return 0;
    case BonusAwardStage::hold: return 1;
    case BonusAwardStage::lives: return static_cast<std::uint8_t>(bonus.lives_remaining + 1U);
    case BonusAwardStage::flower:
        return static_cast<std::uint8_t>(0x10U + bonus.flower_animation_step);
    }
    return 0;
}

std::uint8_t observed_player_animation(const GameState& game) {
    if (game.vehicle.mode == VehicleMode::marine_pop)
        return 0x0A;
    if (game.vehicle.mode == VehicleMode::sky_pop)
        return 0x0C;

    std::uint8_t pose{};
    switch (game.player.pose) {
    case PlayerPose::standing: pose = 0; break;
    case PlayerPose::walk_one: pose = 1; break;
    case PlayerPose::walk_two: pose = 2; break;
    case PlayerPose::walk_three: pose = 3; break;
    case PlayerPose::jumping: pose = 4; break;
    case PlayerPose::skidding: pose = 5; break;
    case PlayerPose::crouching: pose = 8; break;
    }
    const std::uint8_t body = game.player.body == PlayerBody::large ? 0x10U : 0U;
    return static_cast<std::uint8_t>(body + pose);
}

} // namespace

std::string observation_json(const GameState& game, const audio::Director& audio,
                             std::uint64_t scenario_tick, const StepInput& input,
                             ObservationMemory& memory) {
    using namespace observation_detail;

    const bool bonus_active =
        game.bonus.stage != BonusStage::none && game.bonus.stage != BonusStage::exit;
    Json prizes = Json::array();
    for (const BonusPrize prize : game.bonus.prizes)
        prizes.push_back(bonus_active ? observed_bonus_prize(prize) : 0);

    const Json slots = enemy_slots(game);
    const int camera = observed_camera(game);
    const int scroll = observed_scroll(game, camera);
    const int screen_x = observed_player_screen_x(game);
    const std::uint8_t level = game.phase == GamePhase::title &&
                                       (game.title.setup_delay == 1 || game.title.setup_delay == 2)
                                   ? 0x0C
                               : game.phase == GamePhase::title ? game.title.selected_level
                                                                : game.session.level;
    const std::uint8_t world_level_source =
        game.phase == GamePhase::title ? game.title.selected_level : game.session.level;

    const Json result = {
        {"schema", "gbre.observation.v1"},
        {"side", "native"},
        {"clock",
         {{"simulation_tick", game.tick},
          {"scenario_tick", scenario_tick},
          {"frame_cadence", game.frame_cadence}}},
        {"input", {{"held", button_bits(input.held)}, {"pressed", button_bits(input.pressed)}}},
        {"flow",
         {{"phase", phase_name(game.phase)},
          {"error", "None"},
          {"paused", game.paused},
          {"demo_mode", game.title.demo.active},
          {"attract_timer",
           game.title.demo.active ? game.title.demo.timer : game.title.attract_timer},
          {"demo_selection", game.title.demo.selection},
          {"level_index", level},
          {"world_level", static_cast<std::uint8_t>((world_level_source / 3U + 1U) * 16U +
                                                    world_level_source % 3U + 1U)},
          {"location",
           game.world.location == WorldLocation::overworld ? "Overworld" : "Underground"},
          {"room", game.pipe.route && (game.pipe.transition == PipeTransition::entering ||
                                       game.pipe.transition == PipeTransition::loading_room)
                       ? game.pipe.route->room
                       : game.world.room},
          {"pipe_transition", pipe_name(game.pipe.transition)},
          {"pipe_target", game.pipe.target},
          {"vehicle_mode", vehicle_name(game.vehicle.mode)},
          {"final_boss_defeated", game.vehicle.final_boss_defeated},
          {"completion", completion_name(game.completion.stage)},
          {"ending_state", static_cast<std::uint8_t>(game.ending.stage)},
          {"ending", ending_name(game.ending.stage)},
          {"ending_timer", game.ending.timer},
          {"death", death_name(game)},
          {"death_y", game.death.sprite_y},
          {"game_over_y", game.game_over.window_y}}},
        {"player",
         {{"screen_x", screen_x},
          {"world_x", screen_x + scroll},
          {"y", game.player.position.y + 22},
          {"animation", observed_player_animation(game)},
          {"animation_counter", game.player.animation_counter},
          {"facing", game.player.facing_left ? 0x20 : 0},
          {"jump_state", static_cast<std::uint8_t>(game.player.jump)},
          {"jump_curve", game.player.jump_curve},
          {"jump_restore", game.player.jump_restore},
          {"grounded", game.player.grounded},
          {"momentum", game.player.momentum},
          {"direction", direction_value(game.player.direction)},
          {"movement_mode", static_cast<std::uint8_t>(game.player.movement)},
          {"movement_phase", game.player.movement_phase},
          {"power_state", player_power_state(game.player)},
          {"superball", game.player.form == PlayerForm::fire ? 2 : 0},
          {"visible", game.player.visible},
          {"large_sprite", game.player.form != PlayerForm::small},
          {"crouching", game.player.crouched},
          {"invincibility_timer", game.player.invulnerability}}},
        {"bonus",
         {{"stage", bonus_name(game.bonus.stage)},
          {"x", bonus_active ? (game.bonus.life_icon_visible ? 0x58 : game.bonus.player_x) : 0},
          {"y", bonus_active
                    ? (game.bonus.life_icon_visible ? game.bonus.life_icon_y : game.bonus.player_y)
                    : 0},
          {"ladder", bonus_active ? game.bonus.ladder_status : 0},
          {"prize_state", bonus_active ? observed_bonus_award(game.bonus) : 0},
          {"prizes", prizes},
          {"end_timer", bonus_active ? game.bonus.end_timer : 0},
          {"animation_timer", bonus_active ? game.bonus.animation_timer : 0},
          {"life_animation", bonus_active ? game.bonus.life_animation_stage : 0},
          {"life_icon_y", bonus_active ? game.bonus.life_icon_y : 0}}},
        {"world",
         {{"scroll_x", static_cast<std::uint8_t>(scroll)},
          {"camera_world_x", camera},
          {"active_enemies", slots.size()},
          {"enemy_slots", slots},
          {"w1_1_first_item_tile", tile_at(game.world, 22, 9)},
          {"multi_coin_timer", game.multi_coin_timer},
          {"stomp_chain_timer", game.combat.stomp_chain_timer},
          {"stomp_chain", game.combat.stomp_chain}}},
        {"game",
         {{"expert_mode", game.session.expert_mode},
          {"win_count", game.session.wins},
          {"score", game.session.score},
          {"top_score", game.session.top_score},
          {"coins", game.session.coins},
          {"lives", game.session.lives},
          {"continues", game.session.continues},
          {"continue_selected", game.title.continue_selected},
          {"time", game.session.time},
          {"timer_divider", game.session.timer_divider},
          {"timer_warning", timer_name(game.session.timer_warning)},
          {"music",
           game.player.invincibility_song_active && game.player.invincibility_song_ticks != 0 ? 0x0C
           : game.phase == GamePhase::game_over && audio.selected_music == 0x10
               ? (game.game_over.music_pending || game.game_over.music_ticks == 0 ? 0 : 0x10)
           : audio.selected_music == 2 &&
                   (game.death.stage == DeathStage::pre_death || game.death.music_ticks != 0)
               ? 2
               : audio.driver.active_music},
          {"noise_request", last_event_value(game, EventType::actor_noise_requested)},
          {"pulse_request", last_event_value(game, EventType::actor_pulse_requested)}}},
        {"ending_visual",
         {{"player_x", game.ending.player_x},
          {"player_y", game.ending.player_y},
          {"daisy_x", game.ending.daisy_x},
          {"daisy_y", game.ending.daisy_y},
          {"scroll_x", game.ending.scroll_x},
          {"scroll_y", game.ending.scroll_y}}},
        {"actors", actor_observation(game, memory)},
        {"events", Json::array()},
    };
    return result.dump();
}

} // namespace sml::scenario
