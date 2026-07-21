#include "video/frame.hpp"

#include "video/ending.hpp"
#include "video/frame_internal.hpp"
#include "video/hud.hpp"

#include <algorithm>
#include <cmath>

namespace sml::video {
namespace {

void draw_world(RenderFrame& frame, const GameState& game, const MotionView& motion) {
    const Recti view = frame.layout.world_view;
    const int first_column = std::max(view.x / tile_size, 0);
    const int last_column =
        std::min(static_cast<int>(game.world.columns.size()),
                 static_cast<int>(std::ceil(static_cast<float>(view.x + view.width) /
                                            static_cast<float>(tile_size))));
    for (int column = first_column; column < last_column; ++column) {
        for (int row = 0; row < level_rows; ++row) {
            const std::size_t world_column = static_cast<std::size_t>(column);
            const std::size_t world_row = static_cast<std::size_t>(row);
            frame.tiles.push_back({
                .bank = TileBank::world_background,
                .layer = DrawLayer::background,
                .tile = tile_at(game.world, world_column, world_row),
                .x = static_cast<float>(column * tile_size) - camera_x(motion),
                .y = static_cast<float>(level_top + row * tile_size) - camera_y(motion),
                .terrain_mask =
                    blocks_player(game.world, {column * tile_size, level_top + row * tile_size}),
                .entity = {},
            });
        }
    }
}

void draw_game_windows(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    if (game.phase == GamePhase::game_over) {
        const int origin_x =
            game.rules.view == ViewLayout::original_frame
                ? 0
                : std::max((frame.layout.world_view.width - original_view_width) / 2, 0);
        const int origin_y =
            game.rules.view == ViewLayout::original_frame
                ? 0
                : std::max((frame.layout.world_view.height - original_view_height) / 2, 0);
        const int window_y = origin_y + game.game_over.window_y;
        for (int y = window_y; y < frame.layout.world_view.height; y += tile_size) {
            for (int x = 0; x < frame.layout.world_view.width; x += tile_size) {
                frame.tiles.push_back({
                    .bank = TileBank::world_background,
                    .layer = DrawLayer::hud,
                    .tile = 0x2C,
                    .x = static_cast<float>(x),
                    .y = static_cast<float>(y),
                    .entity = {},
                });
            }
        }
        draw_tile_layout(frame, catalog.presentation.game_over, TileBank::world_background,
                         DrawLayer::hud, origin_x, window_y);
    }

    if (game.death.stage == DeathStage::time_up) {
        for (int x = 0; x < original_view_width; x += tile_size) {
            frame.tiles.push_back({
                .bank = TileBank::world_background,
                .layer = DrawLayer::hud,
                .tile = 0x2C,
                .x = static_cast<float>(x),
                .y = 133.0F,
                .entity = {},
            });
        }
        draw_tile_layout(frame, catalog.presentation.time_up, TileBank::world_background,
                         DrawLayer::hud, 0, 133);
    }

    if (game.paused) {
        int pause_x = 89;
        int pause_y = 133;
        if (game.rules.view != ViewLayout::original_frame) {
            const int width = static_cast<int>(catalog.presentation.pause.width * tile_size);
            pause_x = std::max((frame.layout.world_view.width - width) / 2, 0);
            pause_y = std::clamp(133 - frame.layout.world_view.y, 0,
                                 std::max(frame.layout.world_view.height - tile_size, 0));
        }
        draw_tile_layout(frame, catalog.presentation.pause, TileBank::world_background,
                         DrawLayer::hud, pause_x, pause_y);
    }
}

} // namespace

RenderFrame compose_frame(const GameState& game, const content::Catalog& content,
                          const MotionHistory& history, float alpha) {
    const MotionView motion = motion_view(history, game, alpha);
    RenderFrame frame{
        .layout = frame_layout(game, motion),
        .world = game.world.world,
        .animated_background = game.vehicle.mode == VehicleMode::none &&
                               content::level_has_animated_background(game.session.level) &&
                               (game.frame_cadence & 8U) == 0,
        .disintegration_step = 0,
        .disintegration_boundary = 0,
        .disintegration_view = {},
        .tiles = {},
    };
    if (game.pipe.redraw_ticks != 0 && (game.pipe.transition == PipeTransition::loading_room ||
                                        game.pipe.transition == PipeTransition::leaving_room)) {
        return frame;
    }
    if (game.phase == GamePhase::title || game.phase == GamePhase::boot) {
        draw_title(frame, game, content);
        return frame;
    }
    if (game.completion.stage == CompletionStage::bonus && game.bonus.stage != BonusStage::setup) {
        draw_bonus(frame, game, content);
        if (game.rules.view != ViewLayout::original_frame)
            center_authored_frame(frame);
        return frame;
    }
    if (game.phase == GamePhase::ending) {
        if (game.ending.stage >= EndingStage::scroll_to_fake_daisy &&
            game.ending.stage <= EndingStage::fake_daisy_monster_leaves) {
            frame.animated_background = false;
        }
        draw_world(frame, game, motion);
        if (game.ending.stage <= EndingStage::fake_daisy_monster_leaves ||
            (game.ending.stage >= EndingStage::tatanga_dying &&
             game.ending.stage <= EndingStage::tatanga_walk_off)) {
            draw_gameplay_hud(frame, game, content);
            draw_entities(frame, game, content, motion);
        }
        draw_ending(frame, game, content);
        return frame;
    }

    draw_world(frame, game, motion);
    draw_gameplay_hud(frame, game, content);
    draw_entities(frame, game, content, motion);
    draw_game_windows(frame, game, content);
    return frame;
}

RenderFrame compose_frame(const GameState& game, const content::Catalog& content) {
    return compose_frame(game, content, {}, 1.0F);
}

} // namespace sml::video
