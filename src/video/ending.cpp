#include "video/ending.hpp"

#include "game/encounter.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace sml::video {
namespace {

void tile(RenderFrame& frame, std::uint8_t value, int x, int y,
          DrawLayer layer = DrawLayer::background, TileBank bank = TileBank::world_background) {
    frame.tiles.push_back({
        .bank = bank,
        .layer = layer,
        .tile = value,
        .x = static_cast<float>(x),
        .y = static_cast<float>(y),
        .entity = {},
    });
}

void blank_canvas(RenderFrame& frame) {
    // Pixel frames begin at shade zero, so clearing commands is the native
    // blank canvas even for very large zoomless views. Avoid materializing a
    // host-sized field of redundant blank Game Boy tiles.
    frame.tiles.clear();
}

void metasprite(RenderFrame& frame, const content::Metasprite& sprite, int anchor_x, int anchor_y) {
    for (const content::SpritePart& part : sprite.parts) {
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = part.tile,
            .x = static_cast<float>(anchor_x - 8 + part.x),
            .y = static_cast<float>(anchor_y - 16 + part.y),
            .flip_x = part.flip_x,
            .flip_y = part.flip_y,
            .behind_background = part.behind_background,
            .entity = {},
        });
    }
}

void object(RenderFrame& frame, const content::Catalog& catalog, std::uint8_t sprite, int x, int y,
            bool facing_left = false) {
    const auto found = std::ranges::find(catalog.graphics.player_sprites, sprite,
                                         &content::DirectedMetasprite::id);
    if (found == catalog.graphics.player_sprites.end())
        return;
    const content::DirectedMetasprite& directed = *found;
    metasprite(frame, facing_left ? directed.left : directed.right, x, y);
}

void text(RenderFrame& frame, std::string_view value, int left, int top, std::size_t visible) {
    visible = std::min(visible, value.size());
    for (std::size_t index = 0; index < visible; ++index) {
        tile(frame, content::font_tile(value[index]), left + static_cast<int>(index * tile_size),
             top, DrawLayer::hud);
    }
}

void centered_text(RenderFrame& frame, std::string_view value, int top, std::size_t visible,
                   Vec2i origin) {
    const int width = static_cast<int>(value.size() * tile_size);
    text(frame, value, origin.x + (original_view_width - width) / 2, origin.y + top, visible);
}

void revealed_lines(RenderFrame& frame, const content::TextPage& page, std::size_t characters,
                    int top, Vec2i origin) {
    for (std::size_t line = 0; line < page.lines.size() && characters != 0; ++line) {
        const std::size_t visible = std::min(characters, page.lines[line].size());
        centered_text(frame, page.lines[line], top + static_cast<int>(line * 16U), visible, origin);
        characters -= visible;
    }
}

void draw_hangar(RenderFrame& frame, const content::TileLayout& hangar, const EndingState& ending,
                 Vec2i origin) {
    blank_canvas(frame);
    if (hangar.width == 0)
        return;
    const std::size_t first = static_cast<std::size_t>(ending.scroll_x / tile_size);
    const int offset = -(ending.scroll_x % tile_size);
    for (std::size_t visible = 0; visible < 21; ++visible) {
        const std::size_t column = (first + visible) % hangar.width;
        for (std::size_t row = 0; row < hangar.height; ++row) {
            tile(frame, hangar.at(column, row),
                 origin.x + offset + static_cast<int>(visible * tile_size),
                 origin.y + level_top + static_cast<int>(row * tile_size));
        }
    }
    if (ending.stage != EndingStage::hangar_exit)
        return;
    const int cleared = std::min(
        original_view_width, static_cast<int>(ending_hangar_columns_cleared(ending)) * tile_size);
    for (int y = level_top; y < original_view_height; y += tile_size) {
        for (int x = original_view_width - cleared; x < original_view_width; x += tile_size) {
            tile(frame, 0x2C, origin.x + x, origin.y + y);
        }
    }
}

