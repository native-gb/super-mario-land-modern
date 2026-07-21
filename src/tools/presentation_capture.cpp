#include "tools/presentation_capture.hpp"
#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "game/entities.hpp"
#include "video/frame.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace sml::capture {
namespace {

constexpr std::array<std::array<std::uint8_t, 3>, 4> palette{{
    {{224, 248, 208}},
    {{136, 192, 112}},
    {{52, 104, 76}},
    {{8, 24, 32}},
}};

} // namespace

bool write_capture(const std::filesystem::path& directory, const char* name,
                   const sml::GameState& game, const sml::content::Catalog& catalog,
                   std::string& error) {
    const sml::video::PixelFrame frame =
        sml::video::rasterize(sml::video::compose_frame(game, catalog), catalog);
    if (frame.width != sml::original_view_width || frame.height != sml::original_view_height) {
        error = "reference captures require the original 160x144 view";
        return false;
    }

    const std::filesystem::path path = directory / (std::string(name) + ".ppm");
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        error = "could not open capture output: " + path.string();
        return false;
    }
    output << "P6\n160 144\n255\n";
    for (const std::uint8_t shade : frame.shades) {
        const auto& color = palette[std::min<std::size_t>(shade, 3U)];
        output.write(reinterpret_cast<const char*>(color.data()),
                     static_cast<std::streamsize>(color.size()));
    }
    if (!output) {
        error = "could not write capture output: " + path.string();
        return false;
    }
    return true;
}

bool capture_flow(const sml::content::Catalog& catalog, const std::filesystem::path& directory,
                  std::string& error) {
    const sml::GameResources resources = sml::content::make_game_resources(catalog);

    // Keep these recipes aligned with the native reference capture tool. They
    // compare semantic scene setup, composition, sprite priority, and pixels
    // without checking ROM-derived images into either repository.
    sml::GameState title;
    sml::start_game(title, resources);
    if (!write_capture(directory, "flow-title-normal", title, catalog, error))
        return false;
    title.session.wins = 1;
    if (!write_capture(directory, "flow-title-expert", title, catalog, error))
        return false;
    title.session.wins = 2;
    if (!write_capture(directory, "flow-title-level-select", title, catalog, error))
        return false;

    title.session.wins = 0;
    title.session.lives = 2;
    title.session.score = 123'400;
    title.session.continues = 3;
    title.session.top_score = 456'700;
    sml::step_game(title, {.held = {.select = true}, .pressed = {.select = true}});
    if (!write_capture(directory, "flow-title-continue-selected", title, catalog, error))
        return false;

    sml::GameState playing;
    sml::start_game(playing, resources);
    if (!sml::start_level(playing, 0)) {
        error = "could not prepare gameplay overlays";
        return false;
    }
    playing.session.lives = 7;
    playing.session.score = 123'400;
    playing.session.continues = 2;
    playing.session.coins = 45;
    if (!write_capture(directory, "flow-gameplay-hud", playing, catalog, error))
        return false;
    sml::step_game(playing, {.held = {.start = true}, .pressed = {.start = true}});
    return write_capture(directory, "flow-pause", playing, catalog, error) &&
           capture_flow_sequences(catalog, directory, error);
}

std::string level_capture_name(bool expert, std::uint8_t level, int camera) {
    char name[80]{};
    (void)std::snprintf(name, sizeof(name), "%s-w%u-%u-x%04u", expert ? "expert" : "normal",
                        static_cast<unsigned>(level / 3U + 1U),
                        static_cast<unsigned>(level % 3U + 1U), static_cast<unsigned>(camera));
    return name;
}

bool capture_campaign(const sml::content::Catalog& catalog, const std::filesystem::path& directory,
                      std::string& error) {
    const sml::GameResources resources = sml::content::make_game_resources(catalog);
    for (const bool expert : {false, true}) {
        for (std::uint8_t level = 0; level < 12; ++level) {
            const sml::LevelResource& authored = resources.levels[level];
            const int maximum_camera =
                std::max(static_cast<int>(authored.columns.size() * sml::tile_size) -
                             sml::original_view_width,
                         0);
            for (int camera = 0;;
                 camera = std::min(camera + sml::original_view_width, maximum_camera)) {
                sml::GameState game;
                sml::start_game(game, resources, sml::enhanced_rules());
                if (!sml::start_level(game, level, expert)) {
                    error = "could not prepare campaign viewport";
                    return false;
                }
                game.session.lives = 2;
                game.player.position.x = camera + 34;
                game.player.invulnerability = 0xFF;
                game.world.checkpoint_x = camera / 640 * 640;
                game.camera.stream_x = static_cast<float>(camera);
                game.camera.x = static_cast<float>(camera);

                // The native capture oracle bypasses streaming and installs
                // each authored actor intersecting this static viewport. Use
                // the same nine-slot setup before advancing four actor ticks.
                game.entities.original.next_spawn = game.entities.authored_count;
                for (sml::Entity& entity : game.entities.entities) {
                    entity.lifecycle = sml::EntityLifecycle::completed;
                    entity.visible = false;
                    entity.original_slot.reset();
                }
                std::size_t actor_slot = 0;
                for (std::size_t index = 0; index < game.entities.authored_count; ++index) {
                    sml::Entity& entity = game.entities.entities[index];
                    if ((entity.expert_only && !expert) ||
                        entity.authored_position.x + 32 < camera ||
                        entity.authored_position.x - 32 >= camera + sml::original_view_width) {
                        continue;
                    }
                    if (actor_slot > game.entities.original.slots.size()) {
                        error =
                            "presentation viewport contains more actor records than native slots";
                        return false;
                    }
                    entity.actor = entity.authored_actor;
                    entity.position = entity.authored_position;
                    sml::initialize_entity(entity, game.resources.actors);
                    entity.lifecycle = sml::EntityLifecycle::active;
                    if (actor_slot < game.entities.original.slots.size()) {
                        entity.original_slot = actor_slot;
                        game.entities.original.slots[actor_slot] = index;
                    }
                    ++actor_slot;
                }
                for (int tick = 0; tick < 4; ++tick)
                    sml::step_game(game);

                const std::string name = level_capture_name(expert, level, camera);
                if (!write_capture(directory, name.c_str(), game, catalog, error))
                    return false;
                if (camera == maximum_camera)
                    break;
            }
        }
    }
    return true;
}

} // namespace sml::capture

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <supported-rom.gb> <output-directory>\n",
                     argc > 0 ? argv[0] : "sml-modern-presentation-capture");
        return 2;
    }

    const std::filesystem::path directory = argv[2];
    std::error_code filesystem_error;
    std::filesystem::create_directories(directory, filesystem_error);
    if (filesystem_error) {
        std::fprintf(stderr, "could not create output directory: %s\n",
                     filesystem_error.message().c_str());
        return 1;
    }

    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::string error;
    if (!sml::content::load_rom(argv[1], rom, error) ||
        !sml::content::extract_catalog(rom, catalog, error) ||
        !sml::capture::capture_flow(catalog, directory, error) ||
        !sml::capture::capture_campaign(catalog, directory, error) ||
        !sml::capture::capture_rooms(catalog, directory, error) ||
        !sml::capture::capture_ending(catalog, directory, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    std::printf("Wrote presentation captures to %s\n", directory.string().c_str());
    return 0;
}
