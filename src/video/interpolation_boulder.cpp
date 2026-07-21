#include "video/interpolation_internal.hpp"

#include <algorithm>
#include <cmath>

namespace sml::video {
namespace interpolation_detail {
namespace {

MotionPoint boulder_step(const Entity& entity) {
    const float x = static_cast<float>(entity.speed.x) * (entity.moving_right ? 1.0F : -1.0F);
    const float y = static_cast<float>(entity.speed.y) * (entity.moving_down ? 1.0F : -1.0F);
    return {x, y};
}

} // namespace

MotionPoint boulder_cadence_adjustment(const MotionView& view, const Entity& entity) {
    if (entity.actor != ActorKind::ganchan)
        return {};
    const EntityMotion* previous = previous_entity(view, entity);
    if (previous == nullptr)
        return {};

    const unsigned target = entity.motion_interval;
    const unsigned phase = entity.motion_phase;
    if (phase == 0) {
        // The sparse interval already presented this arrival. Avoid moving
        // backward when deterministic actor state catches up.
        const MotionPoint ordinary = mix(previous->position, entity.position, view.alpha);
        return {static_cast<float>(entity.position.x) - ordinary.x,
                static_cast<float>(entity.position.y) - ordinary.y};
    }
    if (target == 0)
        return {};

    // Spread the next known integer step through its fractional wait while
    // collision state remains fixed at the cartridge cadence.
    const float progress = std::clamp(
        (static_cast<float>(phase - 1U) + view.alpha) / static_cast<float>(target), 0.0F, 1.0F);
    const MotionPoint step = boulder_step(entity);
    return {step.x * progress, step.y * progress};
}

const Entity* carried_boulder(const MotionView& view) {
    if (!compatible(view))
        return nullptr;
    const auto found =
        std::ranges::find_if(view.current->entities.entities, [](const Entity& entity) {
            return entity.actor == ActorKind::ganchan &&
                   entity.lifecycle == EntityLifecycle::active && entity.carrying_player;
        });
    if (found == view.current->entities.entities.end())
        return nullptr;
    const EntityMotion* previous = previous_entity(view, *found);
    return previous != nullptr && previous->carrying_player ? &*found : nullptr;
}

float carried_camera_adjustment(const MotionView& view, const Entity& support,
                                MotionPoint adjustment) {
    const EntityMotion* previous = previous_entity(view, support);
    if (previous == nullptr || adjustment.x == 0.0F)
        return 0.0F;

    const unsigned phase = support.motion_phase;
    if (phase == 0) {
        const float support_step = static_cast<float>(support.position.x - previous->position.x);
        const float camera_step = view.current->camera.x - view.previous->camera_x;
        if (support_step == 0.0F || camera_step * support_step <= 0.0F)
            return 0.0F;
        const float carried_step =
            std::copysign(std::min(std::abs(camera_step), std::abs(support_step)), support_step);
        return carried_step * (1.0F - view.alpha);
    }

    if (view.current->rules.view == ViewLayout::original_frame ||
        view.current->rules.view == ViewLayout::free_debug) {
        return 0.0F;
    }
    const float maximum = static_cast<float>(
        std::max(world_width(view.current->world) - view.current->camera.logical_width, 0));
    float target = view.current->camera.x;
    if (view.current->rules.camera_follow != CameraFollow::smw_directional) {
        target = std::clamp(target + adjustment.x, 0.0F, maximum);
    } else {
        constexpr int focus_buffer = 12;
        const int focus =
            view.current->camera.logical_width / 2 + view.current->camera.smw_focus_offset_x;
        const float player_x = static_cast<float>(view.current->player.position.x) + adjustment.x;
        const float screen_x = player_x - view.current->camera.x;
        if (adjustment.x > 0.0F && screen_x > static_cast<float>(focus + focus_buffer)) {
            target = player_x - static_cast<float>(focus + focus_buffer);
        } else if (adjustment.x < 0.0F && screen_x < static_cast<float>(focus - focus_buffer)) {
            target = player_x - static_cast<float>(focus - focus_buffer);
        }
        target = std::clamp(target, 0.0F, maximum);
    }
    return target - view.current->camera.x;
}

} // namespace interpolation_detail

float camera_x(const MotionView& view) {
    using namespace interpolation_detail;
    if (!compatible(view))
        return view.current == nullptr ? 0.0F : view.current->camera.x;
    float position = mix(view.previous->camera_x, view.current->camera.x, view.alpha);
    if (const Entity* support = carried_boulder(view)) {
        position +=
            carried_camera_adjustment(view, *support, boulder_cadence_adjustment(view, *support));
    }
    return position;
}

float camera_y(const MotionView& view) {
    using namespace interpolation_detail;
    if (!compatible(view))
        return view.current == nullptr ? 0.0F : view.current->camera.y;
    return mix(view.previous->camera_y, view.current->camera.y, view.alpha);
}

MotionPoint player_position(const MotionView& view) {
    using namespace interpolation_detail;
    if (!compatible(view)) {
        const Vec2i current = view.current == nullptr ? Vec2i{} : view.current->player.position;
        return {static_cast<float>(current.x), static_cast<float>(current.y)};
    }
    MotionPoint position = mix(view.previous->player, view.current->player.position, view.alpha);
    if (const Entity* support = carried_boulder(view)) {
        const MotionPoint adjustment = boulder_cadence_adjustment(view, *support);
        position.x += adjustment.x;
        position.y += adjustment.y;
    }
    return position;
}

MotionPoint entity_position(const MotionView& view, const Entity& entity) {
    using namespace interpolation_detail;
    MotionPoint position = ordinary_entity_position(view, entity);
    const MotionPoint adjustment = boulder_cadence_adjustment(view, entity);
    position.x += adjustment.x;
    position.y += adjustment.y;
    return position;
}

} // namespace sml::video
