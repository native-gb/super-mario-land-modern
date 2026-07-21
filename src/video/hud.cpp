#include "video/hud.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace sml::video {
namespace {

void layout(RenderFrame& frame, const content::TileLayout& source, TileBank bank, DrawLayer layer,
            int x, int y) {
    for (std::size_t row = 0; row < source.height; ++row) {
        for (std::size_t column = 0; column < source.width; ++column) {
            frame.tiles.push_back({
                .bank = bank,
                .layer = layer,
                .tile = source.at(column, row),
                .x = static_cast<float>(x + static_cast<int>(column * tile_size)),
                .y = static_cast<float>(y + static_cast<int>(row * tile_size)),
                .entity = {},
            });
        }
    }
}

void tile(RenderFrame& frame, TileBank bank, DrawLayer layer, std::uint8_t value, int x, int y) {
    frame.tiles.push_back({
        .bank = bank,
        .layer = layer,
        .tile = value,
        .x = static_cast<float>(x),
        .y = static_cast<float>(y),
        .entity = {},
    });
}

void character(RenderFrame& frame, TileBank bank, char value, int x, int y) {
    frame.tiles.push_back({
        .bank = bank,
        .layer = DrawLayer::hud,
        .tile = content::font_tile(value),
        .x = static_cast<float>(x),
        .y = static_cast<float>(y),
        .entity = {},
    });
}

void text(RenderFrame& frame, TileBank bank, std::string_view value, int x, int y) {
    for (std::size_t index = 0; index < value.size(); ++index) {
        character(frame, bank, value[index], x + static_cast<int>(index * tile_size), y);
    }
}

void number(RenderFrame& frame, TileBank bank, unsigned value, int digits, int right_column,
            int row, int origin_x, int origin_y, bool leading_zeroes) {
    for (int digit = 0; digit < digits; ++digit) {
        const unsigned current = value % 10U;
        value /= 10U;
        const bool visible = leading_zeroes || value != 0U || digit == 0;
        frame.tiles.push_back({
            .bank = bank,
            .layer = DrawLayer::hud,
            .tile = static_cast<std::uint8_t>(visible ? current : 0x2CU),
            .x = static_cast<float>(origin_x + (right_column - digit) * tile_size),
            .y = static_cast<float>(origin_y + row * tile_size),
            .entity = {},
        });
    }
}

void lives(RenderFrame& frame, TileBank bank, const GameState& game, int right_column, int row,
           int origin_x, int origin_y) {
    if (game.rules.infinite_lives) {
        text(frame, bank, "inf", origin_x + (right_column - 1) * tile_size,
             origin_y + row * tile_size);
        return;
    }
    number(frame, bank, game.session.lives, 2, right_column, row, origin_x, origin_y, true);
}

int centered_group_x(int view_width, int group, int characters) {
    constexpr int group_count = 5;
    const int left = view_width * group / group_count;
    const int right = view_width * (group + 1) / group_count;
    return left + std::max((right - left - characters * tile_size) / 2, 0);
}

void draw_expanded_hud(RenderFrame& frame, const GameState& game) {
    const int width = frame.layout.world_view.width;

    // The two native-height rows remain screen-space while five independent
    // groups use the complete logical width. Later glyphs overwrite the blank
    // backdrop without introducing a host-font dependency.
    for (int y = 0; y < 2 * tile_size; y += tile_size) {
        for (int x = 0; x < width; x += tile_size) {
            character(frame, TileBank::world_background, ' ', x, y);
        }
    }

    const int mario_label = centered_group_x(width, 0, 5);
    const int mario_value = centered_group_x(width, 0, 6);
    text(frame, TileBank::world_background, "mario", mario_label, 0);
    number(frame, TileBank::world_background, game.session.score, 6, 5, 0, mario_value, tile_size,
           false);

    const int lives_label = centered_group_x(width, 1, 5);
    text(frame, TileBank::world_background, "lives", lives_label, 0);
    if (game.rules.infinite_lives) {
        text(frame, TileBank::world_background, "inf", centered_group_x(width, 1, 3), tile_size);
    } else {
        const int lives_value = centered_group_x(width, 1, 2);
        number(frame, TileBank::world_background, game.session.lives, 2, 1, 0, lives_value,
               tile_size, true);
    }

    const int coins_label = centered_group_x(width, 2, 5);
    const int coins_value = centered_group_x(width, 2, 2);
    text(frame, TileBank::world_background, "coins", coins_label, 0);
    number(frame, TileBank::world_background, game.session.coins, 2, 1, 0, coins_value, tile_size,
           true);

    const int world_label = centered_group_x(width, 3, 5);
    const int world_value = centered_group_x(width, 3, 3);
    text(frame, TileBank::world_background, "world", world_label, 0);
    number(frame, TileBank::world_background, game.session.level / 3U + 1U, 1, 0, 0, world_value,
           tile_size, true);
    character(frame, TileBank::world_background, '-', world_value + tile_size, tile_size);
    number(frame, TileBank::world_background, game.session.level % 3U + 1U, 1, 0, 0,
           world_value + 2 * tile_size, tile_size, true);

    const int time_label = centered_group_x(width, 4, 4);
    const int time_value = centered_group_x(width, 4, 3);
    text(frame, TileBank::world_background, "time", time_label, 0);
    number(frame, TileBank::world_background, static_cast<unsigned>(std::max(game.session.time, 0)),
           3, 2, 0, time_value, tile_size, true);
}

void draw_expanded_title_scenery(RenderFrame& frame, const content::Catalog& catalog, int origin_x,
                                 int origin_y) {
    const content::TileLayout& body = catalog.presentation.title_body;
    const content::TileLayout& header = catalog.presentation.title_header;
    // Columns 2,3,4 are one complete hill and column 5 is empty. Phase the
    // extensions around the two partial hills authored at the cartridge edges
    // so the widescreen viewport never begins or ends on a chopped motif.
    constexpr std::array<std::size_t, 5> left_landscape{{2, 5, 5, 4, 3}};
    constexpr std::array<std::size_t, 5> right_landscape{{4, 5, 5, 2, 3}};
    const int body_y = origin_y + 2 * tile_size;

    // Only the scenery bands continue beyond the cartridge frame. Repeating
    // the billboard or menu would create duplicate interactive-looking UI.
    const auto side_column = [&](int x, std::size_t landscape_column) {
        tile(frame, TileBank::title, DrawLayer::hud, header.at(0, 0), x, origin_y);
        tile(frame, TileBank::title, DrawLayer::background, body.at(5, 0), x, body_y);
        tile(frame, TileBank::title, DrawLayer::background, body.at(landscape_column, 7), x,
             body_y + 7 * tile_size);
        tile(frame, TileBank::title, DrawLayer::background, body.at(0, 8), x,
             body_y + 8 * tile_size);
    };

    std::size_t distance = 0;
    for (int x = origin_x - tile_size; x + tile_size > 0; x -= tile_size, ++distance)
        side_column(x, left_landscape[distance % left_landscape.size()]);
    distance = 0;
    for (int x = origin_x + original_view_width; x < frame.layout.world_view.width;
         x += tile_size, ++distance) {
        side_column(x, right_landscape[distance % right_landscape.size()]);
    }

    // The original top stripe uses end caps because the Game Boy view ends
    // there. Expanded composition replaces only those four edge tiles with
    // the decoded middle segment so the stripe joins its new side columns.
    for (const int column : {0, 1, 18, 19}) {
        tile(frame, TileBank::title, DrawLayer::background, body.at(5, 0),
             origin_x + column * tile_size, body_y);
    }
}

} // namespace

