#include "tools/scenario_trace.hpp"

#include "game/flow.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

namespace sml::scenario {
namespace {

using Json = nlohmann::json;

void load_player(const Json& source, Setup& setup) {
    PlayerSetup& player = setup.player;
    player.power_state = source.at("power_state").get<std::uint8_t>();
    player.power_timer = source.value("power_timer", std::uint8_t{});
    player.superball = source.value("superball", std::uint8_t{});
    if (source.contains("invincibility_timer")) {
        player.invincibility_timer = source.at("invincibility_timer").get<std::uint8_t>();
        player.has_invincibility = true;
    }
    if (source.contains("world_x") || source.contains("world_y")) {
        player.world_x = source.at("world_x").get<int>();
        player.world_y = source.at("world_y").get<int>();
        player.jump_state = source.value("jump_state", std::uint8_t{});
        player.jump_curve = source.value("jump_curve", std::uint8_t{});
        player.grounded = source.value("grounded", false);
        player.has_pose = true;
    }
    setup.has_player = true;
}

void load_game(const Json& source, Setup& setup) {
    GameSetup& game = setup.game;
    game.lives = source.value("lives", std::uint8_t{2});
    game.score = source.value("score", std::uint32_t{});
    game.top_score = source.value("top_score", std::uint32_t{});
    game.continues = source.value("continues", std::uint8_t{});
    game.coins = source.value("coins", std::uint8_t{});
    if (source.contains("time")) {
        game.time = source.at("time").get<std::uint16_t>();
        game.timer_divider = source.value("timer_divider", std::uint8_t{40});
        game.has_timer = true;
    }
    setup.has_game = true;
}

void load_enemy(const Json& source, Setup& setup) {
    setup.enemy = {
        .index = source.at("index").get<std::size_t>(),
        .actor = source.at("actor_id").get<std::uint8_t>(),
        .world_x = source.at("world_x").get<int>(),
        .top_y = source.at("top_y").get<int>(),
        .active = source.value("active", true),
    };
    setup.has_enemy = true;
}

TileSetup load_tile(const Json& source, const char* value_name) {
    return {
        .column = source.at("column").get<std::size_t>(),
        .row = source.at("row").get<std::size_t>(),
        .value = source.at(value_name).get<std::uint8_t>(),
    };
}

GoalSetup load_goal(const Json& source) {
    return {
        .screen_x = source.at("screen_x").get<std::uint8_t>(),
        .y = source.at("y").get<std::uint8_t>(),
        .time = source.at("time").get<std::uint16_t>(),
    };
}

void apply_player_setup(const PlayerSetup& setup, GameState& game) {
    game.player.form = setup.power_state == 2
                           ? (setup.superball == 2 ? PlayerForm::fire : PlayerForm::super)
                           : PlayerForm::small;
    game.player.power_transition = setup.power_state == 1   ? PowerTransition::growing
                                   : setup.power_state == 3 ? PowerTransition::shrinking
                                   : setup.power_state == 4 ? PowerTransition::hurt
                                                            : PowerTransition::none;
    game.player.power_transition_ticks = setup.power_timer;
    game.player.animation = setup.power_state == 2 ? 0x10 : 0;
    game.player.animation_counter = 1;
    game.player.crouched = false;
    game.player.visible = true;
    if (setup.has_invincibility) {
        game.player.invulnerability = setup.invincibility_timer;
        game.player.invincibility_song_active = setup.invincibility_timer != 0;
        game.player.invincibility_song_ticks = setup.invincibility_timer != 0 ? 957 : 0;
    }
    if (!setup.has_pose)
        return;
    game.player.position = {setup.world_x, setup.world_y};
    game.player.jump = static_cast<JumpPhase>(setup.jump_state);
    game.player.jump_curve = setup.jump_curve;
    game.player.jump_restore = 0;
    game.player.grounded = setup.grounded;
    game.player.coyote_ticks = 0;
    game.player.smooth_fall = false;
}

bool apply_enemy_setup(const EnemySetup& setup, GameState& game) {
    if (setup.actor >= game.resources.actors.size() || setup.index > original_actor_slots)
        return false;
    while (game.entities.entities.size() <= setup.index) {
        const std::size_t index = game.entities.entities.size();
        Entity entity;
        entity.id = {static_cast<std::uint32_t>(0x7000'0000U + index)};
        entity.spawn = {game.session.level, static_cast<std::uint16_t>(index)};
        game.entities.entities.push_back(entity);
    }
    Entity& enemy = game.entities.entities[setup.index];
    enemy.actor = setup.actor;
    enemy.authored_actor = setup.actor;
    enemy.position = {setup.world_x, setup.top_y};
    enemy.authored_position = enemy.position;
    initialize_entity(enemy, game.resources.actors);
    enemy.lifecycle = setup.active ? EntityLifecycle::active : EntityLifecycle::waiting;
    enemy.visible = setup.active;
    if (setup.index < original_actor_slots) {
        enemy.original_slot = setup.index;
        game.entities.original.slots[setup.index] = setup.index;
    }
    game.entities.original.next_spawn = game.entities.authored_count;
    return true;
}

bool apply_pipe_setup(std::size_t index, GameState& game) {
    if (game.phase != GamePhase::playing || index >= game.world.pipes.size())
        return false;
    const PipeRoute& route = game.world.pipes[index];
    game.pipe.route = route;
    game.pipe.transition = PipeTransition::entering;
    game.pipe.redraw_ticks = 0;
    game.pipe.music_pending = game.player.invulnerability == 0;
    game.pipe.restored_overworld = false;
    game.camera.stream_x = static_cast<float>((route.column / 20U) * original_view_width);
    game.camera.x = game.camera.stream_x;
    game.pipe.entry_camera_x = static_cast<int>(game.camera.stream_x);
    game.pipe.entry_scroll_x = 0;
    game.player.position.x = static_cast<int>(route.column * tile_size);
    game.pipe.target = level_top + static_cast<int>(route.row * tile_size);
    game.player.position.y = game.pipe.target - 16;
    game.player.jump = JumpPhase::none;
    game.player.jump_curve = 0;
    game.player.jump_restore = 0;
    game.player.grounded = true;
    game.player.momentum = 0;
    game.player.direction = DirectionState::none;
    game.player.movement = MovementMode::stopped;
    game.player.movement_phase = 0;
    return true;
}

bool apply_completion_setup(const GoalSetup& setup, GameState& game) {
    if (game.phase != GamePhase::playing || game.world.location != WorldLocation::overworld ||
        setup.screen_x < 16 || setup.time > 999 || game.world.columns.empty()) {
        return false;
    }
    const int maximum = std::max(world_width(game.world) - original_view_width, 0);
    game.camera.stream_x = static_cast<float>(maximum);
    game.camera.x = game.camera.stream_x;
    game.player.position = {maximum + static_cast<int>(setup.screen_x) - 16,
                            static_cast<int>(setup.y) - 22};
    game.player.jump = JumpPhase::none;
    game.player.jump_curve = 0;
    game.player.jump_restore = 0;
    game.player.grounded = true;
    game.player.facing_left = false;
    game.player.momentum = 6;
    game.player.direction = DirectionState::right;
    game.player.movement = MovementMode::running;
    game.player.movement_phase = 0;
    game.session.time = setup.time;
    game.session.timer_divider = 40;
    begin_level_completion(game);
    return game.phase == GamePhase::level_complete;
}

} // namespace

bool load_setup(const std::filesystem::path& path, Setup& out, std::string& error) {
    std::ifstream input(path);
    if (!input) {
        error = "could not open modern SML scenario setup: " + path.string();
        return false;
    }
    try {
        const Json document = Json::parse(input);
        if (document.value("schema", "") != "native-gb-sml.setup.v1") {
            error = "modern SML setup has an unsupported schema";
            return false;
        }
        Setup loaded;
        loaded.apply_tick = document.at("apply_tick").get<std::uint64_t>();
        if (document.contains("player"))
            load_player(document.at("player"), loaded);
        if (document.contains("game"))
            load_game(document.at("game"), loaded);
        if (document.contains("enemy"))
            load_enemy(document.at("enemy"), loaded);
        if (document.contains("block_item")) {
            loaded.block_item = load_tile(document.at("block_item"), "content");
            loaded.has_block_item = true;
        }
        if (document.contains("level_tile")) {
            loaded.level_tile = load_tile(document.at("level_tile"), "value");
            loaded.has_level_tile = true;
        }
        if (document.contains("completion")) {
            loaded.completion = load_goal(document.at("completion"));
            loaded.has_completion = true;
        }
        if (document.contains("power_up")) {
            loaded.power_up_actor = document.at("power_up").at("replace_actor").get<std::uint8_t>();
            loaded.has_power_up_actor = true;
        }
        if (document.contains("music")) {
            loaded.music = document.at("music").get<std::uint8_t>();
            loaded.has_music = true;
        }
        if (document.contains("win_count")) {
            loaded.win_count = document.at("win_count").get<std::uint8_t>();
            loaded.has_win_count = true;
        }
        if (document.contains("bonus")) {
            loaded.bonus_rotation = document.at("bonus").at("prize_rotation").get<std::uint8_t>();
            loaded.bonus_floor = document.at("bonus").at("start_floor").get<std::uint8_t>();
            loaded.has_bonus = true;
        }
        if (document.contains("pipe_entry")) {
            loaded.pipe_warp = document.at("pipe_entry").at("warp_index").get<std::size_t>();
            loaded.has_pipe_entry = true;
        }
        if (document.contains("expert_mode")) {
            loaded.expert_mode = document.at("expert_mode").get<bool>();
            loaded.has_expert_mode = true;
        }
        out = loaded;
        error.clear();
        return true;
    } catch (const Json::exception& exception) {
        error = "invalid modern SML setup: " + std::string(exception.what());
        return false;
    }
}

bool apply_setup(const Setup& setup, GameState& game, audio::Director& audio, std::string& error) {
    if (setup.has_expert_mode)
        game.session.expert_mode = setup.expert_mode;
    if (setup.has_win_count) {
        if (setup.win_count > 2) {
            error = "modern SML setup contains invalid win-count state";
            return false;
        }
        game.session.wins = setup.win_count;
        game.session.expert_mode = setup.win_count != 0;
    }
    if (setup.has_bonus) {
        if (setup.bonus_rotation >= 4 || setup.bonus_floor >= 4) {
            error = "modern SML setup contains invalid bonus state";
            return false;
        }
        game.bonus.prize_rotation = setup.bonus_rotation;
        game.bonus.start_floor = setup.bonus_floor;
        game.bonus.setup_override = true;
    }
    if (setup.has_player) {
        if (setup.player.power_state > 4 || setup.player.jump_state > 2) {
            error = "modern SML setup contains invalid player state";
            return false;
        }
        apply_player_setup(setup.player, game);
    }
    if (setup.has_music) {
        if (setup.music > 19) {
            error = "modern SML setup contains invalid music state";
            return false;
        }
        audio.selected_music = setup.music;
        set_music(audio.driver, setup.music);
    }
    if (setup.has_game) {
        if (setup.game.lives > 99 || setup.game.continues > 9 || setup.game.coins > 99 ||
            setup.game.score > 999'999 || setup.game.top_score > 999'999 ||
            (setup.game.has_timer && (setup.game.time > 999 || setup.game.timer_divider == 0 ||
                                      setup.game.timer_divider > 40))) {
            error = "modern SML setup contains invalid session state";
            return false;
        }
        game.session.lives = setup.game.lives;
        game.session.score = setup.game.score;
        game.session.top_score = setup.game.top_score;
        game.session.continues = setup.game.continues;
        game.session.coins = setup.game.coins;
        if (setup.game.has_timer) {
            game.session.time = setup.game.time;
            game.session.timer_divider = setup.game.timer_divider;
            game.session.timer_start_delay = 0;
            game.session.timer_warning = TimerWarning::none;
        }
    }
    if (setup.has_power_up_actor) {
        if (!game.power_up.active ||
            (setup.power_up_actor != 0x2A && setup.power_up_actor != 0x2C)) {
            error = "modern SML setup cannot replace the active power-up";
            return false;
        }
        game.power_up.actor = setup.power_up_actor;
    }
    if (setup.has_block_item) {
        BlockState* block = block_at(game.world, setup.block_item.column, setup.block_item.row);
        if (block == nullptr || block->consumed) {
            error = "modern SML setup cannot replace the requested block item";
            return false;
        }
        block->authored.content = setup.block_item.value;
    }
    if (setup.has_level_tile && !set_tile(game.world, setup.level_tile.column, setup.level_tile.row,
                                          setup.level_tile.value)) {
        error = "modern SML setup cannot replace the requested level tile";
        return false;
    }
    if (setup.has_enemy && !apply_enemy_setup(setup.enemy, game)) {
        error = "modern SML setup cannot replace the requested enemy";
        return false;
    }
    if (setup.has_pipe_entry && !apply_pipe_setup(setup.pipe_warp, game)) {
        error = "modern SML setup cannot begin the requested pipe route";
        return false;
    }
    if (setup.has_completion) {
        if (!apply_completion_setup(setup.completion, game)) {
            error = "modern SML setup cannot begin the requested completion";
            return false;
        }
        audio.selected_music = 1;
        set_music(audio.driver, 1);
    }
    error.clear();
    return true;
}

} // namespace sml::scenario
