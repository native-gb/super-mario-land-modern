#include "tools/scenario_trace.hpp"

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

namespace sml::scenario {
namespace {

using Json = nlohmann::json;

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

bool entity_alive(const Entity& entity) {
    return entity.lifecycle == EntityLifecycle::entering ||
           entity.lifecycle == EntityLifecycle::active;
}

std::uint8_t entity_script(const GameState& game, const Entity& entity) {
    if (entity.actor >= game.resources.actors.size())
        return 0;
    const ActorResource& actor = game.resources.actors[entity.actor];
    if (entity.command >= actor.commands.size())
        return 0;
    return actor.commands[entity.command].script_offset;
}

Json enemy_json(const GameState& game, const Entity& entity, std::size_t slot) {
    return {
        {"slot", slot},
        {"id", entity.actor},
        {"speed", entity.speed},
        {"y", entity.position.y + 16},
        {"x",
         static_cast<std::uint8_t>(entity.position.x - static_cast<int>(game.camera.stream_x) + 8)},
        {"script", entity_script(game, entity)},
        {"orientation", entity.orientation},
        {"sprite", entity.sprite},
        {"flags", entity.flags},
        {"duration", entity.duration},
        {"subcounter", entity.subcounter},
        {"dimensions", entity.dimensions},
        {"carrying", entity.carrying_player ? 1 : 0},
        {"health", entity.health},
    };
}

Json enemy_slots(const GameState& game) {
    Json result = Json::array();
    for (std::size_t slot = 0; slot < game.entities.original.slots.size(); ++slot) {
        const std::optional<std::size_t> index = game.entities.original.slots[slot];
        if (!index || *index >= game.entities.entities.size())
            continue;
        const Entity& entity = game.entities.entities[*index];
        if (entity_alive(entity))
            result.push_back(enemy_json(game, entity, slot));
    }
    return result;
}

const Entity* reserved_actor(const GameState& game) {
    if (game.entities.entities.size() <= original_actor_slots)
        return nullptr;
    const Entity& entity = game.entities.entities[original_actor_slots];
    return entity_alive(entity) && !entity.original_slot ? &entity : nullptr;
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

Json actor_observation(const GameState& game, ObservationMemory& memory) {
    const Entity* reserved = reserved_actor(game);
    const PowerUp& item = game.power_up;
    if (item.active) {
        memory.power_up = item;
        memory.have_power_up = true;
    }
    const PowerUp& values = memory.have_power_up ? memory.power_up : item;
    const bool active = reserved != nullptr || item.active;
    const int camera = observed_camera(game);
    Json superballs = Json::array();
    for (const Superball& ball : game.projectiles.superballs) {
        if (!ball.active)
            continue;
        superballs.push_back({{"status", ball.status},
                              {"cooldown", 12},
                              {"ttl", ball.ttl},
                              {"x", static_cast<std::uint8_t>(ball.world_x - camera)},
                              {"y", ball.y},
                              {"tile", 0x60}});
    }
    const Superball& first = game.projectiles.superballs.front();
    Json fragments = Json::array();
    for (const BlockFragment& fragment : game.item_effects.block_fragments) {
        fragments.push_back({{"active", fragment.active},
                             {"status", fragment.status},
                             {"curve", fragment.curve},
                             {"x", static_cast<std::uint8_t>(fragment.position.x)},
                             {"y", fragment.position.y},
                             {"moving_left", fragment.moving_left}});
    }
    Json vehicle = Json::array();
    for (const VehicleProjectile& projectile : game.vehicle.projectiles) {
        vehicle.push_back({{"active", projectile.active},
                           {"status", projectile.status},
                           {"x", projectile.active ? projectile.screen_x : 0},
                           {"y", projectile.active ? projectile.y : 0}});
    }
    return {
        {"power_up",
         {{"active", active},
          {"id", reserved != nullptr ? reserved->actor : item.actor},
          {"speed", reserved != nullptr ? reserved->speed : values.speed},
          {"x", static_cast<std::uint8_t>(reserved != nullptr ? reserved->position.x - camera + 8
                                                              : values.world_x - camera)},
          {"y", reserved != nullptr ? reserved->position.y + 16 : values.y},
          {"script", reserved != nullptr ? entity_script(game, *reserved) : values.script},
          {"orientation", reserved != nullptr ? reserved->orientation : values.orientation},
          {"sprite", reserved != nullptr ? reserved->sprite : values.sprite},
          {"flags", reserved != nullptr ? reserved->flags : values.flags},
          {"duration", reserved != nullptr ? reserved->duration : values.duration},
          {"subcounter", reserved != nullptr ? reserved->subcounter : values.subcounter},
          {"dimensions",
           reserved != nullptr ? reserved->dimensions : (memory.have_power_up ? 0x11 : 0)}}},
        {"superball",
         {{"active", first.active},
          {"status", first.status},
          {"cooldown", 12},
          {"ttl", first.ttl},
          {"x", static_cast<std::uint8_t>(first.world_x - camera)},
          {"y", first.y},
          {"tile", 0x60}}},
        {"superballs", superballs},
        {"block_fragments", fragments},
        {"vehicle_projectiles", vehicle},
    };
}

std::uint8_t last_event_value(const GameState& game, EventType type) {
    for (auto event = game.events.items.rbegin(); event != game.events.items.rend(); ++event) {
        if (event->type == type)
            return static_cast<std::uint8_t>(event->value);
    }
    return 0;
}

} // namespace

std::string observation_json(const GameState& game, const audio::Director& audio,
                             std::uint64_t scenario_tick, const StepInput& input,
                             ObservationMemory& memory) {
    const bool bonus_active =
        game.bonus.stage != BonusStage::none && game.bonus.stage != BonusStage::exit;
    Json prizes = Json::array();
    for (const std::uint8_t prize : game.bonus.prizes)
        prizes.push_back(bonus_active ? prize : 0);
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
          {"animation", game.player.animation},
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
          {"prize_state", bonus_active ? game.bonus.prize_state : 0},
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
