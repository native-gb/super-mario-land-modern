#include "game/camera.hpp"

#include "game/resources.hpp"

#include <algorithm>
#include <cmath>

namespace sml {
namespace {

float expanded_follow_x(const Camera& camera, Vec2i player, int level_width) {
    // A room narrower than the presentation viewport has no useful scroll
    // range. Put equal empty space on both sides instead of pinning it left.
    if (level_width <= camera.logical_width) {
        return static_cast<float>(level_width - camera.logical_width) / 2.0F;
    }
    const float target = static_cast<float>(player.x - camera.logical_width / 2);
    const float maximum = static_cast<float>(level_width - camera.logical_width);
    return std::clamp(target, 0.0F, maximum);
}

float forward_biased_follow_x(const Camera& camera, Vec2i player, int level_width) {
    if (level_width <= camera.logical_width)
        return static_cast<float>(level_width - camera.logical_width) / 2.0F;

    // Forty percent is a twenty-percent shift from the centered half-screen
    // anchor. The remaining sixty percent consistently shows the authored
    // forward route at every widescreen ratio and zoom.
    const int player_guide = camera.logical_width * 2 / 5;
    const float target = static_cast<float>(player.x - player_guide);
    const float maximum = static_cast<float>(level_width - camera.logical_width);
    return std::clamp(target, 0.0F, maximum);
}

int approach(int value, int target, int amount) {
    if (value < target)
        return std::min(value + amount, target);
    if (value > target)
        return std::max(value - amount, target);
    return value;
}

float smw_follow_x(Camera& camera, Vec2i previous, Vec2i player, int level_width) {
    if (level_width <= camera.logical_width)
        return static_cast<float>(level_width - camera.logical_width) / 2.0F;

    // SMW's player coordinate is the sprite's left edge, as is ours. Its
    // directional focus moves from screen center toward -32 while travelling
    // right and +16 while travelling left. A fixed twelve-pixel buffer
    // surrounds that focus. Keeping these native offsets fixed preserves the
    // same look-ahead at every aspect ratio.
    //
    // Minor opposite-direction corrections stay inside a sixteen-pixel
    // reversal corridor. A committed reversal then moves the focus by one
    // native pixel per tick so the frame does not snap across Mario.
    constexpr int right_focus = -32;
    constexpr int left_focus = 16;
    constexpr int focus_step = 1;
    constexpr int focus_buffer = 12;
    constexpr int reversal_corridor = 16;
    const int moved = player.x - previous.x;
    const CameraBias travel = moved > 0   ? CameraBias::right
                              : moved < 0 ? CameraBias::left
                                          : CameraBias::none;
    if (camera.smw_bias == CameraBias::none && travel != CameraBias::none) {
        camera.smw_bias = travel;
    } else if (travel == camera.smw_bias) {
        camera.smw_reversal_distance = 0;
    } else if (travel != CameraBias::none) {
        camera.smw_reversal_distance += std::abs(moved);
        if (camera.smw_reversal_distance >= reversal_corridor) {
            camera.smw_bias = travel;
            camera.smw_reversal_distance = 0;
        }
    }

    if (travel != CameraBias::none) {
        const int focus_target = camera.smw_bias == CameraBias::left ? left_focus : right_focus;
        camera.smw_focus_offset_x = approach(camera.smw_focus_offset_x, focus_target, focus_step);
    }

    const int focus = camera.logical_width / 2 + camera.smw_focus_offset_x;
    const int left_guide = focus - focus_buffer;
    const int right_guide = focus + focus_buffer;
    const float player_screen_x = static_cast<float>(player.x) - camera.x;
    float target = camera.x;
    if (moved > 0 && player_screen_x > static_cast<float>(right_guide))
        target = static_cast<float>(player.x - right_guide);
    else if (moved < 0 && player_screen_x < static_cast<float>(left_guide))
        target = static_cast<float>(player.x - left_guide);
    const float maximum = static_cast<float>(level_width - camera.logical_width);
    return std::clamp(target, 0.0F, maximum);
}

} // namespace

void configure_camera(Camera& camera, const GameRules& rules, int viewport_width,
                      int viewport_height) {
    camera.viewport_width = std::max(viewport_width, 1);
    camera.viewport_height = std::max(viewport_height, 1);
    camera.zoom = valid_zoom(rules.zoom) ? rules.zoom : 1.0F;
    if (rules.view == ViewLayout::original_frame) {
        camera.logical_width = original_view_width;
        camera.logical_height = original_view_height;
        camera.y = 0.0F;
    } else {
        camera.logical_width = std::max(
            1,
            static_cast<int>(std::ceil(static_cast<float>(camera.viewport_width) / camera.zoom)));
        camera.logical_height = std::max(
            1,
            static_cast<int>(std::ceil(static_cast<float>(camera.viewport_height) / camera.zoom)));
        if (rules.view != ViewLayout::free_debug) {
            // Expanded follow composes the fixed-height stage as one centered
            // world strip. Mario's jump must never move this vertical origin.
            camera.y = static_cast<float>(original_view_height - camera.logical_height) / 2.0F;
        }
    }
}

void follow_player(Camera& camera, const GameRules& rules, Vec2i player, int level_width) {
    if (rules.view == ViewLayout::free_debug)
        return;

    // Original materialization always advances against a 160-pixel forward-
    // only observation, even when a wider independent view surrounds it.
    constexpr int original_follow_x = 65;
    const float stream_target = static_cast<float>(player.x - original_follow_x);
    const float stream_maximum = static_cast<float>(std::max(level_width - original_view_width, 0));
    camera.stream_x = std::max(camera.stream_x, std::clamp(stream_target, 0.0F, stream_maximum));

    center_camera_on_player(camera, rules, player, level_width);
}

void center_camera_on_player(Camera& camera, const GameRules& rules, Vec2i player,
                             int level_width) {
    if (rules.view == ViewLayout::free_debug)
        return;
    camera.smw_focus_offset_x = 0;
    camera.smw_bias = CameraBias::none;
    camera.smw_reversal_distance = 0;
    if (rules.view == ViewLayout::original_frame) {
        camera.x = camera.stream_x;
    } else if (rules.camera_follow == CameraFollow::forward_biased) {
        camera.x = forward_biased_follow_x(camera, player, level_width);
    } else {
        camera.x = expanded_follow_x(camera, player, level_width);
    }
}

void follow_player_motion(Camera& camera, const GameRules& rules, Vec2i previous, Vec2i player,
                          int level_width) {
    if (rules.view == ViewLayout::free_debug)
        return;

    const int old_screen_x = previous.x - static_cast<int>(camera.stream_x);
    const int moved = player.x - previous.x;
    if (moved > 0 && old_screen_x > 64) {
        const float maximum = static_cast<float>(std::max(level_width - original_view_width, 0));
        if (camera.stream_x < maximum) {
            const float available = maximum + 1.0F - camera.stream_x;
            camera.stream_x += std::min(static_cast<float>(moved), std::max(available, 0.0F));
        }
    }

    if (rules.view == ViewLayout::original_frame) {
        camera.x = camera.stream_x;
        return;
    }
    if (rules.camera_follow != CameraFollow::smw_directional) {
        camera.smw_focus_offset_x = 0;
        camera.smw_bias = CameraBias::none;
        camera.smw_reversal_distance = 0;
        camera.x = rules.camera_follow == CameraFollow::forward_biased
                       ? forward_biased_follow_x(camera, player, level_width)
                       : expanded_follow_x(camera, player, level_width);
    } else {
        camera.x = smw_follow_x(camera, previous, player, level_width);
    }
}

void follow_scripted_stream(Camera& camera, const GameRules& rules, int level_width) {
    if (rules.view == ViewLayout::free_debug)
        return;
    if (rules.view == ViewLayout::original_frame) {
        camera.x = camera.stream_x;
        return;
    }

    // Expanded follow places the cartridge's virtual 160-pixel scene inside
    // the larger view. The script still advances only `stream_x`.
    const float margin =
        static_cast<float>(std::max(camera.logical_width - original_view_width, 0)) / 2.0F;
    if (level_width <= camera.logical_width) {
        camera.x = static_cast<float>(level_width - camera.logical_width) / 2.0F;
        return;
    }
    const float maximum = static_cast<float>(level_width - camera.logical_width);
    camera.x = std::clamp(camera.stream_x - margin, 0.0F, maximum);
}

void pan_camera(Camera& camera, float delta_x, float delta_y, int level_width, int level_height) {
    const float maximum_x = static_cast<float>(std::max(level_width - camera.logical_width, 0));
    const float maximum_y = static_cast<float>(std::max(level_height - camera.logical_height, 0));
    camera.x = std::clamp(camera.x + delta_x, 0.0F, maximum_x);
    camera.y = std::clamp(camera.y + delta_y, 0.0F, maximum_y);
}

Recti visible_world(const Camera& camera) {
    return {
        .x = static_cast<int>(std::floor(camera.x)),
        .y = static_cast<int>(std::floor(camera.y)),
        .width = camera.logical_width,
        .height = camera.logical_height,
    };
}

} // namespace sml
