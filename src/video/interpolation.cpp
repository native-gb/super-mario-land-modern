#include "video/interpolation.hpp"

#include <algorithm>
#include <cmath>

namespace sml::video {
namespace {

float mix(float previous, float current, float alpha) {
    return previous + (current - previous) * alpha;
}

MotionPoint mix(Vec2i previous, Vec2i current, float alpha) {
    return {
        mix(static_cast<float>(previous.x), static_cast<float>(current.x), alpha),
        mix(static_cast<float>(previous.y), static_cast<float>(current.y), alpha),
    };
}

bool compatible(const MotionView& view) {
    if (view.previous == nullptr || view.current == nullptr || !view.previous->valid ||
        view.previous->tick + 1U != view.current->tick ||
        view.previous->level != view.current->session.level ||
        view.previous->phase != GamePhase::playing || view.current->phase != GamePhase::playing ||
        view.previous->location != view.current->world.location) {
        return false;
    }

    // Pipe redraws and other semantic relocations snap. Ordinary player and
    // camera motion cannot cross this distance in one fixed update.
    return std::abs(view.previous->player.x - view.current->player.position.x) <= 32 &&
           std::abs(view.previous->player.y - view.current->player.position.y) <= 32 &&
           std::abs(view.previous->camera_x - view.current->camera.x) <= 32.0F &&
           std::abs(view.previous->camera_y - view.current->camera.y) <= 32.0F;
}

const EntityMotion* previous_entity(const MotionView& view, const Entity& entity) {
    if (!compatible(view))
        return nullptr;
    const auto found =
        std::ranges::find_if(view.previous->entities, [&entity](const EntityMotion& motion) {
            return motion.id == entity.id;
        });
    if (found == view.previous->entities.end() || found->lifecycle != entity.lifecycle ||
        std::abs(found->position.x - entity.position.x) > 32 ||
        std::abs(found->position.y - entity.position.y) > 32) {
        return nullptr;
    }
    return &*found;
}

MotionPoint ordinary_entity_position(const MotionView& view, const Entity& entity) {
    const EntityMotion* previous = previous_entity(view, entity);
    if (previous == nullptr) {
        return {static_cast<float>(entity.position.x), static_cast<float>(entity.position.y)};
    }
    return mix(previous->position, entity.position, view.alpha);
}

MotionPoint boulder_step(const Entity& entity) {
    const float x =
        static_cast<float>(entity.speed & 0x0FU) * ((entity.orientation & 1U) != 0 ? 1.0F : -1.0F);
    const float y = static_cast<float>((entity.speed & 0xF0U) >> 4U) *
                    ((entity.orientation & 2U) != 0 ? 1.0F : -1.0F);
    return {x, y};
}

MotionPoint boulder_cadence_adjustment(const MotionView& view, const Entity& entity) {
    if (entity.actor != 0x47)
        return {};
    const EntityMotion* previous = previous_entity(view, entity);
    if (previous == nullptr)
        return {};

    const unsigned target = entity.subcounter & 0x0FU;
    const unsigned phase = entity.subcounter >> 4U;
    if (phase == 0) {
        // The preceding sparse interval has already presented this arrival.
        // Do not interpolate backward when the deterministic actor catches up.
        const MotionPoint ordinary = mix(previous->position, entity.position, view.alpha);
        return {
            static_cast<float>(entity.position.x) - ordinary.x,
            static_cast<float>(entity.position.y) - ordinary.y,
        };
    }
    if (target == 0)
        return {};

    // A fractional timer of N waits through N presentation intervals before
    // committing the next integer physics step. Spread that known step over
    // those intervals while collision state remains fixed at 60 Hz.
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
            return entity.actor == 0x47 && entity.lifecycle == EntityLifecycle::active &&
                   entity.carrying_player;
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

    const unsigned phase = support.subcounter >> 4U;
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

} // namespace

void capture_motion(MotionHistory& history, const GameState& game) {
    history.tick = game.tick;
    history.level = game.session.level;
    history.phase = game.phase;
    history.location = game.world.location;
    history.player = game.player.position;
    history.camera_x = game.camera.x;
    history.camera_y = game.camera.y;
    history.stream_x = game.camera.stream_x;
    history.entities.clear();
    history.entities.reserve(game.entities.entities.size());
    for (const Entity& entity : game.entities.entities) {
        history.entities.push_back({
            .id = entity.id,
            .lifecycle = entity.lifecycle,
            .position = entity.position,
            .carrying_player = entity.carrying_player,
        });
    }
    history.power_up = game.power_up;
    history.superballs = game.projectiles.superballs;
    history.vehicle_shots = game.vehicle.projectiles;
    history.score_floaties = game.combat.score_floaties;
    history.block_fragments = game.item_effects.block_fragments;
    history.valid = true;
}

MotionView motion_view(const MotionHistory& history, const GameState& game, float alpha) {
    return {
        .previous = &history,
        .current = &game,
        .alpha = std::clamp(alpha, 0.0F, 1.0F),
    };
}

float camera_x(const MotionView& view) {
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
    if (!compatible(view))
        return view.current == nullptr ? 0.0F : view.current->camera.y;
    return mix(view.previous->camera_y, view.current->camera.y, view.alpha);
}

MotionPoint player_position(const MotionView& view) {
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
    MotionPoint position = ordinary_entity_position(view, entity);
    const MotionPoint adjustment = boulder_cadence_adjustment(view, entity);
    position.x += adjustment.x;
    position.y += adjustment.y;
    return position;
}

MotionPoint power_up_position(const MotionView& view) {
    const PowerUp& current = view.current->power_up;
    if (!compatible(view) || !current.active || !view.previous->power_up.active ||
        current.actor != view.previous->power_up.actor) {
        return {static_cast<float>(current.world_x), static_cast<float>(current.y)};
    }
    return {
        mix(static_cast<float>(view.previous->power_up.world_x),
            static_cast<float>(current.world_x), view.alpha),
        mix(static_cast<float>(view.previous->power_up.y), static_cast<float>(current.y),
            view.alpha),
    };
}

MotionPoint superball_position(const MotionView& view, std::size_t slot) {
    const Superball& current = view.current->projectiles.superballs[slot];
    const Superball& previous = view.previous->superballs[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.status != previous.status) {
        return {static_cast<float>(current.world_x), static_cast<float>(current.y)};
    }
    return {
        mix(static_cast<float>(previous.world_x), static_cast<float>(current.world_x), view.alpha),
        mix(static_cast<float>(previous.y), static_cast<float>(current.y), view.alpha),
    };
}

MotionPoint vehicle_shot_position(const MotionView& view, std::size_t slot) {
    const VehicleProjectile& current = view.current->vehicle.projectiles[slot];
    const VehicleProjectile& previous = view.previous->vehicle_shots[slot];
    const float current_x = view.current->camera.stream_x + static_cast<float>(current.screen_x);
    if (!compatible(view) || !current.active || !previous.active ||
        current.status != previous.status) {
        return {current_x, static_cast<float>(current.y)};
    }
    const float previous_x = view.previous->stream_x + static_cast<float>(previous.screen_x);
    return {
        mix(previous_x, current_x, view.alpha),
        mix(static_cast<float>(previous.y), static_cast<float>(current.y), view.alpha),
    };
}

MotionPoint score_floaty_position(const MotionView& view, std::size_t slot) {
    const ScoreFloaty& current = view.current->combat.score_floaties[slot];
    const ScoreFloaty& previous = view.previous->score_floaties[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.control != previous.control || current.world_space != previous.world_space) {
        if (current.world_space) {
            return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
        }
        return {
            view.current->camera.stream_x + static_cast<float>(current.position.x),
            static_cast<float>(current.position.y),
        };
    }
    if (current.world_space)
        return mix(previous.position, current.position, view.alpha);
    return {
        mix(view.previous->stream_x + static_cast<float>(previous.position.x),
            view.current->camera.stream_x + static_cast<float>(current.position.x), view.alpha),
        mix(static_cast<float>(previous.position.y), static_cast<float>(current.position.y),
            view.alpha),
    };
}

MotionPoint block_fragment_position(const MotionView& view, std::size_t slot) {
    const BlockFragment& current = view.current->item_effects.block_fragments[slot];
    const BlockFragment& previous = view.previous->block_fragments[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.status != previous.status) {
        return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
    }
    return mix(previous.position, current.position, view.alpha);
}

} // namespace sml::video
