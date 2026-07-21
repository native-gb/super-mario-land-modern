#pragma once

#include "game/actors.hpp"
#include "game/bonus.hpp"
#include "game/camera.hpp"
#include "game/completion.hpp"
#include "game/death.hpp"
#include "game/ending.hpp"
#include "game/entities.hpp"
#include "game/game_over.hpp"
#include "game/input.hpp"
#include "game/items.hpp"
#include "game/level_start.hpp"
#include "game/pipe.hpp"
#include "game/player.hpp"
#include "game/powerups.hpp"
#include "game/projectiles.hpp"
#include "game/resources.hpp"
#include "game/rules.hpp"
#include "game/session.hpp"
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

// Complete deterministic ownership is visible at the root. Host-only window,
// renderer, audio, settings storage, and developer UI remain sibling domains.
struct GameState {
    // Immutable decoded content and the live behavior policy.
    GameResources resources;
    GameRules rules;

    // Root simulation clock and dispatcher state.
    std::uint64_t tick{};
    std::uint8_t frame_cadence{};
    GamePhase phase{GamePhase::boot};

    // Campaign and current-level domains.
    Session session;
    LevelStartState level_start;
    Player player;
    World world;
    EntityWorld entities;

    // Live gameplay systems.
    CombatState combat;
    ProjectileState projectiles;
    Camera camera;
    GameEvents events;
    PipeState pipe;

    // Mutually exclusive phase state.
    DeathState death;
    CompletionState completion;
    BonusState bonus;
    GameOverState game_over;
    TitleState title;
    VehicleState vehicle;
    EndingState ending;

    // Block contents and short-lived item presentation state.
    BlockBounce block_bounce;
    ItemEffects item_effects;
    PowerUp power_up;
    std::optional<TilePosition> pending_block_break;
    std::uint8_t pending_coin_award{};
    std::uint8_t pending_life_award{};
    std::uint8_t multi_coin_timer{};

    // Cross-step input and one-shot flags.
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
void step_game(GameState& game, const StepInput& input);
void step_game(GameState& game);

} // namespace sml
