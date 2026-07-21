#include "game/encounter.hpp"

#include "game/state.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sml {
namespace {

bool is_boss(ActorKind actor) {
    constexpr std::array<ActorKind, 6> bosses{{
        ActorKind::king_totomesu,
        ActorKind::dragonzamasu,
        ActorKind::hiyoihoi,
        ActorKind::tatanga,
        ActorKind::biokinton,
        ActorKind::tatanga_positioning,
    }};
    return std::ranges::find(bosses, actor) != bosses.end();
}

bool boss_arena_active(const GameState& game) {
    return std::ranges::any_of(game.entities.entities, [](const Entity& entity) {
        return is_boss(entity.actor) && (entity.lifecycle == EntityLifecycle::entering ||
                                         entity.lifecycle == EntityLifecycle::active);
    });
}

bool final_cinematic(EndingStage stage) {
    return stage >= EndingStage::hangar_setup;
}

} // namespace

EncounterPolicy encounter_policy(const GameState& game) {
    if (game.phase == GamePhase::ending) {
        if (final_cinematic(game.ending.stage)) {
            return {
                .kind = EncounterKind::final_cinematic,
                .stream = StreamDriver::ending_script,
                .composition = EncounterComposition::centered_native_scene,
            };
        }
        if (game.ending.stage >= EndingStage::tatanga_dying) {
            return {
                .kind = EncounterKind::final_boss_ending,
                .stream = StreamDriver::held,
            };
        }
        return {
            .kind = EncounterKind::boss_ending,
            .stream = game.ending.stage == EndingStage::scroll_to_fake_daisy
                          ? StreamDriver::ending_script
                          : StreamDriver::held,
            .composition = EncounterComposition::centered_native_scene,
        };
    }
    if (game.phase == GamePhase::level_complete) {
        return {
            .kind = EncounterKind::completion_gate,
            .stream = StreamDriver::held,
        };
    }
    if (game.vehicle.mode != VehicleMode::none) {
        return {
            .kind = EncounterKind::vehicle_autoscroll,
            .stream = StreamDriver::vehicle_autoscroll,
        };
    }
    if (boss_arena_active(game))
        return {.kind = EncounterKind::boss_arena};
    return {};
}

Vec2i encounter_scene_origin(const GameState& game) {
    if (encounter_policy(game).composition == EncounterComposition::centered_native_scene) {
        const int centered_x = std::max((game.camera.logical_width - original_view_width) / 2, 0);
        const bool boss_ending = game.phase == GamePhase::ending &&
                                 game.ending.stage >= EndingStage::boss_load &&
                                 game.ending.stage <= EndingStage::fake_daisy_monster_leaves;
        const int maximum_x = std::max(game.camera.logical_width - original_view_width, 0);
        return {
            boss_ending && game.ending.scene_origin_x >= 0
                ? std::clamp(game.ending.scene_origin_x, 0, maximum_x)
                : centered_x,
            std::max((game.camera.logical_height - original_view_height) / 2, 0),
        };
    }

    // Cartridge-scripted coordinates remain attached to their world location.
    // A free or expanded camera can reveal them without becoming an input to
    // the script itself.
    return {
        static_cast<int>(std::floor(game.camera.stream_x - game.camera.x)),
        -static_cast<int>(std::floor(game.camera.y)),
    };
}

} // namespace sml
