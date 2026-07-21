#include "video/frame.hpp"
#include "video/ending.hpp"
#include "video/hud.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sml::video {
namespace {

const content::WorldGraphics* world_graphics(const content::Catalog& catalog, std::uint8_t world) {
    const auto found = std::ranges::find_if(
        catalog.graphics.worlds,
        [world](const content::WorldGraphics& graphics) { return graphics.world == world; });
    return found == catalog.graphics.worlds.end() ? nullptr : &*found;
}

FrameLayout frame_layout(const GameState& game, const MotionView& motion) {
    FrameLayout layout{
        .host_width = game.camera.viewport_width,
        .host_height = game.camera.viewport_height,
        .world_view =
            {
                .x = static_cast<int>(std::floor(camera_x(motion))),
                .y = static_cast<int>(std::floor(camera_y(motion))),
                .width = game.camera.logical_width,
                .height = game.camera.logical_height,
            },
        .origin = {},
    };
    if (game.rules.view != ViewLayout::original_frame) {
        layout.scale = game.camera.zoom;
        return layout;
    }
    const int available = std::min(layout.host_width / original_view_width,
                                   layout.host_height / original_view_height);
    const int integer_scale = std::max(available, 1);
    layout.scale = static_cast<float>(integer_scale);
    layout.origin = {
        (layout.host_width - original_view_width * integer_scale) / 2,
        (layout.host_height - original_view_height * integer_scale) / 2,
    };
    layout.integer_scaled = true;
    return layout;
}

void draw_layout(RenderFrame& frame, const content::TileLayout& layout, TileBank bank,
                 DrawLayer layer, int x, int y) {
    for (std::size_t row = 0; row < layout.height; ++row) {
        for (std::size_t column = 0; column < layout.width; ++column) {
            frame.tiles.push_back({
                .bank = bank,
                .layer = layer,
                .tile = layout.at(column, row),
                .x = static_cast<float>(x + static_cast<int>(column * tile_size)),
                .y = static_cast<float>(y + static_cast<int>(row * tile_size)),
                .entity = {},
            });
        }
    }
}

void draw_world(RenderFrame& frame, const GameState& game, const MotionView& motion) {
    const Recti view = frame.layout.world_view;
    const int first_column = std::max(view.x / tile_size, 0);
    const int last_column =
        std::min(static_cast<int>(game.world.columns.size()),
                 static_cast<int>(std::ceil(static_cast<float>(view.x + view.width) /
                                            static_cast<float>(tile_size))));
    for (int column = first_column; column < last_column; ++column) {
        for (int row = 0; row < level_rows; ++row) {
            const std::uint8_t tile = tile_at(game.world, static_cast<std::size_t>(column),
                                              static_cast<std::size_t>(row));
            frame.tiles.push_back({
                .bank = TileBank::world_background,
                .layer = DrawLayer::background,
                .tile = tile,
                .x = static_cast<float>(column * tile_size) - camera_x(motion),
                .y = static_cast<float>(level_top + row * tile_size) - camera_y(motion),
                // Collision terrain is an opaque geometric mask for actors
                // emerging through it. Ordinary background priority still
                // uses the decoded per-pixel shades below.
                .terrain_mask = tile >= 0x60 && tile != 0xF4,
                .entity = {},
            });
        }
    }
}

void draw_metasprite(RenderFrame& frame, const content::Metasprite& sprite, MotionPoint position,
                     EntityId entity = {}, bool force_behind_terrain = false) {
    for (const content::SpritePart& part : sprite.parts) {
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = part.tile,
            .x = position.x + static_cast<float>(part.x),
            .y = position.y + static_cast<float>(part.y),
            .flip_x = part.flip_x,
            .flip_y = part.flip_y,
            .behind_background = part.behind_background,
            .behind_terrain = force_behind_terrain,
            .entity = entity,
        });
    }
}

std::uint8_t player_sprite(const GameState& game) {
    if (game.vehicle.mode == VehicleMode::marine_pop)
        return 0x0A;
    if (game.vehicle.mode == VehicleMode::sky_pop)
        return 0x0C;
    return game.player.animation;
}

