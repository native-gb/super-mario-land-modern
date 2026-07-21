#pragma once

#include "game/actor_kind.hpp"
#include "game/audio_cues.hpp"
#include "game/bonus_prize.hpp"
#include "game/score.hpp"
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
    ActorKind actor{ActorKind::chibibo};
    ScoreKind score{ScoreKind::none};
    NoiseCueId noise_cue{};
    PulseCueId pulse_cue{};
    MusicCueId music_cue{};
    EndingEffect ending_effect{EndingEffect::explosion};
    BonusPrize bonus_prize{BonusPrize::none};
};

inline GameEvent actor_event(EventType type, EntityId entity, ActorKind actor) {
    return {.type = type, .entity = entity, .actor = actor};
}

inline GameEvent score_event(EventType type, EntityId entity, ScoreKind score) {
    return {.type = type, .entity = entity, .score = score};
}

inline GameEvent noise_request(EntityId entity, NoiseCueId cue) {
    return {.type = EventType::actor_noise_requested, .entity = entity, .noise_cue = cue};
}

inline GameEvent pulse_request(EntityId entity, PulseCueId cue) {
    return {.type = EventType::actor_pulse_requested, .entity = entity, .pulse_cue = cue};
}

inline GameEvent music_request(EntityId entity, MusicCueId cue) {
    return {.type = EventType::actor_music_requested, .entity = entity, .music_cue = cue};
}

inline GameEvent ending_effect_request(EndingEffect effect) {
    return {.type = EventType::ending_effect_requested, .ending_effect = effect};
}

struct GameEvents {
    std::vector<GameEvent> items;

    void clear() {
        items.clear();
    }
};

} // namespace sml
