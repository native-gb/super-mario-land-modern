#pragma once

#include "game/actors.hpp"
#include "game/bonus.hpp"
#include "game/camera.hpp"
#include "game/ending.hpp"
#include "game/entities.hpp"
#include "game/flow.hpp"
#include "game/input.hpp"
#include "game/items.hpp"
#include "game/player.hpp"
#include "game/powerups.hpp"
#include "game/projectiles.hpp"
#include "game/resources.hpp"
#include "game/rules.hpp"
#include "game/title.hpp"
#include "game/vehicle.hpp"
#include "game/world.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace sml {

enum class GamePhase {
    boot,
    title,
    level_start,
    playing,
    player_dying,
    level_complete,
    game_over,
    ending,
};

enum class TimerWarning : std::uint8_t { none, under_100, under_50, expired, timeout };

enum class PipeTransition : std::uint8_t {
    none,
    entering,
    loading_room,
    leaving_room,
    emerging,
};

struct PipeState {
    PipeTransition transition{PipeTransition::none};
    std::optional<PipeRoute> route;
    int target{};
    int entry_camera_x{};
    int entry_scroll_x{};
    std::uint8_t redraw_ticks{};
    bool music_pending{};
    bool restored_overworld{};
};

struct Session {
    std::uint8_t level{};
    std::uint8_t lives{2};
    std::uint8_t coins{};
    std::uint8_t wins{};
    std::uint8_t continues{};
    std::uint8_t continue_level{};
    std::uint32_t score{};
    std::uint32_t top_score{};
    int time{400};
    std::uint8_t timer_divider{40};
    std::uint8_t timer_start_delay{12};
    TimerWarning timer_warning{TimerWarning::none};
    bool expert_mode{};
};

struct StateSetup {
    std::uint8_t level{};
    std::uint8_t checkpoint{};
    PlayerForm form{PlayerForm::small};
    std::uint8_t lives{2};
    std::uint8_t coins{};
    std::uint32_t score{};
    int time{400};
    bool expert{};
};

struct LevelStartState {
    std::uint8_t delay{};
    bool pending_life_loss{};
    bool from_death{};
    std::uint8_t timer_start_delay{12};
};

// Complete deterministic ownership is visible at the root. Host-only window,
// renderer, audio, settings storage, and developer UI remain sibling domains.
struct GameState {
    GameResources resources;
    GameRules rules;
    std::uint64_t tick{};
    std::uint8_t frame_cadence{};
    GamePhase phase{GamePhase::boot};
    Session session;
    LevelStartState level_start;
    Player player;
    World world;
    EntityWorld entities;
    CombatState combat;
    ProjectileState projectiles;
    Camera camera;
    GameEvents events;
    PipeState pipe;
    DeathState death;
    CompletionState completion;
    BonusState bonus;
    GameOverState game_over;
    TitleState title;
    VehicleState vehicle;
    EndingState ending;
    BlockBounce block_bounce;
    ItemEffects item_effects;
    PowerUp power_up;
    std::optional<TileMutation> pending_block_break;
    std::uint8_t pending_coin_award{};
    std::uint8_t pending_life_award{};
    std::uint8_t multi_coin_timer{};
    bool death_music_started{};
    Buttons previous_input;
    bool paused{};
};

void reset_game(GameState& game);
void start_game(GameState& game, GameResources resources, GameRules rules = original_rules());
void apply_runtime_rules(GameState& game, const GameRules& rules);
bool load_level(GameState& game, std::uint8_t level, bool expert_mode = false);
bool start_level(GameState& game, std::uint8_t level, bool expert_mode = false);
bool apply_state_setup(GameState& game, const StateSetup& setup);
bool begin_pipe_route(GameState& game, std::size_t route_index);
bool try_begin_pipe_entry(GameState& game, const StepInput& input);
bool try_begin_room_exit(GameState& game, const StepInput& input);
void step_pipe_transition(GameState& game, const StepInput& input);
void add_score(GameState& game, std::uint32_t amount);
void add_lives(GameState& game, unsigned amount);
void add_coin(GameState& game);
bool lose_life(GameState& game);
void step_timer(GameState& game);
void step_game(GameState& game, const StepInput& input);
void step_game(GameState& game);

} // namespace sml