bool terrain_embedded_actor(std::uint8_t actor) {
    // Pipe plants, fists, stationary shooters, and pipe cannons need the same
    // background-priority mask as Mario's pipe travel. Only their overlap with
    // nonzero terrain pixels is hidden; the metasprite above the mouth remains.
    return actor == 0x02 || actor == 0x06 || actor == 0x3F || actor == 0x49 || actor == 0x55;
}

bool foreground_hostile(std::uint8_t actor) {
    // Detached hostile rounds read clearly over Mario/vehicles. Composite
    // actor children remain with the ordinary entity ordering.
    return actor == 0x1E || actor == 0x22 || actor == 0x23 || actor == 0x30 || actor == 0x45 ||
           actor == 0x4B || actor == 0x51;
}

void draw_score_floaties(RenderFrame& frame, const GameState& game, const MotionView& motion,
                         float view_x, float view_y) {
    for (std::size_t slot = 0; slot < game.combat.score_floaties.size(); ++slot) {
        const ScoreFloaty& floaty = game.combat.score_floaties[slot];
        if (!floaty.active)
            continue;
        std::uint8_t left{};
        std::uint8_t right{};
        switch (floaty.control) {
        case 0x01:
            left = 0x59;
            right = 0x58;
            break;
        case 0x02:
            left = 0x5A;
            right = 0x58;
            break;
        case 0x04:
            left = 0x5B;
            right = 0x58;
            break;
        case 0x05:
            left = 0x5C;
            right = 0x58;
            break;
        case 0x08:
            left = 0x5D;
            right = 0x58;
            break;
        case 0x10:
            left = 0x59;
            right = 0x57;
            break;
        case 0x20:
            left = 0x5A;
            right = 0x57;
            break;
        case 0x40:
            left = 0x5B;
            right = 0x57;
            break;
        case 0x50:
            left = 0x5C;
            right = 0x57;
            break;
        case 0x80:
            left = 0x5D;
            right = 0x57;
            break;
        case 0xC0: {
            constexpr std::array<std::uint8_t, 4> coin{{0xF7, 0xF8, 0xF7, 0xF6}};
            left = coin[floaty.movement_phase & 3U];
            right = 0xFE;
            break;
        }
        default: continue;
        }
        const MotionPoint position = score_floaty_position(motion, slot);
        for (int half = 0; half < 2; ++half) {
            frame.tiles.push_back({
                .bank = TileBank::world_sprite,
                .layer = DrawLayer::sprite,
                .tile = half == 0 ? left : right,
                .x = position.x - view_x + static_cast<float>(half * tile_size),
                .y = position.y - view_y,
                .entity = {},
            });
        }
    }
}

void draw_block_fragments(RenderFrame& frame, const GameState& game, const MotionView& motion,
                          float view_x, float view_y) {
    for (std::size_t slot = 0; slot < game.item_effects.block_fragments.size(); ++slot) {
        const BlockFragment& fragment = game.item_effects.block_fragments[slot];
        if (!fragment.active)
            continue;
        const MotionPoint position = block_fragment_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = 0x0F,
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .flip_x = fragment.moving_left,
            .entity = {},
        });
    }
}

void draw_death_player(RenderFrame& frame, const GameState& game, float view_x, float view_y) {
    if (game.death.stage != DeathStage::falling && game.death.stage != DeathStage::restart_delay) {
        return;
    }
    const float left = static_cast<float>(game.player.position.x) - view_x;
    const float top = static_cast<float>(game.death.sprite_y - 24) - view_y;
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 2; ++column) {
            frame.tiles.push_back({
                .bank = TileBank::world_sprite,
                .layer = DrawLayer::sprite,
                .tile = static_cast<std::uint8_t>(row == 0 ? 0x0F : 0x1F),
                .x = left + static_cast<float>(column * tile_size),
                .y = top + static_cast<float>(row * tile_size),
                .flip_x = column != 0,
                .entity = {},
            });
        }
    }
}

