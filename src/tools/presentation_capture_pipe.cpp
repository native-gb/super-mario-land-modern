#include "tools/presentation_capture_flow_internal.hpp"

#include <cstdio>

namespace sml::capture::flow_detail {
namespace {

const char* pipe_name(PipeTransition transition) {
    switch (transition) {
    case PipeTransition::none: return "None";
    case PipeTransition::entering: return "Entering";
    case PipeTransition::loading_room: return "Loading room";
    case PipeTransition::leaving_room: return "Leaving room";
    case PipeTransition::emerging: return "Emerging";
    }
    return "Unknown";
}

void replace_spaces(char* text) {
    for (; *text != '\0'; ++text) {
        if (*text == ' ')
            *text = '-';
    }
}

bool start_capture_level(GameState& game, const GameResources& resources, std::string& error) {
    start_game(game, resources, enhanced_rules());
    if (start_level(game, 0))
        return true;
    error = "could not prepare capture level";
    return false;
}

bool begin_pipe_entry(GameState& game, std::size_t route_index) {
    if (route_index >= game.world.pipes.size())
        return false;
    const PipeRoute& route = game.world.pipes[route_index];
    if (terrain_at(game.world, route.column, route.row) != TerrainRole::downward_pipe)
        return false;
    game.camera.stream_x = static_cast<float>((route.column / 20U) * original_view_width);
    game.camera.x = game.camera.stream_x;
    game.player.position = {
        static_cast<int>(route.column * tile_size),
        level_top + static_cast<int>(route.row * tile_size) - 16,
    };
    game.player.grounded = true;
    return try_begin_pipe_entry(game, {.held = {.down = true}, .pressed = {}});
}

bool pipe_redraw_blank(const GameState& game) {
    return game.pipe.redraw_ticks != 0 && (game.pipe.transition == PipeTransition::loading_room ||
                                           game.pipe.transition == PipeTransition::leaving_room);
}

bool capture_pipe_entry(const content::Catalog& catalog, const std::filesystem::path& directory,
                        GameState& game, std::string& error) {
    PipeTransition previous = PipeTransition::none;
    bool captured_redraw = false;
    for (int tick = 0; tick < 240; ++tick) {
        if (game.pipe.transition != previous) {
            previous = game.pipe.transition;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-pipe-%02u-%s",
                                static_cast<unsigned>(previous), pipe_name(previous));
            replace_spaces(name);
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (pipe_redraw_blank(game) && !captured_redraw) {
            captured_redraw = true;
            if (!write_capture(directory, "flow-pipe-entry-redraw-blank", game, catalog, error))
                return false;
        }
        if (previous == PipeTransition::none && tick != 0)
            break;
        step_game(game);
    }
    if (game.world.location == WorldLocation::auxiliary_room && captured_redraw)
        return true;
    error = "pipe entry did not reach the room through its redraw frame";
    return false;
}

bool prepare_room_exit(GameState& game, std::string& error) {
    std::size_t exit_column = 20;
    std::size_t exit_row = 16;
    for (std::size_t column = 0; column < 20 && exit_column == 20; ++column) {
        for (std::size_t row = 0; row < 16; ++row) {
            if (terrain_at(game.world, column, row) != TerrainRole::side_pipe)
                continue;
            exit_column = column;
            exit_row = row;
            break;
        }
    }
    if (exit_column >= 20 || exit_row >= 16) {
        error = "could not find room side-pipe exit";
        return false;
    }
    game.player.position = {
        static_cast<int>(exit_column * tile_size) - 14,
        level_top + static_cast<int>(exit_row * tile_size) - 13,
    };
    game.player.jump = JumpPhase::none;
    game.player.jump_curve = 0;
    game.player.grounded = true;
    step_game(game, {.held = {.right = true}, .pressed = {.right = true}});
    if (game.pipe.transition == PipeTransition::leaving_room)
        return true;
    error = "could not prepare room side-pipe exit";
    return false;
}

bool capture_pipe_exit(const content::Catalog& catalog, const std::filesystem::path& directory,
                       GameState& game, std::string& error) {
    PipeTransition previous = PipeTransition::none;
    unsigned blank_frames = 0;
    for (int tick = 0; tick < 240; ++tick) {
        if (game.pipe.transition != previous) {
            previous = game.pipe.transition;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-pipe-exit-%02u-%s",
                                static_cast<unsigned>(previous), pipe_name(previous));
            replace_spaces(name);
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (pipe_redraw_blank(game)) {
            ++blank_frames;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-pipe-exit-redraw-blank-%u", blank_frames);
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (previous == PipeTransition::none && tick != 0)
            break;
        step_game(game, {.held = {.right = true}, .pressed = {}});
    }
    if (game.world.location == WorldLocation::overworld &&
        game.pipe.transition == PipeTransition::none && blank_frames == 2) {
        return true;
    }
    error = "pipe exit did not complete through two redraw frames";
    return false;
}

} // namespace

bool capture_pipe(const content::Catalog& catalog, const GameResources& resources,
                  const std::filesystem::path& directory, std::string& error) {
    GameState game;
    if (!start_capture_level(game, resources, error) || !begin_pipe_entry(game, 0)) {
        error = "could not prepare pipe transition";
        return false;
    }
    return capture_pipe_entry(catalog, directory, game, error) && prepare_room_exit(game, error) &&
           capture_pipe_exit(catalog, directory, game, error);
}

} // namespace sml::capture::flow_detail
