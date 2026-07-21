#include "game/actors_internal.hpp"
#include "game/state.hpp"

namespace sml {
namespace {

constexpr ActorPolicy policy(EntrancePolicy entrance = EntrancePolicy::already_present,
                             TerritoryResponse territory = TerritoryResponse::none,
                             ExpandedLifetime lifetime = ExpandedLifetime::authored_persistent,
                             int before = 160, int after = 160, int activation = 256) {
    return {entrance, territory, lifetime, before, after, activation};
}

constexpr std::array<ActorPolicy, actor_kind_count> actor_policies{{
    policy({}, TerritoryResponse::reverse, {}, 128, 176), // chibibo
    policy({}, {}, ExpandedLifetime::transient),          // chibibo_stomped
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                       // pakkun_flower
    policy({}, {}, ExpandedLifetime::parented),           // ganchan_support
    policy({}, TerritoryResponse::reverse, {}, 128, 176), // nokobon
    policy({}, {}, ExpandedLifetime::transient),          // nokobon_bomb
    policy(EntrancePolicy::emerge_from_pipe, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24), // genkotsu
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           32, 32), // platform_source
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // king_totomesu
    policy(EntrancePolicy::launch_from_perch, TerritoryResponse::perch, ExpandedLifetime::fixture,
           48, 48), // pompon_flower
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 160,
           160), // horizontal_platform
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96), // vertical_platform
    policy(EntrancePolicy::fall_from_above, {}, ExpandedLifetime::transient, 48,
           48), // falling_slab
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::relaunch,
           ExpandedLifetime::authored_persistent, 48, 48),                     // unknown_0d
    policy({}, TerritoryResponse::return_to_center, {}, 104, 0),               // kumo
    policy({}, {}, ExpandedLifetime::transient),                               // kumo_stomped
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // honen
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_11
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_12
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96), // lift
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96, 96), // ascending_lift
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_15
    policy({}, TerritoryResponse::reverse, {}, 128, 176),                      // mekabon
    policy({}, {}, ExpandedLifetime::parented),                                // mekabon_head
    policy({}, {}, ExpandedLifetime::parented),                                // mekabon_body
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_19
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320),                                                               // dragonzamasu
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_1b
    policy({}, {}, ExpandedLifetime::transient),                               // mekabon_stomped
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // yurarin
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // fire_breath
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_1f
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // gunion
    policy({}, {}, ExpandedLifetime::transient),                               // gunion_explosion
    policy({}, {}, ExpandedLifetime::parented),                                // gunion_fireball
    policy({}, {}, ExpandedLifetime::parented),                                // fireball
    policy({}, TerritoryResponse::reverse, {}, 144, 192),                      // yurarin_boo
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::perch, ExpandedLifetime::fixture, 48,
           48),                                                                // suu
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_26
    policy({}, {}, ExpandedLifetime::transient),                               // explosion
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented), // mushroom_emerging
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // mushroom
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // heart_emerging
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // heart
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // star_emerging
    policy(EntrancePolicy::rise_from_terrain, {}, ExpandedLifetime::parented),    // flower_growing
    policy({}, TerritoryResponse::perch, ExpandedLifetime::parented, 16, 16),     // flower
    policy({}, TerritoryResponse::perch, ExpandedLifetime::fixture, 32, 32),      // torion_launcher
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented),    // torion
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::reverse,
           ExpandedLifetime::authored_persistent, 128, 176, 184), // tokotoko
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320),                                                                  // hiyoihoi
    policy({}, {}, ExpandedLifetime::parented),                                   // unknown_33
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 128, 176), // star
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::relaunch,
           ExpandedLifetime::authored_persistent, 40, 40),                   // falling_spike
    policy({}, TerritoryResponse::perch, ExpandedLifetime::fixture, 16, 16), // drop_block
    policy(EntrancePolicy::fall_from_above, {}, ExpandedLifetime::parented), // falling_drop_block
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 112,
           112), // diagonal_platform_ne
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 112,
           112), // diagonal_platform_nw
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96,
           96), // small_vertical_platform
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::fixture, 96,
           96), // small_horizontal_platform
    policy(EntrancePolicy::fall_from_above, TerritoryResponse::reverse,
           ExpandedLifetime::authored_persistent, 144, 192, 184),  // batadon
    policy({}, {}, ExpandedLifetime::transient),                   // batadon_stomped
    policy({}, {}, ExpandedLifetime::parented),                    // unknown_3e
    policy({}, TerritoryResponse::reverse, {}, 128, 176),          // gao_or_nyololin
    policy({}, {}, ExpandedLifetime::transient),                   // gao_or_tokotoko_stomped
    policy({}, {}, ExpandedLifetime::parented),                    // unknown_41
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192), // bunbun
    policy({}, {}, ExpandedLifetime::transient),                   // bunbun_stomped
    policy({}, {}, ExpandedLifetime::parented),                    // unknown_44
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented),    // arrow
    policy({}, {}, ExpandedLifetime::parented),                                   // unknown_46
    policy({}, TerritoryResponse::reverse, ExpandedLifetime::parented, 112, 112), // ganchan
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::encounter, 176, 176,
           320), // tamao
    policy(EntrancePolicy::emerge_from_pipe, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                                            // pipe_cannon
    policy({}, {}, ExpandedLifetime::parented),                                // pipe_cannon_shot
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // gira
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_4c
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_4d
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_4e
    policy({}, {}, ExpandedLifetime::parented),                                // defeated_boss
    policy({}, {}, ExpandedLifetime::parented),                                // unknown_50
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // pompon_spore
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // roketon
    policy({}, TerritoryResponse::return_to_center, {}, 160, 192),             // chicken
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::fixture, 48, 48),   // roto_disc
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::perch, ExpandedLifetime::fixture,
           24, 24),                                       // reverse_pakkun_flower
    policy({}, TerritoryResponse::reverse, {}, 128, 176), // pionpi
    policy({}, {}, ExpandedLifetime::transient),          // pionpi_stomped
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // dragonzamasu_fire
    policy({}, TerritoryResponse::orbit, ExpandedLifetime::fixture, 48, 48),   // chikako
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // diagonal_gira
    policy(EntrancePolicy::rise_from_terrain, TerritoryResponse::return_to_center,
           ExpandedLifetime::parented, 176, 176, 320),                         // tatanga_rising
    policy(EntrancePolicy::launch_from_perch, {}, ExpandedLifetime::parented), // cannonball
    policy({}, {}, ExpandedLifetime::parented),                                // small_cannonball_a
    policy({}, {}, ExpandedLifetime::parented),                                // small_cannonball_b
    policy({}, {}, ExpandedLifetime::parented),                                // small_cannonball_c
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // tatanga
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::encounter, 176, 176,
           320), // biokinton
    policy({}, TerritoryResponse::return_to_center, ExpandedLifetime::parented, 176, 176,
           320), // tatanga_positioning
}};

} // namespace

ActorPolicy actor_policy(ActorKind actor) {
    const std::size_t index = actor_index(actor);
    return index < actor_policies.size() ? actor_policies[index] : ActorPolicy{};
}

} // namespace sml

namespace sml::actor_detail {

ActorWorldRules world_rules(const GameState& game) {
    const bool persistent = game.rules.world == WorldPolicy::expanded_persistent;
    return {
        .persistent_entities = persistent,
        .streaming_slots = !persistent,
        .territory_limits = persistent,
        .predictive_floor_probe = persistent,
        .streamed_collision_edge = !persistent,
    };
}

} // namespace sml::actor_detail
