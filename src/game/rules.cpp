#include "game/rules.hpp"

#include <cmath>

namespace sml {

Enhancements enhancements_for(BehaviorPreset preset) {
    if (preset != BehaviorPreset::enhanced)
        return {};
    return {
        .airborne_reversal = true,
        .airborne_run_acceleration = true,
        .crouched_air_steering = true,
        .coyote_time = true,
        .smooth_ledge_fall = true,
        .reversal_jump_fix = true,
        .vehicle_damage_fix = true,
        .star_score_feedback_fix = true,
        .fast_score_conversion = true,
        .polyphonic_effects = true,
        .two_superballs = true,
        .axis_separated_superball_reflection = true,
        .independent_block_actors = true,
        .bonus_climb_animation = true,
        .duplicate_bonus_flower_reward = true,
        .extended_vehicle_projectiles = true,
        .dragonzamasu_patrol_cycle = true,
    };
}

GameRules original_rules() {
    return {};
}

GameRules enhanced_rules() {
    GameRules rules;
    rules.behavior = BehaviorPreset::enhanced;
    rules.enhancements = enhancements_for(rules.behavior);
    return rules;
}

bool valid_zoom(float zoom) {
    return std::isfinite(zoom) && zoom >= 0.125F && zoom <= 8.0F;
}

} // namespace sml