void draw_boss_ending_level(RenderFrame& frame, const GameState& game,
                            const content::TileLayout& hangar, Vec2i origin) {
    // Compose the cartridge's 160-pixel script in the center, then decode
    // enough neighboring world columns to fill a wider view. Keeping one
    // virtual scroll prevents stale gameplay-camera strips at either side.
    std::erase_if(frame.tiles,
                  [](const DrawTile& command) { return command.layer == DrawLayer::background; });
    std::vector<DrawTile> background;
    // `stream_x` already advances once per scripted scroll tick. Adding the
    // hardware fine-scroll mirror again moved terrain twice as fast, exposed
    // blank columns, and brought the opened gate back into view.
    const int scroll = static_cast<int>(game.camera.stream_x);
    const int scene_left = scroll - origin.x;
    const int initial_scroll = scroll - game.ending.scroll_x;
    const int hangar_start = initial_scroll + original_view_width;
    const int first_column = scene_left / tile_size;
    const int offset = -(scene_left % tile_size);
    const int visible_columns = frame.layout.world_view.width / tile_size + 2;
    background.reserve(static_cast<std::size_t>(visible_columns * level_rows));
    for (int visible = 0; visible < visible_columns; ++visible) {
        const int column = first_column + visible;
        for (int row = 0; row < level_rows; ++row) {
            std::uint8_t value = 0x2C;
            if (column >= 0) {
                const int world_x = column * tile_size;
                if (hangar.width != 0 && world_x >= hangar_start) {
                    const std::size_t hangar_column =
                        static_cast<std::size_t>((world_x - hangar_start) / tile_size) %
                        hangar.width;
                    value = hangar.at(hangar_column, static_cast<std::size_t>(row));
                } else {
                    value = tile_at(game.world, static_cast<std::size_t>(column),
                                    static_cast<std::size_t>(row));
                }
            }
            background.push_back({
                .bank = TileBank::world_background,
                .layer = DrawLayer::background,
                .tile = value,
                .x = static_cast<float>(offset + visible * tile_size),
                .y = static_cast<float>(origin.y + level_top + row * tile_size),
                .entity = {},
            });
        }
    }
    frame.tiles.insert(frame.tiles.begin(), background.begin(), background.end());
}

void draw_credits(RenderFrame& frame, const content::Catalog& catalog, const EndingState& ending,
                  Vec2i origin) {
    blank_canvas(frame);
    if (catalog.presentation.credits.empty())
        return;
    const std::size_t page =
        std::min(ending.credits_page, catalog.presentation.credits.size() - 1U);
    const content::TextPage& content = catalog.presentation.credits[page];
    const int first_y = original_view_height - ending.scroll_y;
    for (std::size_t line = 0; line < content.lines.size(); ++line) {
        centered_text(frame, content.lines[line], first_y + static_cast<int>(line * 16U),
                      content.lines[line].size(), origin);
    }
}

std::uint8_t player_sprite(const GameState& game) {
    const EndingStage stage = game.ending.stage;
    if (stage == EndingStage::tatanga_dying || stage == EndingStage::tatanga_walk_off) {
        return 0x0C;
    }
    if (stage >= EndingStage::hangar_setup && stage < EndingStage::walk_to_plane)
        return 0x10;
    if (game.vehicle.mode == VehicleMode::marine_pop)
        return 0x0A;
    const auto pose = [](PlayerPose value) -> std::uint8_t {
        switch (value) {
        case PlayerPose::standing: return 0;
        case PlayerPose::walk_one: return 1;
        case PlayerPose::walk_two: return 2;
        case PlayerPose::walk_three: return 3;
        case PlayerPose::jumping: return 4;
        case PlayerPose::skidding: return 5;
        case PlayerPose::crouching: return 8;
        }
        return 0;
    };
    const std::uint8_t group = game.player.body == PlayerBody::large ? 0x10 : 0;
    return static_cast<std::uint8_t>(group + pose(game.player.pose));
}

void draw_objects(RenderFrame& frame, const GameState& game, const content::Catalog& catalog,
                  Vec2i origin) {
    const EndingState& ending = game.ending;
    for (const EndingCloud& cloud : ending.clouds) {
        if (cloud.kind == EndingCloudKind::none)
            continue;
        const std::uint8_t sprite = cloud.kind == EndingCloudKind::large ? 0x2A : 0x29;
        object(frame, catalog, sprite, origin.x + cloud.x, origin.y + cloud.y);
    }
    if (ending.player_visible) {
        object(frame, catalog, player_sprite(game), origin.x + ending.player_x,
               origin.y + ending.player_y);
    }
    if (ending.daisy_visible) {
        std::uint8_t sprite = 0x22;
        if (ending.stage == EndingStage::daisy_approach ||
            ending.stage == EndingStage::walk_to_plane) {
            sprite = static_cast<std::uint8_t>(0x23U + ((game.frame_cadence >> 2U) & 1U));
        }
        if (ending.stage == EndingStage::fake_daisy_monster_leaves) {
            sprite = ending_monster_grounded(ending) ? 0x21 : 0x20;
        }
        object(frame, catalog, sprite, origin.x + ending.daisy_x, origin.y + ending.daisy_y, true);
    }
    if (ending.plane_visible) {
        std::uint8_t sprite = 0x28;
        if (ending.stage >= EndingStage::takeoff)
            sprite = static_cast<std::uint8_t>(0x26U + ((game.frame_cadence >> 2U) & 1U));
        object(frame, catalog, sprite, origin.x + ending.plane_x, origin.y + ending.plane_y);
    }
    if (ending.stage == EndingStage::kiss) {
        tile(frame, 0x84, origin.x + ending.heart_x - 8, origin.y + ending.heart_y - 16,
             DrawLayer::sprite, TileBank::world_sprite);
    }
}

