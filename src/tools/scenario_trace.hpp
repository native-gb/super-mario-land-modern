#pragma once

#include "audio/director.hpp"
#include "game/state.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace sml::scenario {

struct InputEvent {
    std::uint64_t tick{};
    Buttons buttons;
};

struct PlayerSetup {
    std::uint8_t power_state{};
    std::uint8_t power_timer{};
    std::uint8_t superball{};
    std::uint8_t invincibility_timer{};
    int world_x{};
    int world_y{};
    std::uint8_t jump_state{};
    std::uint8_t jump_curve{};
    bool grounded{};
    bool has_pose{};
    bool has_invincibility{};
};

struct GameSetup {
    std::uint8_t lives{2};
    std::uint32_t score{};
    std::uint32_t top_score{};
    std::uint8_t continues{};
    std::uint8_t coins{};
    std::uint16_t time{};
    std::uint8_t timer_divider{40};
    bool has_timer{};
};

struct EnemySetup {
    std::size_t index{};
    std::uint8_t actor{};
    int world_x{};
    int top_y{};
    bool active{true};
};

struct TileSetup {
    std::size_t column{};
    std::size_t row{};
    std::uint8_t value{};
};

struct GoalSetup {
    std::uint8_t screen_x{};
    std::uint8_t y{};
    std::uint16_t time{};
};

// This typed setup mirrors the private, ROM-bound semantic fixtures. It is a
// developer-tool boundary and never enters replay or ordinary game state.
struct Setup {
    std::uint64_t apply_tick{};
    PlayerSetup player;
    GameSetup game;
    EnemySetup enemy;
    TileSetup block_item;
    TileSetup level_tile;
    GoalSetup completion;
    std::uint8_t power_up_actor{};
    std::uint8_t music{};
    std::uint8_t win_count{};
    std::uint8_t bonus_rotation{};
    std::uint8_t bonus_floor{};
    std::size_t pipe_warp{};
    bool has_player{};
    bool has_game{};
    bool has_enemy{};
    bool has_block_item{};
    bool has_level_tile{};
    bool has_completion{};
    bool has_power_up_actor{};
    bool has_music{};
    bool has_win_count{};
    bool has_bonus{};
    bool has_pipe_entry{};
    bool has_expert_mode{};
    bool expert_mode{};
};

struct ObservationMemory {
    PowerUp power_up;
    bool have_power_up{};
};

bool load_setup(const std::filesystem::path& path, Setup& out, std::string& error);
bool load_inputs(const std::filesystem::path& path, std::vector<InputEvent>& out,
                 std::string& error);
GameRules scenario_rules();
void configure_scenario_camera(GameState& game);
bool apply_setup(const Setup& setup, GameState& game, audio::Director& audio, std::string& error);
std::string observation_json(const GameState& game, const audio::Director& audio,
                             std::uint64_t scenario_tick, const StepInput& input,
                             ObservationMemory& memory);

} // namespace sml::scenario
