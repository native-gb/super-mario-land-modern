#include "game/pipe.hpp"

#include "game/state.hpp"

namespace sml {
namespace {

constexpr int player_sprite_extent = 16;
constexpr int player_foot_anchor = 22;
constexpr int room_redraw_screen_anchor = 50;
constexpr int room_entry_screen_anchor = 29;
constexpr int room_entry_foot_y = 32;
constexpr int side_pipe_travel = 24;
constexpr int overworld_emergence_height = 18;

void stop_player(Player& player) {
    player.jump = JumpPhase::none;
    player.jump_curve = 0;
    player.jump_restore = 0;
    player.grounded = true;
    player.coyote_ticks = 0;
    player.smooth_fall = false;
    player.movement = MovementMode::stopped;
    player.momentum = 0;
}

} // namespace

bool begin_pipe_route(GameState& game, std::size_t route_index) {
    if (game.phase != GamePhase::playing || game.world.location != WorldLocation::overworld ||
        route_index >= game.world.pipes.size()) {
        return false;
    }

    const PipeRoute& route = game.world.pipes[route_index];
    game.player.position = {
        static_cast<int>(route.column * tile_size) - 6,
        static_cast<int>(route.row * tile_size),
    };
    stop_player(game.player);
    return try_begin_pipe_entry(game, {.held = {.down = true}, .pressed = {}});
}

bool try_begin_pipe_entry(GameState& game, const StepInput& input) {
    if (game.world.location != WorldLocation::overworld || !input.held.down)
        return false;

    const Vec2i probe{game.player.position.x + 6, game.player.position.y + 16};
    if (probe.x < 0 || probe.y < level_top ||
        terrain_at_pixel(game.world, probe) != TerrainRole::downward_pipe)
        return false;

    const std::size_t column = static_cast<std::size_t>(probe.x / tile_size);
    const std::size_t row = static_cast<std::size_t>((probe.y - level_top) / tile_size);
    const PipeRoute* route = pipe_at(game.world, column, row);
    if (route == nullptr)
        return false;

    game.pipe.route = *route;
    game.pipe.transition = PipeTransition::entering;
    game.pipe.target = game.player.position.y + player_sprite_extent;
    game.pipe.entry_camera_x = static_cast<int>(game.camera.stream_x);
    game.pipe.entry_scroll_x = static_cast<std::uint8_t>(game.camera.stream_x);
    game.pipe.redraw_ticks = 0;
    game.pipe.music_pending = game.player.invulnerability == 0;
    game.pipe.restored_overworld = false;
    game.player.position.x = static_cast<int>(column * tile_size);
    stop_player(game.player);
    return true;
}

bool try_begin_room_exit(GameState& game, const StepInput& input) {
    if (game.world.location != WorldLocation::auxiliary_room || !game.pipe.route ||
        (!input.held.left && !input.held.right)) {
        return false;
    }

    const int direction = input.held.right ? 1 : -1;
    const int probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
    if (terrain_at_pixel(game.world, {probe_x, game.player.position.y + 13}) !=
        TerrainRole::side_pipe)
        return false;

    game.pipe.transition = PipeTransition::leaving_room;
    game.pipe.target = game.player.position.x + side_pipe_travel;
    game.pipe.redraw_ticks = 0;
    const int anchor_y = game.player.position.y + player_foot_anchor;
    game.player.position.y = (anchor_y & ~(tile_size - 1)) + 6 - player_foot_anchor;
    return true;
}

void step_pipe_transition(GameState& game, const StepInput& input) {
    switch (game.pipe.transition) {
    case PipeTransition::none: return;
    case PipeTransition::entering:
        if (game.pipe.music_pending) {
            game.pipe.music_pending = false;
            game.events.items.push_back(music_request({}, music_cues::auxiliary_room));
        }
        if (game.player.position.y != game.pipe.target) {
            ++game.player.position.y;
            return;
        }
        game.pipe.transition = PipeTransition::loading_room;
        game.pipe.redraw_ticks = 0;
        return;
    case PipeTransition::loading_room:
        if (game.pipe.redraw_ticks == 0) {
            game.player.position.x = room_redraw_screen_anchor - player_sprite_extent;
            game.player.movement_phase = 0;
            game.camera.stream_x = 0.0F;
            game.camera.x = 0.0F;
            game.player.grounded = false;
            game.pipe.redraw_ticks = 1;
            return;
        }
        if (!game.pipe.route || !enter_room(game.world, game.pipe.route->room)) {
            game.pipe = {};
            return;
        }
        game.player.position = {room_entry_screen_anchor - player_sprite_extent,
                                room_entry_foot_y - player_foot_anchor};
        game.player.grounded = false;
        game.player.animation_counter = 0;
        game.player.movement_phase = 0;
        reset_item_state(game);
        center_camera_on_player(game.camera, game.rules, game.player.position,
                                world_width(game.world));
        if (game.rules.world == WorldPolicy::original_streaming)
            reset_entities(game.entities, game.rules.world, game.pipe.route->exit_camera_x);
        game.pipe.transition = PipeTransition::none;
        game.events.items.push_back({EventType::room_entered, {}, game.world.room});
        return;
    case PipeTransition::leaving_room:
        if (!game.pipe.route) {
            game.pipe = {};
            return;
        }
        if (game.pipe.redraw_ticks != 0) {
            if (game.pipe.redraw_ticks < 2) {
                ++game.pipe.redraw_ticks;
                return;
            }
            if (!leave_room(game.world)) {
                game.pipe = {};
                return;
            }
            game.camera.stream_x = static_cast<float>(game.pipe.route->exit_camera_x);
            game.pipe.restored_overworld = true;
            game.player.position = game.pipe.route->exit_player;
            center_camera_on_player(game.camera, game.rules, game.player.position,
                                    world_width(game.world));
            reset_item_state(game);
            game.pipe.target = game.pipe.route->exit_player.y - overworld_emergence_height;
            game.pipe.transition = PipeTransition::emerging;
            game.events.items.push_back({EventType::room_exited});
            return;
        }
        if ((game.tick & 1U) == 0)
            return;
        if (game.player.position.x <= game.pipe.target) {
            ++game.player.position.x;

            // Side collision keeps rediscovering the pipe while Mario crosses
            // it, extending the forced travel target until the opening ends.
            const int direction = input.held.right ? 1 : input.held.left ? -1 : 0;
            const int probe_x = game.player.position.x + (direction < 0 ? 2 : 14);
            if (direction != 0 &&
                terrain_at_pixel(game.world, {probe_x, game.player.position.y + 13}) ==
                    TerrainRole::side_pipe) {
                game.pipe.target = game.player.position.x + direction * side_pipe_travel;
                return;
            }
            PlayerContacts contacts;
            move_player_horizontal(game.player, game.world, input, game.rules.enhancements,
                                   contacts);
            return;
        }
        game.player.position.x = room_redraw_screen_anchor - player_sprite_extent;
        game.player.position.y = game.pipe.route->exit_player.y - 2;
        game.player.grounded = false;
        game.player.visible = true;
        game.player.coyote_ticks = 0;
        game.player.momentum = 0;
        game.player.direction = DirectionState::none;
        game.player.movement = MovementMode::stopped;
        game.player.movement_phase = 0;
        game.world.room = 0;
        game.pipe.redraw_ticks = 1;
        return;
    case PipeTransition::emerging:
        if ((game.tick & 1U) == 0)
            return;
        if (game.player.position.y != game.pipe.target) {
            --game.player.position.y;
            PlayerContacts contacts;
            move_player_horizontal(game.player, game.world, input, game.rules.enhancements,
                                   contacts);
            return;
        }
        game.pipe.transition = PipeTransition::none;
        return;
    }
}

} // namespace sml
