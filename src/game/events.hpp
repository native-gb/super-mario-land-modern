#pragma once

#include "game/types.hpp"

#include <cstdint>
#include <vector>

namespace sml {

enum class EventType : std::uint8_t {
    title_entered,
    game_started,
    demo_started,
    demo_ended,
    bonus_started,
    bonus_prize_awarded,
    bonus_completed,
    level_prepared,
    level_started,
    entity_activated,
    entity_retired,
    pause_changed,
    software_reset,
    room_entered,
    room_exited,
    score_changed,
    coin_collected,
    life_changed,
    timer_warning,
    time_up,
    block_hit,
    block_broken,
    block_content_released,
    power_up_collected,
    invincibility_started,
    invincibility_ended,
    checkpoint_changed,
    player_damaged,
    player_died,
    level_completed,
    game_over,
    actor_spawned,
    actor_transformed,
    actor_noise_requested,
    actor_pulse_requested,
    actor_music_requested,
    explosion_requested,
    actor_defeated,
    player_jumped,
    player_stomped,
    superball_fired,
    superball_hit,
    vehicle_shot_fired,
    vehicle_boss_hit,
    boss_hit,
    final_boss_defeated,
    ending_started,
    ending_stage_changed,
    ending_effect_requested,
};

struct GameEvent {
    EventType type{};
    EntityId entity{};
    int value{};
};

struct GameEvents {
    std::vector<GameEvent> items;

    void clear() {
        items.clear();
    }
};

} // namespace sml