void draw_entities(RenderFrame& frame, const GameState& game, const content::Catalog& catalog,
                   const MotionView& motion) {
    const float view_x = camera_x(motion);
    const float view_y = camera_y(motion);
    const auto draw_actor_group = [&](bool foreground) {
        for (auto iterator = game.entities.entities.rbegin();
             iterator != game.entities.entities.rend(); ++iterator) {
            const Entity& entity = *iterator;
            const bool terminal = entity.lifecycle == EntityLifecycle::defeated ||
                                  entity.lifecycle == EntityLifecycle::consumed ||
                                  entity.lifecycle == EntityLifecycle::completed;
            if (foreground_hostile(entity.actor) != foreground || !entity.visible || terminal ||
                entity.sprite >= catalog.graphics.enemy_sprites.size()) {
                continue;
            }
            const content::DirectedMetasprite& directed =
                catalog.graphics.enemy_sprites[entity.sprite];
            const MotionPoint position = entity_position(motion, entity);
            draw_metasprite(frame, entity.facing_right ? directed.right : directed.left,
                            {position.x - view_x, position.y - view_y}, entity.id,
                            terrain_embedded_actor(entity.actor));
        }
    };
    draw_actor_group(false);

    draw_score_floaties(frame, game, motion, view_x, view_y);

    const PowerUp& item = game.power_up;
    if (item.active && item.sprite < catalog.graphics.enemy_sprites.size()) {
        const content::DirectedMetasprite& directed = catalog.graphics.enemy_sprites[item.sprite];
        const MotionPoint position = power_up_position(motion);
        draw_metasprite(frame, (item.orientation & 1U) != 0 ? directed.right : directed.left,
                        {position.x - view_x - 8.0F, position.y - view_y - 16.0F});
    }
    for (std::size_t slot = 0; slot < game.projectiles.superballs.size(); ++slot) {
        const Superball& ball = game.projectiles.superballs[slot];
        if (!ball.active)
            continue;
        const MotionPoint position = superball_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = 0x60,
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .entity = {},
        });
    }
    for (std::size_t slot = 0; slot < game.vehicle.projectiles.size(); ++slot) {
        const VehicleProjectile& shot = game.vehicle.projectiles[slot];
        if (!shot.active)
            continue;
        const MotionPoint position = vehicle_shot_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile =
                static_cast<std::uint8_t>(game.vehicle.mode == VehicleMode::sky_pop ? 0x6E : 0x7A),
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .entity = {},
        });
    }

    draw_block_fragments(frame, game, motion, view_x, view_y);
    if (game.phase == GamePhase::player_dying) {
        draw_death_player(frame, game, view_x, view_y);
        draw_actor_group(true);
        return;
    }
    if (game.completion.stage == CompletionStage::ending)
        return;

    const std::uint8_t sprite = player_sprite(game);
    if (game.player.visible && sprite < catalog.graphics.player_sprites.size()) {
        const content::DirectedMetasprite& directed = catalog.graphics.player_sprites[sprite];
        const MotionPoint position = player_position(motion);
        draw_metasprite(frame, game.player.facing_left ? directed.left : directed.right,
                        {position.x - view_x, position.y - view_y}, {},
                        game.pipe.transition != PipeTransition::none);
    }
    draw_actor_group(true);
}