void draw_title(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    const int origin_x = std::max((frame.layout.world_view.width - original_view_width) / 2, 0);
    const int origin_y = std::max((frame.layout.world_view.height - original_view_height) / 2, 0);
    // The title column stream fills the Game Boy's scrollable playfield below
    // the two-row header, just like ordinary level columns begin below the HUD.
    layout(frame, catalog.presentation.title_body, TileBank::title, DrawLayer::background, origin_x,
           origin_y + 16);
    layout(frame, catalog.presentation.title_header, TileBank::title, DrawLayer::hud, origin_x,
           origin_y);
    if (game.rules.view != ViewLayout::original_frame)
        draw_expanded_title_scenery(frame, catalog, origin_x, origin_y);

    // A completed campaign swaps the original mushroom for the independently
    // loaded expert Mario-head cursor.
    frame.tiles.push_back({
        .bank = game.session.wins == 0 ? TileBank::title : TileBank::title_expert_cursor,
        .layer = DrawLayer::sprite,
        .tile = 0xAC,
        .x = static_cast<float>(origin_x + 32),
        .y = static_cast<float>(origin_y + (game.title.continue_selected ? 112 : 104)),
        .entity = {},
    });
    number(frame, TileBank::title, game.session.top_score, 6, 14, 11, origin_x, origin_y, false);
    if (game.session.wins >= 2) {
        const unsigned level = static_cast<unsigned>(game.title.selected_level);
        number(frame, TileBank::title, level / 3U + 1U, 1, 14, 13, origin_x, origin_y, true);
        character(frame, TileBank::title, '-', origin_x + 15 * tile_size,
                  origin_y + 13 * tile_size);
        number(frame, TileBank::title, level % 3U + 1U, 1, 16, 13, origin_x, origin_y, true);
    } else if (game.session.continues != 0) {
        text(frame, TileBank::title, "continue *", origin_x + 48, origin_y + 112);
        number(frame, TileBank::title, game.session.continues, 1, 16, 14, origin_x, origin_y, true);
    }
}

void draw_gameplay_hud(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    if (game.rules.view != ViewLayout::original_frame) {
        draw_expanded_hud(frame, game);
        return;
    }
    constexpr int origin_x = 0;
    constexpr int origin_y = 0;
    layout(frame, catalog.presentation.gameplay_hud, TileBank::world_background, DrawLayer::hud,
           origin_x, origin_y);
    lives(frame, TileBank::world_background, game, 7, 0, origin_x, origin_y);
    number(frame, TileBank::world_background, game.session.score, 6, 5, 1, origin_x, origin_y,
           false);
    number(frame, TileBank::world_background, game.session.coins, 2, 10, 1, origin_x, origin_y,
           true);
    number(frame, TileBank::world_background, game.session.level / 3U + 1U, 1, 12, 1, origin_x,
           origin_y, true);
    number(frame, TileBank::world_background, game.session.level % 3U + 1U, 1, 14, 1, origin_x,
           origin_y, true);
    number(frame, TileBank::world_background, static_cast<unsigned>(std::max(game.session.time, 0)),
           3, 19, 1, origin_x, origin_y, true);
}

void draw_bonus_lives(RenderFrame& frame, const GameState& game) {
    lives(frame, TileBank::world_background, game, 11, 4, 0, 0);
}

} // namespace sml::video
