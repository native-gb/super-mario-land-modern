#include "tools/presentation_capture.hpp"

#include "content/game_resources.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace sml::capture {
namespace {

bool begin_pipe_entry(GameState& game, std::size_t route_index) {
    if (route_index >= game.world.pipes.size())
        return false;
    const PipeRoute& route = game.world.pipes[route_index];
    if (terrain_at(game.world, route.column, route.row) != TerrainRole::downward_pipe)
        return false;

    game.camera.stream_x = static_cast<float>((route.column / 20U) * 160U);
    game.camera.x = game.camera.stream_x;
    game.player.position = {
        static_cast<int>(route.column * tile_size),
        level_top + static_cast<int>(route.row * tile_size) - 16,
    };
    game.player.grounded = true;
    return try_begin_pipe_entry(game, {.held = {.down = true}, .pressed = {}});
}

bool enter_room(GameState& game, std::size_t route_index, std::string& error) {
    if (!begin_pipe_entry(game, route_index)) {
        error = "could not prepare auxiliary-room pipe entry";
        return false;
    }
    for (int tick = 0; tick < 80 && game.world.location != WorldLocation::auxiliary_room; ++tick) {
        step_game(game);
    }
    if (game.world.location != WorldLocation::auxiliary_room ||
        game.pipe.transition != PipeTransition::none) {
        error = "auxiliary-room capture did not reach ordinary room play";
        return false;
    }
    return true;
}

} // namespace

bool capture_rooms(const content::Catalog& catalog, const std::filesystem::path& directory,
                   std::string& error) {
    const GameResources resources = content::make_game_resources(catalog);
    for (std::uint8_t level = 0; level < 12; ++level) {
        GameState inventory;
        start_game(inventory, resources, enhanced_rules());
        if (!start_level(inventory, level)) {
            error = "could not prepare auxiliary-room level";
            return false;
        }
        const std::size_t route_count = inventory.world.pipes.size();
        for (std::size_t route = 0; route < route_count; ++route) {
            GameState game;
            start_game(game, resources, enhanced_rules());
            if (!start_level(game, level) || !enter_room(game, route, error))
                return false;

            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "room-w%u-%u-route-%zu-room-%u",
                                static_cast<unsigned>(level / 3U + 1U),
                                static_cast<unsigned>(level % 3U + 1U), route + 1U,
                                static_cast<unsigned>(game.world.room));
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
    }
    return true;
}

} // namespace sml::capture
