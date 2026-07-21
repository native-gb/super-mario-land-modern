#pragma once

#include "game/actors.hpp"
#include "game/entities.hpp"

namespace sml::actor_detail {

struct ActorWorldRules {
    bool persistent_entities{};
    bool streaming_slots{};
    bool territory_limits{};
    bool predictive_floor_probe{};
    bool streamed_collision_edge{};
};

inline constexpr int flyer_aggro_range = 160;
inline constexpr int child_retirement_margin = 64;
inline constexpr std::uint16_t boulder_lifetime_ticks = 20U * 60U;

const ActorResource* definition(const GameState& game, ActorKind actor);
ActorWorldRules world_rules(const GameState& game);
bool actor_solid_at(const GameState& game, int x, int y);
int actor_width(const Entity& entity);
bool direction_belongs_to_cycle(ActorKind actor);
bool horizontally_near(const GameState& game, const Entity& entity, int range);
void initialize_actor(GameState& game, Entity& entity, bool new_spawn);
void transform_actor(GameState& game, Entity& entity, ActorKind actor);
void orient_actor(const GameState& game, Entity& entity, const ActorHeading& heading,
                  bool begins_jump = false);
void move_actor(GameState& game, Entity& entity);
std::optional<std::size_t> reusable_dynamic_record(const EntityWorld& world);
void spawn_child(GameState& game, const Entity& source, ActorKind actor);
void explode_all(GameState& game);
void tick_actor(GameState& game, Entity& entity);
void constrain_expanded_vertical_cycle(Entity& entity);
bool retire_expanded_child(const GameState& game, Entity& entity);
void release_original_slot(EntityWorld& world, Entity& entity);

std::uint32_t score_value(ScoreKind score);
bool apply_hit(GameState& game, Entity& entity, ActorHit hit);
void prepare_defeat_animation(Entity& entity);
void award_defeat(GameState& game, Entity& entity, ScoreKind score);
ActorContacts resolve_actor_contacts_impl(GameState& game, bool defer_player_death);
void step_floaties(GameState& game);

void settle_player_on_platform(GameState& game, bool include_moved_actors);

} // namespace sml::actor_detail
