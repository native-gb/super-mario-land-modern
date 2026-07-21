#pragma once

#include "game/events.hpp"
#include "game/resources.hpp"
#include "game/rules.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sml {

enum class EntityLifecycle : std::uint8_t {
    waiting,
    entering,
    active,
    defeated,
    consumed,
    completed,
};

enum class EntrancePolicy : std::uint8_t {
    already_present,
    walk_from_territory_edge,
    fall_from_above,
    rise_from_terrain,
    emerge_from_pipe,
    launch_from_perch,
};

enum class TerritoryResponse : std::uint8_t {
    none,
    reverse,
    idle,
    return_to_center,
    perch,
    orbit,
    relaunch,
    sleep,
};

enum class ExpandedLifetime : std::uint8_t {
    authored_persistent,
    fixture,
    parented,
    transient,
    encounter,
};

struct Territory {
    int left{};
    int right{};
    TerritoryResponse response{TerritoryResponse::none};
};

struct Entity {
    // Stable authored identity and current actor form.
    EntityId id;
    SpawnId spawn;
    ActorKind actor{ActorKind::chibibo};
    ActorKind authored_actor{ActorKind::chibibo};

    // World-policy lifecycle, entrance, and patrol envelope.
    EntityLifecycle lifecycle{EntityLifecycle::waiting};
    EntrancePolicy entrance{EntrancePolicy::already_present};
    ExpandedLifetime expanded_lifetime{ExpandedLifetime::authored_persistent};
    Territory territory;
    Vec2i authored_position;
    Vec2i position;
    Vec2i velocity;
    int trigger_x{};
    int activation_before{24};
    std::uint8_t progress{};

    // Decoded collision and combat traits.
    int health{};
    ScoreKind reward{ScoreKind::none};
    ActorMovementRules movement;
    ActorBounds bounds;

    // Live actor-program motion and presentation state.
    Vec2i speed;
    bool moving_right{};
    bool moving_down{};
    ActorFrameId frame;
    std::size_t command{};
    std::uint8_t duration{};
    std::uint8_t motion_phase{};
    std::uint8_t motion_interval{};
    std::uint8_t jump_patrol_step{};
    std::uint8_t behavior_timer{};
    std::uint16_t entrance_ticks{};
    std::uint16_t lifetime_ticks{};

    // Runtime ownership and one-step interaction flags.
    std::optional<std::size_t> original_slot;
    std::optional<EntityId> parent;
    bool expert_only{};
    bool facing_right{};
    bool carrying_player{};
    bool consumed_support_this_tick{};
    bool defeat_sequence{};
    bool respawn_guarded{};
    bool visible{};
};

struct OriginalEntityState {
    std::size_t next_spawn{};
    std::array<std::optional<std::size_t>, original_actor_slots> slots{};
};

struct EntityWorld {
    // Authored records occupy the stable prefix; dynamic children reuse only
    // completed records beyond it.
    std::vector<Entity> entities;
    std::size_t authored_count{};

    // Original streaming cursor/slots are inert under persistent policy.
    OriginalEntityState original;
    std::uint32_t next_dynamic_id{2'147'483'648U};
};

struct ActorPolicy {
    EntrancePolicy entrance{EntrancePolicy::already_present};
    TerritoryResponse territory{TerritoryResponse::none};
    ExpandedLifetime lifetime{ExpandedLifetime::authored_persistent};
    int territory_before{160};
    int territory_after{160};
    int activation_before{192};
};

ActorPolicy actor_policy(ActorKind actor);
void initialize_entity(Entity& entity, const std::vector<ActorResource>& actors,
                       bool preview = false);
void seed_entities(EntityWorld& world, const LevelResource& level,
                   const std::vector<ActorResource>& actors = {});
void reset_entities(EntityWorld& world, WorldPolicy policy, int checkpoint_x);
void activate_entities(EntityWorld& world, WorldPolicy policy, bool expert_mode, int player_x,
                       int original_camera_x, const std::vector<ActorResource>& actors,
                       GameEvents& events);
void step_entity_entrance(Entity& entity);
void update_entity_visibility(EntityWorld& world, Recti view, WorldPolicy policy);

} // namespace sml