void draw_morph(RenderFrame& frame, const EndingState& ending, Vec2i origin) {
    if (!ending.morph_visible)
        return;
    constexpr int left = 0x58 - 8;
    constexpr int top = 0x78 - 16;
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 2; ++column) {
            frame.tiles.push_back({
                .bank = TileBank::world_sprite,
                .layer = DrawLayer::sprite,
                .tile = ending.morph_tile,
                .x = static_cast<float>(origin.x + left + column * tile_size),
                .y = static_cast<float>(origin.y + top + row * tile_size),
                .flip_x = column != 0,
                .flip_y = row != 0,
                .entity = {},
            });
        }
    }
}

void draw_messages(RenderFrame& frame, const EndingState& ending,
                   const content::EndingPresentation& presentation, Vec2i origin) {
    if (ending.stage == EndingStage::fake_daisy_message) {
        revealed_lines(frame, presentation.fake_daisy_message, ending.message_characters, 80,
                       origin);
    } else if (ending.stage == EndingStage::daisy_greeting) {
        revealed_lines(frame, presentation.daisy_greeting, ending.message_characters, 40, origin);
    } else if (ending.stage == EndingStage::daisy_approach &&
               !presentation.daisy_thanks.lines.empty()) {
        centered_text(frame, presentation.daisy_thanks.lines.front(), 64, ending.message_characters,
                      origin);
    } else if (ending.stage == EndingStage::quest_message &&
               !presentation.quest_message.lines.empty()) {
        centered_text(frame, presentation.quest_message.lines.front(), 64,
                      ending.message_characters, origin);
    }
}

void draw_the_end(RenderFrame& frame, const EndingState& ending,
                  const content::EndingPresentation& presentation, Vec2i origin) {
    blank_canvas(frame);
    for (std::size_t index = 0; index < presentation.end_tiles.size(); ++index) {
        tile(frame, presentation.end_tiles[index], origin.x + ending.letter_x[index] - 8,
             origin.y + 0x4E - 16, DrawLayer::sprite, TileBank::world_sprite);
    }
}

} // namespace

void draw_ending(RenderFrame& frame, const GameState& game, const content::Catalog& catalog) {
    const EndingState& ending = game.ending;
    const Vec2i origin = encounter_scene_origin(game);
    const bool hangar =
        ending.stage >= EndingStage::hangar_setup && ending.stage <= EndingStage::hangar_exit;
    const bool credits =
        ending.stage >= EndingStage::credits_prepare && ending.stage <= EndingStage::credits_exit;
    const bool boss_ending_level = ending.stage >= EndingStage::boss_load &&
                                   ending.stage <= EndingStage::fake_daisy_monster_leaves;
    if (boss_ending_level) {
        draw_boss_ending_level(frame, game, catalog.presentation.ending_hangar, origin);
    } else if (hangar) {
        draw_hangar(frame, catalog.presentation.ending_hangar, ending, origin);
    } else if (credits) {
        draw_credits(frame, catalog, ending, origin);
    } else if (ending.stage == EndingStage::the_end) {
        draw_the_end(frame, ending, catalog.presentation.ending, origin);
    } else if (ending.stage == EndingStage::tatanga_dying ||
               ending.stage == EndingStage::tatanga_walk_off) {
        for (DrawTile& command : frame.tiles)
            command.y += static_cast<float>(ending.scroll_y);
        frame.disintegration_step = ending_disintegration_step(ending);
        frame.disintegration_boundary = frame.tiles.size();
        frame.disintegration_view = {
            .x = origin.x,
            .y = origin.y + level_top,
            .width = original_view_width,
            .height = original_view_height - level_top,
        };
    }

    if (ending.stage >= EndingStage::boss_gate_opening &&
        ending.stage <= EndingStage::fake_daisy_monster_leaves) {
        const int rows = ending_gate_rows_removed(ending);
        // The cartridge clears the gate in its scrolling tile map. Apply the
        // presentation patch at that same world-relative position instead of
        // leaving it fixed to the right edge of the screen.
        const int gate_x = origin.x + 144 - ending.scroll_x;
        for (int row = 0; row < rows; ++row) {
            tile(frame, 0x2C, gate_x, origin.y + 88 - row * tile_size);
        }
    }
    draw_objects(frame, game, catalog, origin);
    draw_morph(frame, ending, origin);
    draw_messages(frame, ending, catalog.presentation.ending, origin);
}

} // namespace sml::video
