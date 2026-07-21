#include "tools/scenario_trace.hpp"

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

} // namespace sml::scenario
