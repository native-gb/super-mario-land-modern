#include "content/game_resources.hpp"
#include "content/rom.hpp"
#include "controls_menu.hpp"
#include "debug_layout.hpp"
#include "debug_menu.hpp"
#include "video/output.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

void expect(bool condition) {
    if (!condition)
        std::abort();
}

std::vector<std::uint8_t> read_target(SDL_Renderer* renderer, SDL_Texture* target) {
    expect(SDL_SetRenderTarget(renderer, target));
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
    expect(surface != nullptr);
    const std::size_t size = static_cast<std::size_t>(surface->pitch * surface->h);
    const auto* begin = static_cast<const std::uint8_t*>(surface->pixels);
    std::vector<std::uint8_t> pixels(begin, begin + size);
    SDL_DestroySurface(surface);
    expect(SDL_SetRenderTarget(renderer, nullptr));
    return pixels;
}

} // namespace

int main() {
    // The public workspace exposes ordinary settings without developer state;
    // the tester workspace opens the compact inspection and setup surface.
    sml::DebugUi debug;
    sml::ControlsMenu controls;
    sml::apply_tool_layout(debug, controls, sml::ToolLayout::deployed);
    expect(debug.visible && debug.settings_window && debug.display_window && controls.visible &&
           !debug.state_window && !debug.entities_window && !debug.overlays_window &&
           !debug.setup_window);
    sml::apply_tool_layout(debug, controls, sml::ToolLayout::tester);
    expect(debug.visible && !debug.settings_window && debug.display_window && !controls.visible &&
           debug.state_window && debug.entities_window && debug.overlays_window &&
           debug.setup_window);
    sml::toggle_tool_layout(debug, controls, sml::ToolLayout::tester);
    expect(!debug.visible && !controls.visible);
    sml::toggle_tool_layout(debug, controls, sml::ToolLayout::deployed);
    expect(debug.visible && debug.layout == sml::ToolLayout::deployed && controls.visible);

    (void)SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    expect(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    expect(SDL_CreateWindowAndRenderer("SML backend comparison", 32, 24, SDL_WINDOW_HIDDEN, &window,
                                       &renderer));
    SDL_Texture* target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 32, 24);
    expect(target != nullptr);

    sml::content::Catalog content;
    sml::content::WorldGraphics& graphics = content.graphics.worlds[0];
    graphics.world = 1;
    for (int y = 0; y < sml::tile_size; ++y) {
        for (int x = 0; x < sml::tile_size; ++x) {
            const std::size_t pixel = static_cast<std::size_t>(y * sml::tile_size + x);
            graphics.background.tiles[1].pixels[pixel] = x < 4 ? 0 : 2;
            graphics.sprites.tiles[2].pixels[pixel] = 3;
            graphics.sprites.tiles[3].pixels[pixel] = x == y ? 1 : 0;
            content.graphics.title.tiles[4].pixels[pixel] = y < 4 ? 1 : 3;
        }
    }
    sml::video::RenderFrame frame;
    frame.layout.host_width = 32;
    frame.layout.host_height = 24;
    frame.layout.scale = 2.0F;
    frame.world = 1;
    sml::video::DrawTile background;
    background.tile = 1;
    sml::video::DrawTile terrain = background;
    terrain.x = 8.0F;
    terrain.terrain_mask = true;
    sml::video::DrawTile priority_sprite;
    priority_sprite.bank = sml::video::TileBank::world_sprite;
    priority_sprite.layer = sml::video::DrawLayer::sprite;
    priority_sprite.tile = 2;
    priority_sprite.behind_background = true;
    sml::video::DrawTile embedded_sprite = priority_sprite;
    embedded_sprite.x = 8.0F;
    embedded_sprite.behind_background = false;
    embedded_sprite.behind_terrain = true;
    sml::video::DrawTile flipped_sprite;
    flipped_sprite.bank = sml::video::TileBank::world_sprite;
    flipped_sprite.layer = sml::video::DrawLayer::sprite;
    flipped_sprite.tile = 3;
    flipped_sprite.x = 16.0F;
    flipped_sprite.flip_x = true;
    sml::video::DrawTile title;
    title.bank = sml::video::TileBank::title;
    title.layer = sml::video::DrawLayer::hud;
    title.tile = 4;
    title.y = 8.0F;
    frame.tiles = {background, terrain, priority_sprite, embedded_sprite, flipped_sprite, title};

    // Shade priority exposes sprites through shade-zero background pixels,
    // while the separate terrain mask fully occludes an embedded sprite over
    // the same decoded tile graphic.
    const sml::video::PixelFrame raster = sml::video::rasterize(frame, content);
    const auto shade = [&raster](int x, int y) {
        return raster.shades[static_cast<std::size_t>(y * raster.width + x)];
    };
    expect(shade(2, 2) == 3 && shade(12, 2) == 2);
    expect(shade(18, 2) == 0 && shade(28, 2) == 2);

    sml::video::Output output;
    const auto compare_backends = [&]() {
        expect(sml::video::draw_output(output, renderer, target, frame, content,
                                       sml::video::RenderBackend::cpu_raster));
        expect(output.active_backend == sml::video::RenderBackend::cpu_raster);
        const std::vector<std::uint8_t> cpu = read_target(renderer, target);
        expect(sml::video::draw_output(output, renderer, target, frame, content,
                                       sml::video::RenderBackend::gpu_atlas));
        expect(output.active_backend == sml::video::RenderBackend::gpu_atlas);
        const std::vector<std::uint8_t> gpu = read_target(renderer, target);
        expect(cpu.size() == gpu.size() && std::memcmp(cpu.data(), gpu.data(), cpu.size()) == 0);
    };
    compare_backends();

    // The ordered screen-disintegration effect is applied at the same command
    // boundary by both backends, including after priority-sprite restoration.
    frame.disintegration_step = 3;
    frame.disintegration_boundary = 4;
    frame.disintegration_view = {0, 0, 16, 8};
    compare_backends();

    sml::video::shutdown_output(output);
    SDL_DestroyTexture(target);

#ifdef SML_MODERN_TEST_ROM
    // A full decoded level at the default 1280x720 presentation scale follows
    // the same backend contract as the focused synthetic priority cases.
    sml::content::Rom rom;
    sml::content::Catalog real_content;
    std::string error;
    expect(sml::content::load_rom(SML_MODERN_TEST_ROM, rom, error));
    expect(sml::content::extract_catalog(rom, real_content, error));
    sml::GameState game;
    sml::GameRules rules;
    rules.world = sml::WorldPolicy::expanded_persistent;
    rules.view = sml::ViewLayout::expanded_follow;
    rules.zoom = 5.0F;
    sml::start_game(game, sml::content::make_game_resources(real_content), rules);
    expect(sml::start_level(game, 0));
    sml::configure_camera(game.camera, game.rules, 1280, 720);
    const sml::video::RenderFrame gameplay = sml::video::compose_frame(game, real_content);
    expect(gameplay.tiles.size() > 100U);
    expect(std::ranges::any_of(gameplay.tiles, [](const sml::video::DrawTile& tile) {
        return tile.bank == sml::video::TileBank::world_background;
    }));
    target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 1280, 720);
    expect(target != nullptr);
    sml::video::Output gameplay_output;
    expect(sml::video::draw_output(gameplay_output, renderer, target, gameplay, real_content,
                                   sml::video::RenderBackend::cpu_raster));
    const std::vector<std::uint8_t> cpu_gameplay = read_target(renderer, target);
    expect(sml::video::draw_output(gameplay_output, renderer, target, gameplay, real_content,
                                   sml::video::RenderBackend::gpu_atlas));
    expect(gameplay_output.active_backend == sml::video::RenderBackend::gpu_atlas);
    const std::vector<std::uint8_t> gpu_gameplay = read_target(renderer, target);
    expect(cpu_gameplay.size() == gpu_gameplay.size() &&
           std::memcmp(cpu_gameplay.data(), gpu_gameplay.data(), cpu_gameplay.size()) == 0);
    sml::video::shutdown_output(gameplay_output);
    SDL_DestroyTexture(target);
#endif

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