void draw_game_windows(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    if (game.phase == GamePhase::game_over) {
        // The original window rises over successively blanked rows. Keep the
        // one-row decoded text layout separate from the procedural wipe. An
        // expanded viewport extends the wipe across the screen and centers
        // the authored 20-column message instead of pinning both to the left.
        const int origin_x =
            game.rules.view == ViewLayout::original_frame
                ? 0
                : std::max((frame.layout.world_view.width - original_view_width) / 2, 0);
        const int origin_y =
            game.rules.view == ViewLayout::original_frame
                ? 0
                : std::max((frame.layout.world_view.height - original_view_height) / 2, 0);
        const int window_y = origin_y + game.game_over.window_y;
        const int wipe_width = frame.layout.world_view.width;
        const int wipe_bottom = frame.layout.world_view.height;
        for (int y = window_y; y < wipe_bottom; y += tile_size) {
            for (int x = 0; x < wipe_width; x += tile_size) {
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
        draw_layout(frame, catalog.presentation.game_over, TileBank::world_background,
                    DrawLayer::hud, origin_x, window_y);
    }
    if (game.death.stage == DeathStage::time_up) {
        // The window routine clears the complete bottom row before placing
        // its nine text tiles; uncovered terrain cannot remain at the right.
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
        draw_layout(frame, catalog.presentation.time_up, TileBank::world_background, DrawLayer::hud,
                    0, 133);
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
        draw_layout(frame, catalog.presentation.pause, TileBank::world_background, DrawLayer::hud,
                    pause_x, pause_y);
    }
}

void draw_bonus_player(RenderFrame& frame, const GameState& game,
                       const content::BonusPresentation& presentation) {
    std::array<std::uint8_t, 4> tiles = presentation.stand_tiles;
    const bool climbing =
        game.bonus.stage == BonusStage::descending || game.bonus.stage == BonusStage::ascending;
    const bool moving = game.bonus.stage == BonusStage::walking || climbing;
    if (moving)
        tiles = presentation.walk_tiles[(game.frame_cadence >> 2U) & 3U];
    if (climbing && game.rules.enhancements.bonus_climb_animation) {
        // Rev A reuses the horizontal walk cycle on ladders. The straight
        // jump pose reads as a climb and alternates hands without new art.
        tiles = presentation.climb_tiles;
    }
    if (game.player.form == PlayerForm::fire) {
        for (std::uint8_t& tile : tiles)
            tile = static_cast<std::uint8_t>(tile + 0x20U);
    }
    if (game.bonus.prize_state >= 0x10 && (game.bonus.prize_state & 1U) != 0) {
        tiles = presentation.award_tiles;
        if (game.player.form == PlayerForm::fire) {
            for (std::uint8_t& tile : tiles)
                tile = static_cast<std::uint8_t>(tile + 8U);
        }
    }

    int x = game.bonus.player_x;
    int y = game.bonus.player_y;
    if (game.bonus.life_icon_visible) {
        x = 0x58;
        y = game.bonus.life_icon_y;
        tiles = game.player.form == PlayerForm::fire ? presentation.award_tiles
                                                     : presentation.climb_tiles;
        if (game.player.form == PlayerForm::fire) {
            for (std::uint8_t& tile : tiles)
                tile = static_cast<std::uint8_t>(tile + 8U);
        }
    }
    const bool mirror_climb = climbing && game.rules.enhancements.bonus_climb_animation &&
                              ((game.frame_cadence >> 3U) & 1U) != 0;
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        const int column = static_cast<int>(index & 1U);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = tiles[index],
            .x = static_cast<float>(x - 8 + (mirror_climb ? 1 - column : column) * 8),
            .y = static_cast<float>(y - 16 + static_cast<int>(index / 2U) * 8),
            .flip_x = mirror_climb,
            .entity = {},
        });
    }
}

void draw_bonus(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    if (game.bonus.stage == BonusStage::setup)
        return;
    if (game.bonus.stage == BonusStage::draw) {
        for (int row = 0; row < 18; ++row) {
            for (int column = 0; column < 20; ++column) {
                frame.tiles.push_back({
                    .bank = TileBank::world_background,
                    .layer = DrawLayer::background,
                    .tile = 0x2C,
                    .x = static_cast<float>(column * tile_size),
                    .y = static_cast<float>(row * tile_size),
                    .entity = {},
                });
            }
        }
        draw_bonus_lives(frame, game);
        return;
    }

    draw_layout(frame, catalog.presentation.bonus, TileBank::world_background,
                DrawLayer::background, 0, 0);
    draw_bonus_lives(frame, game);
    constexpr std::array<int, 4> prize_rows{{6, 9, 12, 15}};
    for (std::size_t floor = 0; floor < prize_rows.size(); ++floor) {
        frame.tiles.push_back({
            .bank = TileBank::world_background,
            .layer = DrawLayer::hud,
            .tile = 0x2B,
            .x = 17.0F * tile_size,
            .y = static_cast<float>(prize_rows[floor] * tile_size),
            .entity = {},
        });
        frame.tiles.push_back({
            .bank = TileBank::world_background,
            .layer = DrawLayer::hud,
            .tile = game.bonus.prizes[floor],
            .x = 18.0F * tile_size,
            .y = static_cast<float>(prize_rows[floor] * tile_size),
            .entity = {},
        });
    }

    std::uint8_t ladder = game.bonus.ladder_status;
    if (ladder == 0 && game.bonus.stage >= BonusStage::walking &&
        game.bonus.stage <= BonusStage::award) {
        ladder = static_cast<std::uint8_t>(game.bonus.selected_ladder * 2U + 1U);
    }
    if ((ladder & 1U) != 0) {
        const int top_row = 7 + static_cast<int>((ladder - 1U) / 2U) * 3;
        for (std::size_t index = 0; index < catalog.presentation.bonus_sprites.ladder_tiles.size();
             ++index) {
            frame.tiles.push_back({
                .bank = TileBank::world_background,
                .layer = DrawLayer::hud,
                .tile = catalog.presentation.bonus_sprites.ladder_tiles[index],
                .x = 10.0F * tile_size,
                .y = static_cast<float>((top_row + static_cast<int>(index)) * tile_size),
                .entity = {},
            });
        }
    }
    draw_bonus_player(frame, game, catalog.presentation.bonus_sprites);
}

