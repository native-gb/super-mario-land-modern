#pragma once

#include "game/resources.hpp"
#include "game/rules.hpp"
#include "game/types.hpp"

#include <cstdint>

namespace sml {

enum class CameraBias : std::uint8_t { none, left, right };

struct Camera {
    // `stream_x` is the faithful 160-pixel gameplay observation used by
    // Original spawning and retirement. `x` is only the presentation view.
    float stream_x{};
    float x{};
    float y{};
    int viewport_width{160};
    int viewport_height{144};
    int logical_width{160};
    int logical_height{144};
    float zoom{1.0F};
    // SMW shifts a fixed-width horizontal focus region toward the direction
    // of travel. Store its offset from center so resizing cannot stretch it.
    int smw_focus_offset_x{};
    CameraBias smw_bias{CameraBias::none};
    int smw_reversal_distance{};
};

void configure_camera(Camera& camera, const GameRules& rules, int viewport_width,
                      int viewport_height);
void follow_player(Camera& camera, const GameRules& rules, Vec2i player, int level_width);
void center_camera_on_player(Camera& camera, const GameRules& rules, Vec2i player, int level_width);
void follow_player_motion(Camera& camera, const GameRules& rules, Vec2i previous, Vec2i player,
                          int level_width);
void follow_scripted_stream(Camera& camera, const GameRules& rules, int level_width);
void pan_camera(Camera& camera, float delta_x, float delta_y, int level_width,
                int level_height = original_view_height);
Recti visible_world(const Camera& camera);

} // namespace sml
