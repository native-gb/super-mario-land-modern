#pragma once

#include "game/actor_kind.hpp"
#include "game/score.hpp"
#include "game/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace sml {

struct GameState;
struct Entity;

struct ScoreFloaty {
    bool active{};
    ScoreKind score{ScoreKind::none};
    std::uint8_t ttl{};
    std::uint8_t movement_phase{};
    // Original stores X in the cartridge's virtual stream. Expanded stores a
    // world coordinate so a separate wide camera cannot drag the effect.
    Vec2i position;
    bool world_space{};
};

struct CombatState {
    std::uint8_t stomp_chain_timer{};
    std::uint8_t stomp_chain{};
    std::array<ScoreFloaty, 4> score_floaties{};
    std::size_t next_score_floaty{};
    std::uint32_t pending_points{};
    ScoreKind pending_score{ScoreKind::none};
    Vec2i pending_score_position;
};

struct ActorContacts {
    bool player_death_due{};
    int death_sprite_y{};
};

enum class VehicleHit : std::uint8_t {
    immune,
    damaged,
    defeated,
    final_boss_defeated,
};

void step_actors(GameState& game);
ActorContacts resolve_actor_contacts(GameState& game, bool defer_player_death = false);
void step_actors_after_contacts(GameState& game, bool settle_support = true);
void settle_player_on_actor(GameState& game, bool include_moved_actors = true);
void spawn_block_actor(GameState& game, ActorKind actor, Vec2i position);
void spawn_score_floaty(GameState& game, ScoreKind score, Vec2i position);
void step_score_floaties(GameState& game);
void apply_pending_actor_award(GameState& game);
void explode_all_actors(GameState& game);
void hit_actors_above_block(GameState& game);
bool hit_actor_with_superball(GameState& game, Entity& entity);
VehicleHit hit_actor_with_vehicle(GameState& game, Entity& entity,
                                  std::optional<Vec2i> defeat_position = std::nullopt);

} // namespace sml