void center_authored_frame(RenderFrame& frame) {
    const int offset_x = std::max((frame.layout.world_view.width - original_view_width) / 2, 0);
    const int offset_y = std::max((frame.layout.world_view.height - original_view_height) / 2, 0);
    for (DrawTile& tile : frame.tiles) {
        tile.x += static_cast<float>(offset_x);
        tile.y += static_cast<float>(offset_y);
    }
}

const content::Tile* tile_for(const RenderFrame& frame, const content::Catalog& catalog,
                              const DrawTile& command) {
    if (command.bank == TileBank::title)
        return &catalog.graphics.title.tiles[command.tile];
    if (command.bank == TileBank::title_expert_cursor)
        return &catalog.graphics.title_expert_cursor;
    const content::WorldGraphics* graphics = world_graphics(catalog, frame.world);
    if (graphics == nullptr)
        return nullptr;
    if (command.bank == TileBank::world_sprite)
        return &graphics->sprites.tiles[command.tile];
    if (frame.animated_background && command.tile == 0x5D)
        return &graphics->animated_background;
    return &graphics->background.tiles[command.tile];
}

void raster_tile(PixelFrame& pixels, std::vector<std::uint8_t>& terrain, const FrameLayout& layout,
                 const DrawTile& command, const content::Tile& tile) {
    const float left = static_cast<float>(layout.origin.x) + command.x * layout.scale;
    const float top = static_cast<float>(layout.origin.y) + command.y * layout.scale;
    const int first_x = static_cast<int>(std::floor(left));
    const int first_y = static_cast<int>(std::floor(top));
    const int last_x = static_cast<int>(std::ceil(left + tile_size * layout.scale));
    const int last_y = static_cast<int>(std::ceil(top + tile_size * layout.scale));

    // At native size and above, expand each of the 64 source texels into its
    // destination rectangle. This preserves nearest sampling without doing a
    // floating-point divide for every host pixel in the CPU fallback.
    if (layout.scale >= 1.0F) {
        for (int source_y = 0; source_y < tile_size; ++source_y) {
            const int y_begin =
                source_y == 0 ? first_y
                              : static_cast<int>(
                                    std::ceil(top + static_cast<float>(source_y) * layout.scale));
            const int y_end = source_y == tile_size - 1
                                  ? last_y
                                  : static_cast<int>(std::ceil(
                                        top + static_cast<float>(source_y + 1) * layout.scale));
            for (int source_x = 0; source_x < tile_size; ++source_x) {
                const int x_begin = source_x == 0
                                        ? first_x
                                        : static_cast<int>(std::ceil(
                                              left + static_cast<float>(source_x) * layout.scale));
                const int x_end =
                    source_x == tile_size - 1
                        ? last_x
                        : static_cast<int>(
                              std::ceil(left + static_cast<float>(source_x + 1) * layout.scale));
                const int tile_x = command.flip_x ? tile_size - 1 - source_x : source_x;
                const int tile_y = command.flip_y ? tile_size - 1 - source_y : source_y;
                const std::uint8_t shade =
                    tile.pixels[static_cast<std::size_t>(tile_y * tile_size + tile_x)];
                if (command.layer == DrawLayer::sprite && shade == 0)
                    continue;
                for (int y = std::max(y_begin, 0); y < std::min(y_end, pixels.height); ++y) {
                    for (int x = std::max(x_begin, 0); x < std::min(x_end, pixels.width); ++x) {
                        const std::size_t target = static_cast<std::size_t>(y * pixels.width + x);
                        if (command.terrain_mask)
                            terrain[target] = 1;
                        if (command.behind_terrain && terrain[target] != 0)
                            continue;
                        if (!command.behind_background || pixels.shades[target] == 0)
                            pixels.shades[target] = shade;
                    }
                }
            }
        }
        return;
    }

    // Sub-native zooms sample fewer destination pixels than source texels, so
    // walk those destination pixels directly and select the nearest source.
    for (int y = std::max(first_y, 0); y < std::min(last_y, pixels.height); ++y) {
        for (int x = std::max(first_x, 0); x < std::min(last_x, pixels.width); ++x) {
            int tile_x = std::clamp(
                static_cast<int>(std::floor((static_cast<float>(x) - left) / layout.scale)), 0,
                tile_size - 1);
            int tile_y = std::clamp(
                static_cast<int>(std::floor((static_cast<float>(y) - top) / layout.scale)), 0,
                tile_size - 1);
            if (command.flip_x)
                tile_x = tile_size - 1 - tile_x;
            if (command.flip_y)
                tile_y = tile_size - 1 - tile_y;
            const std::uint8_t shade =
                tile.pixels[static_cast<std::size_t>(tile_y * tile_size + tile_x)];
            const std::size_t target = static_cast<std::size_t>(y * pixels.width + x);
            if (command.terrain_mask)
                terrain[target] = 1;
            if (command.layer == DrawLayer::sprite && shade == 0)
                continue;
            if (command.behind_terrain && terrain[target] != 0)
                continue;
            if (command.behind_background && pixels.shades[target] != 0)
                continue;
            pixels.shades[target] = shade;
        }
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

PixelFrame rasterize(const RenderFrame& frame, const content::Catalog& content) {
    PixelFrame pixels{
        .width = frame.layout.host_width,
        .height = frame.layout.host_height,
        .shades = std::vector<std::uint8_t>(
            static_cast<std::size_t>(frame.layout.host_width * frame.layout.host_height)),
    };
    std::vector<std::uint8_t> terrain(pixels.shades.size());
    const auto disintegrate = [&pixels, &frame]() {
        if (frame.disintegration_step == 0)
            return;
        constexpr std::array<std::uint8_t, 8> masks{{
            0xBF,
            0xE7,
            0xEC,
            0x8D,
            0xA1,
            0x24,
            0x84,
            0x80,
        }};
        const std::uint8_t mask =
            masks[std::min<std::size_t>(frame.disintegration_step, masks.size()) - 1U];
        const float scale = frame.layout.scale;
        const int first_x = std::max(
            static_cast<int>(std::floor(static_cast<float>(frame.layout.origin.x) +
                                        static_cast<float>(frame.disintegration_view.x) * scale)),
            0);
        const int first_y = std::max(
            static_cast<int>(std::floor(static_cast<float>(frame.layout.origin.y) +
                                        static_cast<float>(frame.disintegration_view.y) * scale)),
            0);
        const int last_x = std::min(
            static_cast<int>(std::ceil(
                static_cast<float>(frame.layout.origin.x) +
                static_cast<float>(frame.disintegration_view.x + frame.disintegration_view.width) *
                    scale)),
            pixels.width);
        const int last_y = std::min(
            static_cast<int>(std::ceil(
                static_cast<float>(frame.layout.origin.y) +
                static_cast<float>(frame.disintegration_view.y + frame.disintegration_view.height) *
                    scale)),
            pixels.height);
        for (int y = first_y; y < last_y; ++y) {
            for (int x = first_x; x < last_x; ++x) {
                const int logical_x = static_cast<int>(
                    std::floor(static_cast<float>(x - frame.layout.origin.x) / frame.layout.scale));
                const int logical_y = static_cast<int>(
                    std::floor(static_cast<float>(y - frame.layout.origin.y) / frame.layout.scale));
                const int bit = (logical_x + logical_y / tile_size) & 7;
                if ((mask & (1U << bit)) == 0) {
                    pixels.shades[static_cast<std::size_t>(y * pixels.width + x)] = 0;
                }
            }
        }
    };
    bool effect_applied = false;
    for (std::size_t index = 0; index < frame.tiles.size(); ++index) {
        if (!effect_applied && frame.disintegration_step != 0 &&
            index == frame.disintegration_boundary) {
            disintegrate();
            effect_applied = true;
        }
        const DrawTile& command = frame.tiles[index];
        const content::Tile* tile = tile_for(frame, content, command);
        if (tile != nullptr)
            raster_tile(pixels, terrain, frame.layout, command, *tile);
    }
    if (!effect_applied)
        disintegrate();
    return pixels;
}

} // namespace sml::video
