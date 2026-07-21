#include "video/interpolation_internal.hpp"

#include <algorithm>
#include <cmath>

namespace sml::video {
namespace interpolation_detail {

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
    if (previous == nullptr)
        return {static_cast<float>(entity.position.x), static_cast<float>(entity.position.y)};
    return mix(previous->position, entity.position, view.alpha);
}

} // namespace interpolation_detail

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

MotionPoint power_up_position(const MotionView& view) {
    using namespace interpolation_detail;
    const PowerUp& current = view.current->power_up;
    if (!compatible(view) || !current.active || !view.previous->power_up.active ||
        current.kind != view.previous->power_up.kind) {
        return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
    }
    return {
        mix(static_cast<float>(view.previous->power_up.position.x),
            static_cast<float>(current.position.x), view.alpha),
        mix(static_cast<float>(view.previous->power_up.position.y),
            static_cast<float>(current.position.y), view.alpha),
    };
}

MotionPoint superball_position(const MotionView& view, std::size_t slot) {
    using namespace interpolation_detail;
    const Superball& current = view.current->projectiles.superballs[slot];
    const Superball& previous = view.previous->superballs[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.moving_right != previous.moving_right || current.moving_up != previous.moving_up) {
        return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
    }
    return {mix(static_cast<float>(previous.position.x), static_cast<float>(current.position.x),
                view.alpha),
            mix(static_cast<float>(previous.position.y), static_cast<float>(current.position.y),
                view.alpha)};
}

MotionPoint vehicle_shot_position(const MotionView& view, std::size_t slot) {
    using namespace interpolation_detail;
    const VehicleProjectile& current = view.current->vehicle.projectiles[slot];
    const VehicleProjectile& previous = view.previous->vehicle_shots[slot];
    const float current_x = view.current->camera.stream_x + static_cast<float>(current.screen_x);
    if (!compatible(view) || !current.active || !previous.active ||
        current.facing_left != previous.facing_left) {
        return {current_x, static_cast<float>(current.y)};
    }
    const float previous_x = view.previous->stream_x + static_cast<float>(previous.screen_x);
    return {mix(previous_x, current_x, view.alpha),
            mix(static_cast<float>(previous.y), static_cast<float>(current.y), view.alpha)};
}

MotionPoint score_floaty_position(const MotionView& view, std::size_t slot) {
    using namespace interpolation_detail;
    const ScoreFloaty& current = view.current->combat.score_floaties[slot];
    const ScoreFloaty& previous = view.previous->score_floaties[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.score != previous.score || current.world_space != previous.world_space) {
        if (current.world_space)
            return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
        return {view.current->camera.stream_x + static_cast<float>(current.position.x),
                static_cast<float>(current.position.y)};
    }
    if (current.world_space)
        return mix(previous.position, current.position, view.alpha);
    return {mix(view.previous->stream_x + static_cast<float>(previous.position.x),
                view.current->camera.stream_x + static_cast<float>(current.position.x), view.alpha),
            mix(static_cast<float>(previous.position.y), static_cast<float>(current.position.y),
                view.alpha)};
}

MotionPoint block_fragment_position(const MotionView& view, std::size_t slot) {
    using namespace interpolation_detail;
    const BlockFragment& current = view.current->item_effects.block_fragments[slot];
    const BlockFragment& previous = view.previous->block_fragments[slot];
    if (!compatible(view) || !current.active || !previous.active ||
        current.phase != previous.phase) {
        return {static_cast<float>(current.position.x), static_cast<float>(current.position.y)};
    }
    return mix(previous.position, current.position, view.alpha);
}

} // namespace sml::video
