#pragma once

namespace sml {

enum class BehaviorPreset { original, enhanced, custom_rules };
enum class WorldPolicy { original_streaming, expanded_persistent };
enum class ViewLayout { original_frame, expanded_follow, fullscreen, free_debug };
enum class CameraFollow { centered, forward_biased, smw_directional };
enum class BacktrackingPolicy { allowed, forward_lock };

inline constexpr float default_expanded_zoom = 5.0F;

struct Enhancements {
    bool airborne_reversal{};
    bool airborne_run_acceleration{};
    bool crouched_air_steering{};
    bool coyote_time{};
    bool smooth_ledge_fall{};
    bool reversal_jump_fix{};
    bool vehicle_damage_fix{};
    bool star_score_feedback_fix{};
    bool fast_score_conversion{};
    bool polyphonic_effects{};
    bool two_superballs{};
    bool axis_separated_superball_reflection{};
    bool independent_block_actors{};
    bool bonus_climb_animation{};
    bool duplicate_bonus_flower_reward{};
    bool extended_vehicle_projectiles{};
    bool dragonzamasu_patrol_cycle{};

    bool operator==(const Enhancements&) const = default;
};

struct GameRules {
    BehaviorPreset behavior{BehaviorPreset::original};
    WorldPolicy world{WorldPolicy::original_streaming};
    ViewLayout view{ViewLayout::original_frame};
    CameraFollow camera_follow{CameraFollow::centered};
    BacktrackingPolicy backtracking{BacktrackingPolicy::allowed};
    Enhancements enhancements{};
    bool infinite_lives{};
    // Five native pixels per source pixel fills a 720-pixel-tall window while
    // leaving a useful widescreen margin around the original 160-pixel view.
    float zoom{default_expanded_zoom};

    bool operator==(const GameRules&) const = default;
};

Enhancements enhancements_for(BehaviorPreset preset);
GameRules original_rules();
GameRules enhanced_rules();
bool valid_zoom(float zoom);

} // namespace sml
