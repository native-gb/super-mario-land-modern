#include "video/frame_internal.hpp"

#include "video/hud.hpp"

#include <array>

namespace sml::video {
namespace {

std::uint8_t prize_tile(BonusPrize prize) {
    switch (prize) {
    case BonusPrize::none: return 0;
    case BonusPrize::blank: return 0x2C;
    case BonusPrize::one_life: return 1;
    case BonusPrize::two_lives: return 2;
    case BonusPrize::three_lives: return 3;
    case BonusPrize::flower: return 0xE5;
    }
    return 0x2C;
}

void draw_bonus_player(RenderFrame& frame, const GameState& game,
                       const content::BonusPresentation& presentation) {
    std::array<std::uint8_t, 4> tiles = presentation.stand_tiles;
    const bool climbing =
        game.bonus.stage == BonusStage::descending || game.bonus.stage == BonusStage::ascending;
    const bool moving = game.bonus.stage == BonusStage::walking || climbing;
    if (moving)
        tiles = presentation.walk_tiles[(game.frame_cadence >> 2U) & 3U];
    if (climbing && game.rules.enhancements.bonus_climb_animation)
        tiles = presentation.climb_tiles;
    if (game.player.form == PlayerForm::fire) {
        for (std::uint8_t& tile : tiles)
            tile = static_cast<std::uint8_t>(tile + 0x20U);
    }
    if (game.bonus.award_stage == BonusAwardStage::flower &&
        (game.bonus.flower_animation_step & 1U) != 0) {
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

} // namespace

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

    draw_tile_layout(frame, catalog.presentation.bonus, TileBank::world_background,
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
            .tile = prize_tile(game.bonus.prizes[floor]),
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

} // namespace sml::video
