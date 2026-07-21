#include "debug_overlay_internal.hpp"

#include <array>
#include <cstdio>

namespace sml::debug_overlay_detail {
namespace {

ImU32 lifecycle_color(EntityLifecycle lifecycle) {
    switch (lifecycle) {
    case EntityLifecycle::waiting: return IM_COL32(140, 140, 140, 220);
    case EntityLifecycle::entering: return IM_COL32(80, 180, 255, 240);
    case EntityLifecycle::active: return IM_COL32(80, 255, 120, 240);
    case EntityLifecycle::defeated: return IM_COL32(255, 80, 80, 220);
    case EntityLifecycle::consumed: return IM_COL32(255, 180, 60, 220);
    case EntityLifecycle::completed: return IM_COL32(180, 80, 220, 200);
    }
    return IM_COL32_WHITE;
}

} // namespace

void draw_entities(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                   const OverlayTransform& view) {
    for (const Entity& entity : game.entities.entities) {
        if (overlays.triggers && entity.lifecycle == EntityLifecycle::waiting) {
            const float activation =
                static_cast<float>(entity.trigger_x - entity.activation_before);
            const ImVec2 top = view.world(activation, game.camera.y);
            const ImVec2 bottom = view.world(
                activation, game.camera.y + static_cast<float>(game.camera.logical_height));
            draw.AddLine(top, bottom, IM_COL32(255, 220, 70, 170), 1.0F);
        }
        if (overlays.territories && entity.territory.response != TerritoryResponse::none) {
            const ImVec2 left = view.world(static_cast<float>(entity.territory.left),
                                           static_cast<float>(entity.position.y + 8));
            const ImVec2 right = view.world(static_cast<float>(entity.territory.right),
                                            static_cast<float>(entity.position.y + 8));
            draw.AddLine(left, right, IM_COL32(255, 140, 50, 220), 2.0F);
            draw.AddCircleFilled(left, 3.0F, IM_COL32(255, 140, 50, 220));
            draw.AddCircleFilled(right, 3.0F, IM_COL32(255, 140, 50, 220));
        }
        if (!overlays.lifecycles && !overlays.collisions)
            continue;

        const int width = entity.bounds.width;
        const int height = entity.bounds.height;
        const ImVec2 left = view.world(static_cast<float>(entity.position.x),
                                       static_cast<float>(entity.position.y + 8 - height));
        const ImVec2 right = view.world(static_cast<float>(entity.position.x + width),
                                        static_cast<float>(entity.position.y + 8));
        if (overlays.collisions)
            draw.AddRect(left, right, IM_COL32(255, 70, 180, 230), 0.0F, 0, 1.5F);
        if (!overlays.lifecycles)
            continue;

        char label[64];
        if ((entity.id.value & 0x8000'0000U) == 0) {
            std::snprintf(label, sizeof(label), "W%u-%u:R%u E%u %s/%d",
                          static_cast<unsigned>(entity.spawn.level / 3U + 1U),
                          static_cast<unsigned>(entity.spawn.level % 3U + 1U), entity.spawn.record,
                          entity.id.value, name(entity.actor), static_cast<int>(entity.lifecycle));
        } else {
            std::snprintf(label, sizeof(label), "dyn E%u %s/%d", entity.id.value,
                          name(entity.actor), static_cast<int>(entity.lifecycle));
        }
        draw.AddText(left, lifecycle_color(entity.lifecycle), label);
    }
}

void draw_player_contacts(ImDrawList& draw, const DebugOverlays& overlays, const GameState& game,
                          const OverlayTransform& view) {
    const int height = game.player.form == PlayerForm::small || game.player.crouched ? 16 : 24;
    const ImVec2 left = view.world(static_cast<float>(game.player.position.x + 5),
                                   static_cast<float>(game.player.position.y + 22 - height));
    const ImVec2 right = view.world(static_cast<float>(game.player.position.x + 17),
                                    static_cast<float>(game.player.position.y + 22));
    if (overlays.player_contacts)
        draw.AddRect(left, right, IM_COL32(70, 220, 255, 255), 0.0F, 0, 2.0F);
    if (!overlays.terrain_probes)
        return;

    const int side_top = game.player.form != PlayerForm::small && !game.player.crouched ? 2 : 13;
    const int second_foot =
        game.player.movement == MovementMode::running && game.player.jump == JumpPhase::none ? 14
                                                                                             : 10;
    const std::array<Vec2i, 10> probes{{
        {game.player.position.x + 6, game.player.position.y + 3},
        {game.player.position.x + 10, game.player.position.y + 3},
        {game.player.position.x + 2, game.player.position.y + side_top},
        {game.player.position.x + 14, game.player.position.y + side_top},
        {game.player.position.x + 2, game.player.position.y + 13},
        {game.player.position.x + 14, game.player.position.y + 13},
        {game.player.position.x + 6, game.player.position.y + 17},
        {game.player.position.x + second_foot, game.player.position.y + 17},
        {game.player.position.x + 6, game.player.position.y + 22},
        {game.player.position.x + 10, game.player.position.y + 22},
    }};
    for (const Vec2i probe : probes) {
        const ImU32 color = solid_at_pixel(game.world, probe, true) ? IM_COL32(255, 70, 70, 255)
                                                                    : IM_COL32(70, 255, 120, 255);
        draw.AddCircleFilled(view.world(static_cast<float>(probe.x), static_cast<float>(probe.y)),
                             3.0F, color);
    }
}

} // namespace sml::debug_overlay_detail
