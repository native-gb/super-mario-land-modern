#include "content/game_resources.hpp"
#include "game/actors.hpp"
#include "video/frame.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace {

void expect(bool condition) {
    if (!condition)
        std::abort();
}

} // namespace

int main() {
    sml::content::Catalog catalog;
    sml::GameResources resources;
#ifdef SML_MODERN_TEST_ROM
    sml::content::Rom rom;
    std::string error;
    expect(sml::content::load_rom(SML_MODERN_TEST_ROM, rom, error));
    expect(sml::content::extract_catalog(rom, catalog, error));
    resources = sml::content::make_game_resources(catalog);
#else
    // Layout and camera composition remain testable without private cartridge
    // bytes. Enough empty authored columns cover the widest viewport below.
    sml::LevelResource level;
    level.index = 0;
    level.world = 1;
    level.columns.resize(900);
    resources.levels.push_back(std::move(level));
#endif

    // Rendering interpolates only adjacent Playing snapshots. It blends
    // positional presentation values while preserving entity identity and
    // snaps lifecycle/phase discontinuities instead of inventing motion.
    sml::GameState moving;
    moving.phase = sml::GamePhase::playing;
    moving.session.level = 0;
    moving.player.position = {0, 4};
    sml::Entity moving_entity;
    moving_entity.id = {17};
    moving_entity.lifecycle = sml::EntityLifecycle::active;
    moving_entity.position = {10, 20};
    moving_entity.carrying_player = true;
    moving.entities.entities.push_back(moving_entity);
    moving.power_up = {.active = true,
                       .kind = sml::ActorKind::pakkun_flower,
                       .speed = {},
                       .movement = {},
                       .position = {20, 30}};
    moving.projectiles.superballs[0] = {.active = true, .moving_right = true, .position = {30, 40}};
    moving.vehicle.projectiles[0] = {.active = true, .screen_x = 5, .y = 50};
    sml::video::MotionHistory history;
    sml::video::capture_motion(history, moving);
    ++moving.tick;
    moving.player.position = {8, 12};
    moving.camera.x = 4.0F;
    moving.camera.y = 8.0F;
    moving.camera.stream_x = 4.0F;
    moving.entities.entities[0].position = {14, 28};
    moving.power_up.position = {24, 34};
    moving.projectiles.superballs[0].position = {38, 48};
    moving.vehicle.projectiles[0].screen_x = 9;
    moving.vehicle.projectiles[0].y = 58;
    sml::video::MotionView quarter = sml::video::motion_view(history, moving, 0.25F);
    expect(sml::video::camera_x(quarter) == 1.0F && sml::video::camera_y(quarter) == 2.0F &&
           sml::video::player_position(quarter).x == 2.0F &&
           sml::video::player_position(quarter).y == 6.0F &&
           sml::video::entity_position(quarter, moving.entities.entities[0]).x == 11.0F &&
           sml::video::entity_position(quarter, moving.entities.entities[0]).y == 22.0F &&
           sml::video::entity_position(quarter, moving.entities.entities[0]).y -
                   sml::video::player_position(quarter).y ==
               16.0F &&
           sml::video::power_up_position(quarter).x == 21.0F &&
           sml::video::superball_position(quarter, 0).x == 32.0F &&
           sml::video::vehicle_shot_position(quarter, 0).x == 7.0F);
    moving.entities.entities[0].lifecycle = sml::EntityLifecycle::defeated;
    moving.entities.entities[0].position.x = 100;
    expect(sml::video::entity_position(quarter, moving.entities.entities[0]).x == 100.0F);
    moving.phase = sml::GamePhase::ending;
    expect(sml::video::camera_x(quarter) == 4.0F);

    // Ganchan commits integer motion only after its fractional-timer cadence.
    // Presentation advances the support, its rider, and the camera together
    // during the intervening ticks, then meets the physics step without a
    // backward interpolation.
    sml::GameState carried;
    carried.phase = sml::GamePhase::playing;
    carried.rules.view = sml::ViewLayout::expanded_follow;
    carried.rules.camera_follow = sml::CameraFollow::centered;
    carried.world.columns.resize(200);
    carried.camera.logical_width = 160;
    carried.camera.x = 100.0F;
    carried.player.position = {300, 64};
    sml::Entity boulder;
    boulder.id = {23};
    boulder.actor = sml::ActorKind::ganchan;
    boulder.lifecycle = sml::EntityLifecycle::active;
    boulder.position = {260, 80};
    boulder.speed = {1, 0};
    boulder.moving_right = true;
    boulder.motion_interval = 2;
    boulder.carrying_player = true;
    carried.entities.entities.push_back(boulder);
    sml::video::MotionHistory carried_history;
    sml::video::capture_motion(carried_history, carried);
    ++carried.tick;
    carried.entities.entities[0].motion_phase = 1;
    const sml::video::MotionView carried_quarter =
        sml::video::motion_view(carried_history, carried, 0.5F);
    expect(sml::video::entity_position(carried_quarter, carried.entities.entities[0]).x ==
               260.25F &&
           sml::video::player_position(carried_quarter).x == 300.25F &&
           sml::video::camera_x(carried_quarter) == 100.25F);

    carried.rules.camera_follow = sml::CameraFollow::smw_directional;
    carried.camera.x = 240.0F;
    carried.camera.smw_focus_offset_x = -32;
    carried.entities.entities[0].motion_phase = 0;
    sml::video::capture_motion(carried_history, carried);
    ++carried.tick;
    carried.entities.entities[0].motion_phase = 1;
    const sml::video::MotionView smw_carried_quarter =
        sml::video::motion_view(carried_history, carried, 0.5F);
    expect(sml::video::camera_x(smw_carried_quarter) == 240.25F);

    carried.rules.camera_follow = sml::CameraFollow::centered;
    carried.camera.x = 100.0F;
    sml::video::capture_motion(carried_history, carried);
    ++carried.tick;
    carried.entities.entities[0].position.x = 261;
    carried.entities.entities[0].motion_phase = 0;
    carried.player.position.x = 301;
    carried.camera.x = 101.0F;
    const sml::video::MotionView carried_arrival =
        sml::video::motion_view(carried_history, carried, 0.25F);
    expect(sml::video::entity_position(carried_arrival, carried.entities.entities[0]).x == 261.0F &&
           sml::video::player_position(carried_arrival).x == 301.0F &&
           sml::video::camera_x(carried_arrival) == 101.0F);

    // Original composition is always 160x144 logical pixels with centered
    // lossless integer scaling, regardless of the host window dimensions.
    sml::GameState original;
    sml::start_game(original, resources);
    expect(sml::start_level(original, 0));
    sml::configure_camera(original.camera, original.rules, 1'920, 1'080);
    const sml::video::RenderFrame original_frame = sml::video::compose_frame(original, catalog);
    expect(original_frame.layout.world_view.width == 160 &&
           original_frame.layout.world_view.height == 144 && original_frame.layout.scale == 7.0F &&
           original_frame.layout.origin == sml::Vec2i{400, 36});

    // Zoomless Expanded mode uses one host pixel per native world pixel. A
    // 1920-wide viewport therefore emits all 240 intersecting terrain columns,
    // not a stretched 20-column Game Boy framebuffer.
    sml::GameRules expanded;
    expanded.world = sml::WorldPolicy::expanded_persistent;
    expanded.view = sml::ViewLayout::expanded_follow;
    expanded.zoom = 1.0F;
    sml::GameState zoomless;
    sml::start_game(zoomless, resources, expanded);
    expect(sml::start_level(zoomless, 0));
    sml::configure_camera(zoomless.camera, zoomless.rules, 1'920, 1'080);
    const sml::video::RenderFrame zoomless_frame = sml::video::compose_frame(zoomless, catalog);
    std::size_t background_tiles = 0;
    for (const sml::video::DrawTile& tile : zoomless_frame.tiles) {
        if (tile.layer == sml::video::DrawLayer::background)
            ++background_tiles;
    }
    expect(zoomless_frame.layout.world_view.width == 1'920 &&
           zoomless_frame.layout.world_view.height == 1'080 &&
           zoomless_frame.layout.world_view.y == -468 && zoomless_frame.layout.scale == 1.0F &&
           background_tiles == 240U * 16U);

    // Arbitrary zoom changes composition only. Rasterization keeps nearest
    // cartridge shades and returns the exact requested host dimensions.
    zoomless.rules.zoom = 0.5F;
    sml::configure_camera(zoomless.camera, zoomless.rules, 3440, 1440);
    const sml::video::RenderFrame ultrawide = sml::video::compose_frame(zoomless, catalog);
    const sml::video::PixelFrame pixels = sml::video::rasterize(ultrawide, catalog);
    expect(ultrawide.layout.world_view.width == 6'880 && ultrawide.layout.world_view.y == -1'368 &&
           ultrawide.layout.scale == 0.5F && pixels.width == 3440 && pixels.height == 1440 &&
           pixels.shades.size() == 4'953'600U);

    // Logical view dimensions derive continuously from host resolution and
    // zoom, including 1440p, 4K, ultrawide, and nonstandard window shapes.
    struct ViewCase {
        int width;
        int height;
        float zoom;
        int logical_width;
        int logical_height;
    };
    constexpr std::array view_cases{
        ViewCase{1920, 1080, 1.0F, 1920, 1080}, ViewCase{2560, 1440, 0.5F, 5120, 2880},
        ViewCase{3840, 2160, 2.0F, 1920, 1080}, ViewCase{3440, 1440, 0.125F, 27520, 11520},
        ViewCase{853, 480, 1.25F, 683, 384},
    };
    for (const ViewCase& view : view_cases) {
        zoomless.rules.zoom = view.zoom;
        sml::configure_camera(zoomless.camera, zoomless.rules, view.width, view.height);
        expect(zoomless.camera.logical_width == view.logical_width &&
               zoomless.camera.logical_height == view.logical_height);
    }

    // ROM-backed title composition uses the decoded title bank and immutable
    // layouts rather than gameplay terrain or hard-coded bitmap assets.
#ifdef SML_MODERN_TEST_ROM
    sml::GameState title;
    sml::start_game(title, resources);
    const sml::video::RenderFrame title_frame = sml::video::compose_frame(title, catalog);
    expect(!title_frame.tiles.empty() &&
           title_frame.tiles.front().bank == sml::video::TileBank::title);

    title.session.top_score = 123'456;
    title.session.wins = 2;
    title.title.selected_level = 11;
    const sml::video::RenderFrame expert_title = sml::video::compose_frame(title, catalog);
    expect(std::ranges::any_of(expert_title.tiles, [](const sml::video::DrawTile& tile) {
        return tile.bank == sml::video::TileBank::title_expert_cursor && tile.x == 32.0F &&
               tile.y == 104.0F;
    }));
    expect(std::ranges::any_of(expert_title.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 6 && tile.x == 112.0F &&
               tile.y == 88.0F;
    }));
    expect(std::ranges::any_of(expert_title.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 4 && tile.x == 112.0F &&
               tile.y == 104.0F;
    }));

    // Expanded title composition continues only the authored scenery bands.
    // The billboard and menu retain their centered cartridge coordinates.
    sml::GameRules wide_title_rules = sml::original_rules();
    wide_title_rules.view = sml::ViewLayout::expanded_follow;
    wide_title_rules.zoom = 5.0F;
    sml::GameState wide_title;
    sml::start_game(wide_title, resources, wide_title_rules);
    sml::configure_camera(wide_title.camera, wide_title.rules, 1'280, 720);
    const sml::video::RenderFrame wide_title_frame = sml::video::compose_frame(wide_title, catalog);
    const auto has_title_tile = [&wide_title_frame](std::uint8_t value, float x, float y) {
        return std::ranges::any_of(wide_title_frame.tiles,
                                   [value, x, y](const sml::video::DrawTile& tile) {
                                       return tile.bank == sml::video::TileBank::title &&
                                              tile.tile == value && tile.x == x && tile.y == y;
                                   });
    };
    expect(wide_title_frame.layout.world_view.width == 256 &&
           has_title_tile(catalog.presentation.title_header.at(0, 0), 0.0F, 0.0F) &&
           has_title_tile(catalog.presentation.title_header.at(0, 0), 248.0F, 0.0F) &&
           has_title_tile(catalog.presentation.title_body.at(5, 0), 0.0F, 16.0F) &&
           has_title_tile(catalog.presentation.title_body.at(5, 0), 248.0F, 16.0F) &&
           has_title_tile(catalog.presentation.title_body.at(2, 7), 0.0F, 72.0F) &&
           has_title_tile(catalog.presentation.title_body.at(4, 7), 248.0F, 72.0F) &&
           has_title_tile(catalog.presentation.title_body.at(2, 7), 40.0F, 72.0F) &&
           has_title_tile(catalog.presentation.title_body.at(4, 7), 208.0F, 72.0F) &&
           has_title_tile(catalog.presentation.title_body.at(0, 8), 0.0F, 80.0F) &&
           has_title_tile(catalog.presentation.title_body.at(0, 8), 248.0F, 80.0F) &&
           has_title_tile(catalog.presentation.title_body.at(5, 3), 88.0F, 40.0F));

    sml::GameState hud;
    sml::start_game(hud, resources);
    expect(sml::start_level(hud, 10));
    hud.session.lives = 7;
    hud.session.score = 123'456;
    hud.session.coins = 9;
    hud.session.time = 87;
    hud.rules.infinite_lives = true;
    const sml::video::RenderFrame hud_frame = sml::video::compose_frame(hud, catalog);
    expect(std::ranges::any_of(hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud &&
               tile.tile == sml::content::font_tile('i') && tile.x == 48.0F && tile.y == 0.0F;
    }));
    expect(std::ranges::any_of(hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 6 && tile.x == 40.0F &&
               tile.y == 8.0F;
    }));
    expect(std::ranges::any_of(hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 4 && tile.x == 96.0F &&
               tile.y == 8.0F;
    }));
    expect(std::ranges::any_of(hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 7 && tile.x == 152.0F &&
               tile.y == 8.0F;
    }));

    // Expanded HUD groups occupy five equal screen-space regions, and pause
    // remains centered beneath the vertically centered stage.
    sml::GameState wide_hud = hud;
    wide_hud.rules.view = sml::ViewLayout::fullscreen;
    wide_hud.rules.zoom = 1.0F;
    wide_hud.paused = true;
    sml::configure_camera(wide_hud.camera, wide_hud.rules, 800, 450);
    const sml::video::RenderFrame wide_hud_frame = sml::video::compose_frame(wide_hud, catalog);
    expect(std::ranges::any_of(wide_hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud &&
               tile.tile == sml::content::font_tile('m') && tile.x == 60.0F && tile.y == 0.0F;
    }));
    expect(std::ranges::any_of(wide_hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud &&
               tile.tile == sml::content::font_tile('t') && tile.x == 704.0F && tile.y == 0.0F;
    }));
    expect(std::ranges::any_of(wide_hud_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 0x84 && tile.x == 372.0F &&
               tile.y == 286.0F;
    }));

    sml::GameState game_over;
    sml::start_game(game_over, resources);
    expect(sml::start_level(game_over, 0));
    sml::begin_game_over(game_over);
    const sml::video::RenderFrame game_over_frame = sml::video::compose_frame(game_over, catalog);
    expect(game_over_frame.tiles.size() >= title_frame.tiles.size() &&
           game_over_frame.tiles.back().layer == sml::video::DrawLayer::hud &&
           game_over_frame.tiles.back().y == 143.0F);

    game_over.rules.view = sml::ViewLayout::fullscreen;
    game_over.rules.zoom = 5.0F;
    sml::configure_camera(game_over.camera, game_over.rules, 1280, 720);
    const sml::video::RenderFrame wide_game_over_frame =
        sml::video::compose_frame(game_over, catalog);
    expect(wide_game_over_frame.layout.world_view.width == 256 &&
           wide_game_over_frame.tiles.back().x == 200.0F &&
           wide_game_over_frame.tiles.back().y == 143.0F &&
           std::ranges::any_of(wide_game_over_frame.tiles, [](const sml::video::DrawTile& tile) {
               return tile.layer == sml::video::DrawLayer::hud && tile.tile == 0x2C &&
                      tile.x == 248.0F && tile.y == 143.0F;
           }));

    sml::GameState time_up;
    sml::start_game(time_up, resources);
    expect(sml::start_level(time_up, 0));
    time_up.phase = sml::GamePhase::player_dying;
    time_up.death.stage = sml::DeathStage::time_up;
    const sml::video::RenderFrame time_up_frame = sml::video::compose_frame(time_up, catalog);
    expect(std::ranges::any_of(time_up_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.tile == 0x2C && tile.x == 152.0F &&
               tile.y == 133.0F;
    }));

    sml::GameState bonus;
    sml::start_game(bonus, resources);
    expect(sml::start_level(bonus, 0));
    bonus.phase = sml::GamePhase::level_complete;
    bonus.completion.stage = sml::CompletionStage::bonus;
    bonus.bonus.stage = sml::BonusStage::waiting;
    bonus.bonus.prizes = {{sml::BonusPrize::one_life, sml::BonusPrize::two_lives,
                           sml::BonusPrize::flower, sml::BonusPrize::three_lives}};
    bonus.bonus.player_x = 0x10;
    bonus.bonus.player_y = 0x38;
    bonus.bonus.ladder_status = 1;
    const sml::video::RenderFrame bonus_frame = sml::video::compose_frame(bonus, catalog);
    expect(!bonus_frame.tiles.empty() && bonus_frame.tiles.front().tile == 0xF5 &&
           std::ranges::any_of(bonus_frame.tiles, [](const sml::video::DrawTile& tile) {
               return tile.tile == 0xE5 && tile.x == 144.0F && tile.y == 96.0F;
           }));

    bonus.bonus.stage = sml::BonusStage::draw;
    const sml::video::RenderFrame bonus_draw = sml::video::compose_frame(bonus, catalog);
    expect(std::ranges::any_of(bonus_draw.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud && tile.x == 88.0F && tile.y == 32.0F;
    }));

    bonus.rules.view = sml::ViewLayout::expanded_follow;
    bonus.rules.zoom = 5.0F;
    sml::configure_camera(bonus.camera, bonus.rules, 1'280, 720);
    bonus.bonus.stage = sml::BonusStage::waiting;
    const sml::video::RenderFrame wide_bonus = sml::video::compose_frame(bonus, catalog);
    expect(wide_bonus.layout.world_view.width == 256 && !wide_bonus.tiles.empty() &&
           wide_bonus.tiles.front().x == 48.0F &&
           std::ranges::any_of(wide_bonus.tiles, [](const sml::video::DrawTile& tile) {
               return tile.tile == 0xE5 && tile.x == 192.0F && tile.y == 96.0F;
           }));

    bonus.rules = sml::original_rules();
    bonus.bonus.stage = sml::BonusStage::ascending;
    const sml::video::RenderFrame original_climb = sml::video::compose_frame(bonus, catalog);
    expect(std::ranges::any_of(original_climb.tiles, [](const sml::video::DrawTile& tile) {
        return tile.bank == sml::video::TileBank::world_sprite && tile.tile == 0x02;
    }));
    bonus.rules = sml::enhanced_rules();
    const sml::video::RenderFrame enhanced_climb = sml::video::compose_frame(bonus, catalog);
    expect(std::ranges::any_of(enhanced_climb.tiles, [](const sml::video::DrawTile& tile) {
        return tile.bank == sml::video::TileBank::world_sprite && tile.tile == 0x08;
    }));

    sml::GameState wide_coin;
    sml::GameRules wide_coin_rules = sml::enhanced_rules();
    wide_coin_rules.world = sml::WorldPolicy::expanded_persistent;
    wide_coin_rules.view = sml::ViewLayout::expanded_follow;
    sml::start_game(wide_coin, resources, wide_coin_rules);
    expect(sml::start_level(wide_coin, 0));
    sml::configure_camera(wide_coin.camera, wide_coin.rules, 1'280, 720);
    expect(sml::set_tile(wide_coin.world, 100, 10, 0xF4));
    wide_coin.camera.x = 700.0F;
    const sml::video::RenderFrame wide_coin_frame = sml::video::compose_frame(wide_coin, catalog);
    expect(std::ranges::any_of(wide_coin_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::background && tile.tile == 0xF4 &&
               tile.x == 100.0F && tile.y == 96.0F;
    }));

    // The World 1-3/2-3 boss ending owns one centered 160-pixel virtual
    // camera. Its decoded terrain still fills the wider view on both sides.
    sml::GameState wide_ending;
    sml::GameRules wide_ending_rules = sml::enhanced_rules();
    wide_ending_rules.world = sml::WorldPolicy::expanded_persistent;
    wide_ending_rules.view = sml::ViewLayout::expanded_follow;
    sml::start_game(wide_ending, resources, wide_ending_rules);
    expect(sml::start_level(wide_ending, 0));
    sml::configure_camera(wide_ending.camera, wide_ending.rules, 1'280, 720);
    wide_ending.phase = sml::GamePhase::ending;
    wide_ending.completion.stage = sml::CompletionStage::ending;
    wide_ending.ending.stage = sml::EndingStage::boss_gate_opening;
    wide_ending.ending.counter = 4;
    wide_ending.ending.player_visible = false;
    const sml::video::RenderFrame wide_ending_frame =
        sml::video::compose_frame(wide_ending, catalog);
    expect(wide_ending_frame.layout.world_view.width == 256 &&
           std::ranges::any_of(wide_ending_frame.tiles,
                               [](const sml::video::DrawTile& tile) {
                                   return tile.layer == sml::video::DrawLayer::background &&
                                          tile.x <= 0.0F;
                               }) &&
           std::ranges::any_of(wide_ending_frame.tiles,
                               [](const sml::video::DrawTile& tile) {
                                   return tile.layer == sml::video::DrawLayer::background &&
                                          tile.x >= 248.0F;
                               }) &&
           std::ranges::any_of(wide_ending_frame.tiles, [](const sml::video::DrawTile& tile) {
               return tile.layer == sml::video::DrawLayer::background && tile.tile == 0x2C &&
                      tile.x == 192.0F && tile.y == 88.0F;
           }));

    // Scripted scrolling advances the world once, and the opened gate remains
    // cleared at its moving world-relative position. It cannot reappear at the
    // old fixed right-edge patch or expose a blank strip from double scrolling.
    wide_ending.ending.stage = sml::EndingStage::scroll_to_fake_daisy;
    wide_ending.ending.scene_origin_x = 48;
    wide_ending.ending.scroll_x = 30;
    wide_ending.camera.stream_x = 110.0F;
    wide_ending.world.columns[28].tiles[9] = 0x60;
    wide_ending.world.columns[29].tiles[0] = 0x61;
    const sml::video::RenderFrame scrolling_ending_frame =
        sml::video::compose_frame(wide_ending, catalog);
    expect(std::ranges::any_of(scrolling_ending_frame.tiles,
                               [](const sml::video::DrawTile& tile) {
                                   return tile.layer == sml::video::DrawLayer::background &&
                                          tile.tile == 0x61 && tile.x == 170.0F;
                               }) &&
           std::ranges::any_of(scrolling_ending_frame.tiles, [](const sml::video::DrawTile& tile) {
               return tile.layer == sml::video::DrawLayer::background && tile.tile == 0x2C &&
                      tile.x == 162.0F && tile.y == 88.0F;
           }));
    if (catalog.presentation.ending_hangar.width != 0) {
        const std::uint8_t first_hangar_tile = catalog.presentation.ending_hangar.at(0, 0);
        expect(std::ranges::any_of(
            scrolling_ending_frame.tiles, [first_hangar_tile](const sml::video::DrawTile& tile) {
                return tile.layer == sml::video::DrawLayer::background &&
                       tile.tile == first_hangar_tile && tile.x == 178.0F && tile.y == 16.0F;
            }));
    }

    // A lifecycle change can occur after visibility was cached for this
    // frame. Terminal actors must never leak one stale sprite into output.
    sml::GameState terminal;
    sml::start_game(terminal, resources);
    expect(sml::start_level(terminal, 0));
    sml::Entity stale;
    stale.id = {0x1234U};
    stale.lifecycle = sml::EntityLifecycle::completed;
    stale.position = {40, 80};
    stale.frame = {};
    stale.visible = true;
    terminal.entities.entities.push_back(stale);
    const sml::video::RenderFrame terminal_frame = sml::video::compose_frame(terminal, catalog);
    expect(std::ranges::none_of(terminal_frame.tiles, [&stale](const sml::video::DrawTile& tile) {
        return tile.entity == stale.id;
    }));

    // Dedicated power-ups render the live sprite selected by their semantic
    // script, never the unrelated actor ID used for collision and collection.
    sml::GameState power_up;
    sml::start_game(power_up, resources);
    expect(sml::start_level(power_up, 0));
    power_up.power_up = {
        .active = true,
        .kind = sml::ActorKind::mushroom_emerging,
        .speed = {},
        .moving_right = true,
        .frame = sml::PowerUpFrame::mushroom,
        .movement = {},
        .position = {80, 72},
    };
    const sml::content::Metasprite& mushroom = catalog.graphics.enemy_sprites[0x16].right;
    expect(!mushroom.parts.empty());
    const sml::video::RenderFrame mushroom_frame = sml::video::compose_frame(power_up, catalog);
    expect(std::ranges::any_of(mushroom_frame.tiles, [&mushroom](const sml::video::DrawTile& tile) {
        const sml::content::SpritePart& part = mushroom.parts.front();
        return tile.tile == part.tile && tile.x == static_cast<float>(72 + part.x) &&
               tile.y == static_cast<float>(56 + part.y);
    }));

    power_up.power_up.kind = sml::ActorKind::star;
    power_up.power_up.frame = sml::PowerUpFrame::star;
    const sml::content::Metasprite& star = catalog.graphics.enemy_sprites[0x19].right;
    expect(!star.parts.empty());
    const sml::video::RenderFrame star_frame = sml::video::compose_frame(power_up, catalog);
    expect(std::ranges::any_of(star_frame.tiles, [&star](const sml::video::DrawTile& tile) {
        const sml::content::SpritePart& part = star.parts.front();
        return tile.tile == part.tile && tile.x == static_cast<float>(72 + part.x) &&
               tile.y == static_cast<float>(56 + part.y);
    }));

    // Vehicle stages select their decoded Marine Pop/Sky Pop player
    // metasprites and render shots in stream-relative world coordinates.
    sml::GameState vehicle;
    sml::start_game(vehicle, resources);
    expect(sml::start_level(vehicle, 5));
    sml::step_game(vehicle, {.held = {.jump = true}, .pressed = {.jump = true}});
    const sml::video::RenderFrame vehicle_frame = sml::video::compose_frame(vehicle, catalog);
    const sml::content::Metasprite& marine = catalog.graphics.player_sprites[0x0A].right;
    expect(!marine.parts.empty());
    expect(std::ranges::any_of(
        vehicle_frame.tiles, [&marine, &vehicle](const sml::video::DrawTile& tile) {
            return tile.layer == sml::video::DrawLayer::sprite &&
                   tile.tile == marine.parts.front().tile &&
                   tile.x == static_cast<float>(vehicle.player.position.x + marine.parts.front().x);
        }));
    expect(std::ranges::any_of(vehicle_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::sprite && tile.tile == 0x7A && tile.x == 44.0F;
    }));

    // Transient cartridge effects remain explicit game state. Death uses the
    // dedicated mirrored two-by-two sprite at the scripted Y, score feedback
    // stays fixed in the virtual stream, and debris preserves its orientation.
    sml::GameState effects;
    sml::start_game(effects, resources);
    expect(sml::start_level(effects, 0));
    effects.camera.x = 8.0F;
    effects.death.stage = sml::DeathStage::falling;
    effects.death.sprite_y = 100;
    effects.phase = sml::GamePhase::player_dying;
    effects.player.position.x = 40;
    effects.combat.score_floaties[0] = {
        .active = true,
        .score = sml::ScoreKind::points_1000,
        .ttl = 0x20,
        .movement_phase = 0,
        .position = {80, 60},
    };
    effects.item_effects.block_fragments[0] = {
        .active = true,
        .phase = sml::BlockFragmentPhase::rising,
        .trajectory_step = 7,
        .position = {96, 72},
        .moving_left = true,
    };
    const sml::video::RenderFrame effects_frame = sml::video::compose_frame(effects, catalog);
    expect(std::ranges::any_of(effects_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.tile == 0x59 && tile.x == 72.0F && tile.y == 60.0F;
    }));
    expect(std::ranges::any_of(effects_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.tile == 0x0F && tile.x == 80.0F && tile.y == 56.0F && tile.flip_x;
    }));

    // Block fragments retain their world position while a wider view moves;
    // presentation alone applies the new camera origin.
    sml::GameState moved_effects = effects;
    moved_effects.camera.x = 24.0F;
    const sml::video::RenderFrame moved_effects_frame =
        sml::video::compose_frame(moved_effects, catalog);
    expect(moved_effects.item_effects.block_fragments[0].position.x == 96);
    expect(std::ranges::any_of(moved_effects_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.tile == 0x0F && tile.x == 64.0F && tile.y == 56.0F && tile.flip_x;
    }));

    // A block coin is a live four-phase sprite, not one static score glyph.
    // Verify both the selected tile IDs and the final cartridge pixels so a
    // renderer shortcut cannot make only some phases appear frozen.
    constexpr std::array<std::uint8_t, 4> coin_tiles{{0xF7, 0xF8, 0xF7, 0xF6}};
    std::array<std::vector<std::uint8_t>, 4> coin_pixels;
    effects.combat.score_floaties[0].score = sml::ScoreKind::coin;
    for (std::size_t phase = 0; phase < coin_tiles.size(); ++phase) {
        effects.combat.score_floaties[0].movement_phase = static_cast<std::uint8_t>(phase);
        const sml::video::RenderFrame coin_frame = sml::video::compose_frame(effects, catalog);
        expect(std::ranges::any_of(
            coin_frame.tiles, [tile = coin_tiles[phase]](const sml::video::DrawTile& command) {
                return command.bank == sml::video::TileBank::world_sprite && command.tile == tile &&
                       command.x == 72.0F && command.y == 60.0F;
            }));
        coin_pixels[phase] = sml::video::rasterize(coin_frame, catalog).shades;
    }
    expect(coin_pixels[0] != coin_pixels[1] && coin_pixels[0] == coin_pixels[2] &&
           coin_pixels[0] != coin_pixels[3] && coin_pixels[1] != coin_pixels[3]);

    const std::size_t death_parts = static_cast<std::size_t>(
        std::ranges::count_if(effects_frame.tiles, [](const sml::video::DrawTile& tile) {
            return (tile.tile == 0x0F || tile.tile == 0x1F) && tile.x >= 32.0F && tile.x <= 40.0F &&
                   tile.y >= 76.0F && tile.y <= 84.0F;
        }));
    expect(death_parts == 4);

    sml::GameState scrolling_score;
    sml::start_game(scrolling_score, resources);
    expect(sml::start_level(scrolling_score, 0));
    scrolling_score.camera.stream_x = 8.0F;
    scrolling_score.camera.x = 8.0F;
    sml::spawn_score_floaty(scrolling_score, sml::ScoreKind::points_1000, {80, 60});
    scrolling_score.camera.stream_x = 10.0F;
    scrolling_score.camera.x = 10.0F;
    const sml::video::RenderFrame scrolling_score_frame =
        sml::video::compose_frame(scrolling_score, catalog);
    expect(std::ranges::any_of(scrolling_score_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.tile == 0x59 && tile.x == 72.0F && tile.y == 60.0F;
    }));

    // Expanded floaties remain attached to the defeated actor or block while
    // the independent cartridge stream continues to advance.
    sml::GameRules persistent_score_rules = sml::enhanced_rules();
    persistent_score_rules.world = sml::WorldPolicy::expanded_persistent;
    persistent_score_rules.view = sml::ViewLayout::fullscreen;
    sml::GameState persistent_score;
    sml::start_game(persistent_score, resources, persistent_score_rules);
    expect(sml::start_level(persistent_score, 0));
    persistent_score.camera.stream_x = 8.0F;
    persistent_score.camera.x = 0.0F;
    sml::spawn_score_floaty(persistent_score, sml::ScoreKind::points_1000, {80, 60});
    persistent_score.camera.stream_x = 40.0F;
    const sml::video::RenderFrame persistent_score_frame =
        sml::video::compose_frame(persistent_score, catalog);
    expect(persistent_score.combat.score_floaties[0].world_space);
    expect(std::ranges::any_of(persistent_score_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.tile == 0x59 && tile.x == 80.0F && tile.y == 60.0F;
    }));

    sml::GameState player_frames;
    sml::start_game(player_frames, resources);
    expect(sml::start_level(player_frames, 0));
    player_frames.phase = sml::GamePhase::playing;
    player_frames.player.power_transition = sml::PowerTransition::growing;
    player_frames.player.power_transition_ticks = 0x4C;
    player_frames.player.body = sml::PlayerBody::large;
    player_frames.player.pose = sml::PlayerPose::standing;
    const sml::video::RenderFrame growing_frame = sml::video::compose_frame(player_frames, catalog);
    const sml::content::SpritePart& large_idle =
        catalog.graphics.player_sprites[0x10].right.parts.front();
    expect(
        std::ranges::any_of(growing_frame.tiles, [&large_idle](const sml::video::DrawTile& tile) {
            return tile.layer == sml::video::DrawLayer::sprite && tile.tile == large_idle.tile &&
                   tile.x == static_cast<float>(34 + large_idle.x);
        }));
    player_frames.pipe.transition = sml::PipeTransition::entering;
    const sml::video::RenderFrame pipe_frame = sml::video::compose_frame(player_frames, catalog);
    expect(std::ranges::any_of(pipe_frame.tiles, [&large_idle](const sml::video::DrawTile& tile) {
        return tile.tile == large_idle.tile && tile.x == static_cast<float>(34 + large_idle.x) &&
               tile.behind_terrain;
    }));

    // Pipe-embedded actor families share the solid-terrain mask. Their upper
    // pixels remain visible while the complete pipe geometry occludes their
    // lower metasprite in both CPU and GPU render paths.
    sml::Entity pipe_actor;
    pipe_actor.id = {900};
    pipe_actor.actor = sml::ActorKind::pakkun_flower;
    pipe_actor.lifecycle = sml::EntityLifecycle::active;
    pipe_actor.frame = {0x04};
    pipe_actor.position = {40, 112};
    pipe_actor.visible = true;
    player_frames.entities.entities.push_back(pipe_actor);
    const sml::video::RenderFrame plant_frame = sml::video::compose_frame(player_frames, catalog);
    expect(std::ranges::any_of(plant_frame.tiles, [&pipe_actor](const sml::video::DrawTile& tile) {
        return tile.entity == pipe_actor.id && tile.behind_background && tile.behind_terrain;
    }));
    player_frames.entities.entities[0].actor = sml::ActorKind::gao_or_nyololin;
    const sml::video::RenderFrame shooter_frame = sml::video::compose_frame(player_frames, catalog);
    expect(
        std::ranges::any_of(shooter_frame.tiles, [&pipe_actor](const sml::video::DrawTile& tile) {
            return tile.entity == pipe_actor.id && tile.behind_background && tile.behind_terrain;
        }));
    player_frames.entities.entities.clear();

    player_frames.pipe.transition = sml::PipeTransition::none;
    player_frames.player.power_transition = sml::PowerTransition::none;
    player_frames.player.form = sml::PlayerForm::small;
    player_frames.player.body = sml::PlayerBody::small;
    player_frames.player.pose = sml::PlayerPose::walk_three;
    player_frames.tick += 97;
    const sml::content::SpritePart& third_walk =
        catalog.graphics.player_sprites[3].right.parts.front();
    const sml::video::RenderFrame counter_frame = sml::video::compose_frame(player_frames, catalog);
    expect(
        std::ranges::any_of(counter_frame.tiles, [&third_walk](const sml::video::DrawTile& tile) {
            return tile.tile == third_walk.tile && tile.x == static_cast<float>(34 + third_walk.x);
        }));

    // Hostile detached rounds render after Mario/Marine Pop so their overlap
    // is legible in wide vehicle stages; their position remains world-space.
    sml::Entity hostile_round;
    hostile_round.id = {901};
    hostile_round.actor = sml::ActorKind::fireball;
    hostile_round.lifecycle = sml::EntityLifecycle::active;
    hostile_round.frame = {0x45};
    hostile_round.position = player_frames.player.position;
    hostile_round.visible = true;
    player_frames.entities.entities.push_back(hostile_round);
    const sml::video::RenderFrame hostile_frame = sml::video::compose_frame(player_frames, catalog);
    const auto player_tile =
        std::ranges::find_if(hostile_frame.tiles, [&third_walk](const sml::video::DrawTile& tile) {
            return tile.entity.value == 0 && tile.bank == sml::video::TileBank::world_sprite &&
                   tile.tile == third_walk.tile;
        });
    const auto hostile_tile = std::ranges::find_if(
        hostile_frame.tiles, [&hostile_round](const sml::video::DrawTile& tile) {
            return tile.entity == hostile_round.id;
        });
    expect(player_tile != hostile_frame.tiles.end() && hostile_tile != hostile_frame.tiles.end() &&
           player_tile < hostile_tile);
    player_frames.entities.entities.clear();

    sml::GameState animated;
    sml::start_game(animated, resources);
    expect(sml::start_level(animated, 2));
    animated.tick = 0;
    expect(sml::video::compose_frame(animated, catalog).animated_background);
    animated.vehicle.mode = sml::VehicleMode::sky_pop;
    expect(!sml::video::compose_frame(animated, catalog).animated_background);

    // Ending presentation consumes the decoded hangar, ending-object
    // metasprites, font, and credits instead of substituting host text.
    sml::GameState ending;
    sml::start_game(ending, resources);
    expect(sml::start_level(ending, 11));
    ending.phase = sml::GamePhase::ending;
    ending.completion.stage = sml::CompletionStage::ending;
    ending.ending.stage = sml::EndingStage::hangar_setup;
    ending.ending.player_visible = true;
    ending.ending.player_x = 0x38;
    ending.ending.player_y = 0x7E;
    const sml::video::RenderFrame hangar_frame = sml::video::compose_frame(ending, catalog);
    expect(std::ranges::any_of(hangar_frame.tiles, [&catalog](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::background &&
               tile.tile == catalog.presentation.ending_hangar.at(0, 0) && tile.x == 0.0F &&
               tile.y == 16.0F;
    }));

    ending.ending.stage = sml::EndingStage::credits_hold;
    ending.ending.credits_page = 0;
    ending.ending.scroll_y = 0x20;
    const sml::video::RenderFrame credits_frame = sml::video::compose_frame(ending, catalog);
    expect(std::ranges::any_of(credits_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::hud &&
               tile.tile == sml::content::font_tile('p') && tile.y == 112.0F;
    }));

    ending.ending.stage = sml::EndingStage::the_end;
    ending.ending.letter_x = {{0x3C, 0x44, 0x4C, 0x5C, 0x64, 0x6C}};
    const sml::video::RenderFrame end_frame = sml::video::compose_frame(ending, catalog);
    expect(std::ranges::any_of(end_frame.tiles, [](const sml::video::DrawTile& tile) {
        return tile.bank == sml::video::TileBank::world_sprite && tile.tile == 0x52 &&
               tile.x == 52.0F && tile.y == 62.0F;
    }));

    // Expanded ending scenes are deliberately centered in the larger native
    // composition; the surrounding canvas is real view area, not scaling.
    ending.rules.view = sml::ViewLayout::expanded_follow;
    ending.rules.zoom = 1.0F;
    sml::configure_camera(ending.camera, ending.rules, 1'920, 1'080);
    ending.ending.stage = sml::EndingStage::hangar_setup;
    const sml::video::RenderFrame wide_hangar = sml::video::compose_frame(ending, catalog);
    expect(std::ranges::any_of(wide_hangar.tiles, [&catalog](const sml::video::DrawTile& tile) {
        return tile.tile == catalog.presentation.ending_hangar.at(0, 0) && tile.x == 880.0F &&
               tile.y == 484.0F;
    }));

    // Gate/Fake Daisy states use the same centered virtual scene as the final
    // cinematics while decoded neighboring terrain fills the wide canvas.
    ending.ending.stage = sml::EndingStage::boss_gate_opening;
    ending.ending.counter = 4;
    ending.camera.stream_x = 1'200.0F;
    ending.camera.x = 1'000.0F;
    ending.camera.y = 0.0F;
    const sml::video::RenderFrame wide_gate = sml::video::compose_frame(ending, catalog);
    expect(std::ranges::any_of(wide_gate.tiles, [](const sml::video::DrawTile& tile) {
        return tile.layer == sml::video::DrawLayer::background && tile.tile == 0x2C &&
               tile.x == 1'024.0F && tile.y == 556.0F;
    }));
#endif
    return 0;
}
