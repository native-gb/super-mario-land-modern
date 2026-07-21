#include "game/powerups.hpp"

#include "game/actors.hpp"
#include "game/player.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <array>

namespace sml {
namespace {

constexpr std::uint8_t mushroom_content = 0x28;
constexpr std::uint8_t mushroom_actor = 0x29;
constexpr std::uint8_t heart_content = 0x2A;
constexpr std::uint8_t heart_actor = 0x2B;
constexpr std::uint8_t star_content = 0x2C;
constexpr std::uint8_t flower_growing_actor = 0x2D;
constexpr std::uint8_t flower_actor = 0x2E;
constexpr std::uint8_t star_actor = 0x34;
constexpr std::uint16_t invincibility_song_ticks = 957;

constexpr std::array<int, 24> mushroom_emergence_y{{
    -1, -1, -1, -1, -1, -1, 0, -1, 0, -1, 0, 0, 0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1,
}};

bool item_solid_at(const GameState& game, int x, int y) {
    // Original actors can only probe the 27 columns currently represented by
    // the streamed tile map. Expanded mode owns the complete decoded world.
    if (game.rules.world == WorldPolicy::original_streaming &&
        game.world.location == WorldLocation::overworld) {
        const int loaded_column = static_cast<int>(game.camera.stream_x) / tile_size + 27;
        if (x >= loaded_column * tile_size)
            return false;
    }
    const std::uint8_t tile = tile_at_pixel(game.world, {x, y});
    return tile >= 0x5F && tile < 0xF0;
}

std::uint8_t next_emergence_script(std::uint8_t script) {
    return script == 15 ? 18 : static_cast<std::uint8_t>(script + 1U);
}

std::uint8_t emergence_speed(std::uint8_t script) {
    switch (script) {
    case 10:
    case 12:
    case 14:
    case 15:
    case 18:
    case 19:
    case 21:
    case 23: return 1;
    default: return 0x11;
    }
}

void advance_star_wait(GameState& game) {
    PowerUp& item = game.power_up;
    const std::uint8_t limit = static_cast<std::uint8_t>(item.subcounter & 0x0FU);
    const std::uint8_t phase = static_cast<std::uint8_t>(item.subcounter >> 4U);
    if (phase != limit) {
        item.subcounter = static_cast<std::uint8_t>(((phase + 1U) << 4U) | limit);
        return;
    }
    item.subcounter = limit;
    if (item.duration != 0)
        --item.duration;

    const int x_speed = static_cast<int>(item.speed & 0x0FU);
    const int y_speed = static_cast<int>(item.speed >> 4U);
    if (x_speed != 0) {
        const int direction = (item.orientation & 1U) != 0 ? 1 : -1;
        const int wall_x = direction > 0 ? item.world_x : item.world_x - 8;
        const bool wall = item_solid_at(game, wall_x, item.y - 16);
        const std::uint8_t response = static_cast<std::uint8_t>(item.flags & 0x0CU);
        if (!wall || response == 0) {
            item.world_x += direction * x_speed;
        } else if (response == 0x04) {
            item.orientation ^= 1U;
        } else if (response == 0x0C) {
            item.script = 0;
            item.duration = 0;
        }
    }
    item.y += (item.orientation & 2U) != 0 ? y_speed : -y_speed;
}

void tick_star(GameState& game) {
    PowerUp& item = game.power_up;
    if (item.actor == star_content) {
        if (item.age == 1) {
            item.speed = 0x40;
            item.script = 7;
            item.orientation = 1;
            item.sprite = 0x19;
            item.duration = 1;
            item.subcounter = 0x11;
            return;
        }
        if (item.age == 2 || item.age == 4) {
            item.y -= 4;
            item.duration = 0;
            item.subcounter = 1;
            return;
        }
        if (item.age == 3) {
            item.script = 8;
            item.duration = 1;
            item.subcounter = 0x11;
            return;
        }
        item.actor = star_actor;
        item.speed = 0x31;
        item.script = 7;
        item.orientation = 1;
        item.sprite = 0x19;
        item.flags = 0x0C;
        item.duration = 1;
        item.subcounter = 0x12;
        return;
    }

    if (item.duration != 0) {
        advance_star_wait(game);
        return;
    }

    // The item slot consumes the same immutable semantic actor commands as
    // ordinary entities. No packed cartridge program is duplicated in game
    // source merely because the original reserves a dedicated power-up slot.
    if (game.resources.actors.size() <= star_actor)
        return;
    const ActorResource& actor = game.resources.actors[star_actor];
    for (;;) {
        auto command = std::ranges::find(actor.commands, item.script, &ActorCommand::script_offset);
        if (command == actor.commands.end()) {
            item.script = 0;
            command = std::ranges::find(actor.commands, item.script, &ActorCommand::script_offset);
            if (command == actor.commands.end())
                return;
        }
        const auto next = std::next(command);
        item.script = next == actor.commands.end() ? 0 : next->script_offset;
        if (command->type == ActorCommandType::end) {
            item.script = 0;
            continue;
        }
        if (command->type == ActorCommandType::sprite) {
            item.sprite = command->value;
            continue;
        }
        if (command->type == ActorCommandType::fractional_timer) {
            item.subcounter = command->value;
            continue;
        }
        if (command->type == ActorCommandType::orientation) {
            const std::uint8_t argument = command->value;
            if ((argument & 0x20U) != 0) {
                item.orientation = static_cast<std::uint8_t>(
                    (item.orientation | 2U) & static_cast<std::uint8_t>(0xFDU | (argument & 2U)));
            }
            if ((argument & 0x10U) != 0) {
                item.orientation = static_cast<std::uint8_t>(
                    (item.orientation | 1U) & static_cast<std::uint8_t>(0xFEU | (argument & 1U)));
            }
            continue;
        }
        if (command->type == ActorCommandType::wait) {
            item.duration = command->value;
        } else if (command->type == ActorCommandType::speed) {
            item.speed = command->value;
            item.duration = 1;
        } else {
            continue;
        }
        advance_star_wait(game);
        return;
    }
}

void tick_flower(GameState& game) {
    PowerUp& item = game.power_up;
    if (item.actor == flower_actor) {
        if (item.duration != 0) {
            --item.duration;
            return;
        }
        if (item.script == 3) {
            item.script = 4;
            item.duration = 7;
        } else if (item.script == 4) {
            item.script = 7;
            item.sprite = 0x1B;
            item.duration = 7;
        } else {
            item.script = 3;
            item.sprite = 0x1A;
        }
        return;
    }
    if (item.age == 1) {
        item.speed = 0x10;
        item.script = 7;
        item.sprite = 0x1A;
        item.duration = 1;
        item.subcounter = 0x12;
        return;
    }
    if (item.age == 2) {
        item.subcounter = 0x22;
        return;
    }
    if (item.age <= 21) {
        const std::uint8_t phase = static_cast<std::uint8_t>((item.age - 3U) % 9U);
        if (phase == 0 || phase == 3 || phase == 6) {
            --item.y;
            if (item.duration != 0)
                --item.duration;
            item.subcounter = 2;
        } else if (phase == 1) {
            item.script = item.age < 13 ? 8 : 11;
            item.sprite = item.age < 13 ? 0x1A : 0x1B;
            item.duration = 3;
            item.subcounter = 0x12;
        } else if (phase == 2 || phase == 5 || phase == 8) {
            item.subcounter = 0x22;
        } else {
            item.subcounter = 0x12;
        }
        return;
    }
    item.actor = flower_actor;
    item.speed = 0;
    item.script = 3;
    item.sprite = 0x1A;
    item.duration = 0;
    item.subcounter = 0;
}

void tick_walking_item(GameState& game) {
    PowerUp& item = game.power_up;
    const int ground_x = item.world_x - 4;
    if (!item_solid_at(game, std::max(0, ground_x), item.y - 8)) {
        ++item.y;
        return;
    }
    item.y &= ~7;
    if (item.duration == 0) {
        if (item.script == 5) {
            item.duration = 0x0F;
            item.script = 6;
        } else {
            item.duration = 1;
            item.script = 5;
        }
    }
    const std::uint8_t target = static_cast<std::uint8_t>(item.subcounter & 0x0FU);
    std::uint8_t phase = static_cast<std::uint8_t>(item.subcounter >> 4U);
    if (phase != target) {
        ++phase;
        item.subcounter = static_cast<std::uint8_t>(target | (phase << 4U));
        return;
    }
    item.subcounter = target;
    --item.duration;
    const int direction = (item.orientation & 1U) != 0 ? 1 : -1;
    const int wall_x = direction > 0 ? item.world_x : item.world_x - 8;
    if (wall_x >= 0 && item_solid_at(game, wall_x, item.y - 16))
        item.orientation ^= 1U;
    else
        item.world_x += direction;
}

void tick_emerging_item(GameState& game) {
    PowerUp& item = game.power_up;
    const bool heart = item.actor == heart_content;
    if (item.age == 1) {
        item.speed = 0x70;
        item.script = 7;
        item.orientation = 1;
        item.sprite = heart ? 0x17 : 0x16;
        item.duration = 1;
        item.subcounter = 0x11;
        return;
    }
    if (item.age == 2) {
        item.y -= 7;
        item.duration = 0;
        item.subcounter = 1;
        return;
    }
    if (item.age == 3) {
        item.speed = 0x11;
        item.script = 8;
        item.duration = 1;
        item.subcounter = 0x11;
        return;
    }
    if ((item.age & 1U) == 0) {
        const std::size_t movement = (item.age - 4U) / 2U;
        ++item.world_x;
        item.y += mushroom_emergence_y.at(movement);
        item.subcounter = 1;
        if (item.duration != 0)
            --item.duration;
        return;
    }
    if (item.duration != 0) {
        item.subcounter = 0x11;
        return;
    }
    if (item.script == 25) {
        item.actor = heart ? heart_actor : mushroom_actor;
        item.speed = 1;
        ++item.y;
        item.script = 5;
        item.flags = 6;
        item.duration = 1;
        item.subcounter = 1;
        return;
    }
    item.script = next_emergence_script(item.script);
    item.speed = emergence_speed(item.script);
    item.duration = item.script == 9 || item.script == 25 ? 5 : 1;
    item.subcounter = 0x11;
    if (item.script == 18)
        item.orientation = 3;
}

void tick_power_up(GameState& game) {
    PowerUp& item = game.power_up;
    if (!item.active)
        return;
    ++item.age;
    if (item.actor == star_content || item.actor == star_actor) {
        tick_star(game);
    } else if (item.actor == flower_growing_actor || item.actor == flower_actor) {
        tick_flower(game);
    } else if (item.actor == mushroom_actor || item.actor == heart_actor) {
        tick_walking_item(game);
    } else {
        tick_emerging_item(game);
    }
}

bool overlaps_player(const GameState& game) {
    const PowerUp& item = game.power_up;
    const int player_x = game.player.position.x + 16;
    const int player_y = game.player.position.y + 22;
    const int player_top =
        player_y - (game.player.form != PlayerForm::small && !game.player.crouched ? 2 : 0);
    const int player_bottom = player_y + 6;
    const int player_left = player_x - 3;
    const int player_right = player_x + 2;
    return player_right >= item.world_x && player_left < item.world_x + 8 &&
           player_bottom >= item.y && player_top < item.y + 8;
}

void collect_power_up(GameState& game) {
    PowerUp& item = game.power_up;
    if (!item.active ||
        (item.actor != mushroom_actor && item.actor != heart_actor && item.actor != flower_actor &&
         item.actor != star_actor) ||
        !overlaps_player(game)) {
        return;
    }
    const std::uint8_t actor = item.actor;
    item.active = false;
    item.actor = 0xFF;
    game.events.items.push_back({EventType::power_up_collected, {}, actor});
    if (actor == heart_actor) {
        game.pending_life_award = 1;
        return;
    }
    if (actor == star_actor) {
        game.player.invulnerability = 0xF8;
        game.player.invincibility_song_ticks = invincibility_song_ticks;
        game.player.invincibility_song_active = true;
        add_score(game, 1'000);
        spawn_score_floaty(game, 0x10, {game.player.position.x + 4, game.player.position.y - 10});
        game.events.items.push_back({EventType::invincibility_started});
        return;
    }
    if (actor == flower_actor && game.player.form != PlayerForm::small) {
        game.player.form = PlayerForm::fire;
    } else if (game.player.form == PlayerForm::small) {
        game.player.power_transition = PowerTransition::growing;
        game.player.power_transition_ticks = 0x50;
    }
    add_score(game, 1'000);
    spawn_score_floaty(game, 0x10, {game.player.position.x + 4, game.player.position.y - 10});
}

void tick_player_power_transition(GameState& game) {
    Player& player = game.player;
    if (player.power_transition == PowerTransition::growing) {
        player.visible = true;
        if (player.power_transition_ticks == 0) {
            player.form = PlayerForm::super;
            player.power_transition = PowerTransition::none;
            player.animation = static_cast<std::uint8_t>(player.animation | 0x10U);
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.animation ^= 0x10U;
        }
    } else if (player.power_transition == PowerTransition::shrinking) {
        if (player.power_transition_ticks == 0) {
            player.form = PlayerForm::small;
            player.power_transition = PowerTransition::hurt;
            player.power_transition_ticks = 0x40;
            player.crouched = false;
            player.animation = 0;
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.animation ^= 0x10U;
        }
    } else if (player.power_transition == PowerTransition::hurt) {
        if (player.power_transition_ticks == 0) {
            player.power_transition = PowerTransition::none;
            player.visible = true;
        } else if ((player.power_transition_ticks & 3U) == 0) {
            player.visible = !player.visible;
        }
    }
}

void tick_player_invincibility(GameState& game) {
    Player& player = game.player;

    // The non-looping star song can end before the fallback counter. Model its
    // measured semantic lifetime here so headless outcomes do not depend on
    // host audio cadence or whether an output device exists.
    if (player.invincibility_song_active && player.invincibility_song_ticks != 0)
        --player.invincibility_song_ticks;

    // Bank 0 gates the star counter and song-completion observation at one
    // update per four game steps. The renderer consumes `visible`, so the
    // original flashing cadence remains simulation-owned.
    if (player.invulnerability == 0 || (game.frame_cadence & 3U) != 1U)
        return;
    if (player.invulnerability == 1 ||
        (player.invincibility_song_active && player.invincibility_song_ticks == 0)) {
        player.invulnerability = 0;
        player.invincibility_song_ticks = 0;
        player.invincibility_song_active = false;
        player.visible = true;
        game.events.items.push_back({EventType::invincibility_ended});
        return;
    }
    --player.invulnerability;
    player.visible = !player.visible;
}

void retire_original_power_up(GameState& game) {
    if (!game.power_up.active || game.rules.world != WorldPolicy::original_streaming)
        return;
    const int screen_x = game.power_up.world_x - static_cast<int>(game.camera.stream_x);
    if (screen_x < 0 || screen_x >= 0xE0 || game.power_up.y < 0 || game.power_up.y >= 0xC0) {
        game.power_up.active = false;
        game.power_up.actor = 0xFF;
    }
}

} // namespace

void spawn_power_up(GameState& game, const BlockState& block) {
    const std::uint8_t content = block.authored.content;
    if (content != mushroom_content && content != heart_content && content != star_content) {
        return;
    }
    const std::uint8_t actor = content == mushroom_content && game.player.form != PlayerForm::small
                                   ? flower_growing_actor
                                   : content;
    if (game.rules.world == WorldPolicy::original_streaming &&
        !game.rules.enhancements.independent_block_actors) {
        // The cartridge's tenth actor record is shared by ordinary block
        // contents and the 07/13/14 lift sequence.
        for (std::size_t index = game.entities.authored_count;
             index < game.entities.entities.size(); ++index) {
            Entity& entity = game.entities.entities[index];
            if (!entity.parent &&
                (entity.actor == 0x07 || entity.actor == 0x13 || entity.actor == 0x14)) {
                entity.lifecycle = EntityLifecycle::completed;
                entity.visible = false;
            }
        }
    }
    const std::uint8_t previous_speed = game.power_up.speed;
    const std::uint8_t previous_orientation = game.power_up.orientation;
    const std::uint8_t previous_sprite = game.power_up.sprite;
    game.power_up = {
        .active = true,
        .content = content,
        .actor = actor,
        .speed = previous_speed,
        .orientation = previous_orientation,
        .sprite = previous_sprite,
        .flags = static_cast<std::uint8_t>(actor == mushroom_content ? 0x24 : 0),
        .world_x = static_cast<int>(block.authored.column * tile_size) + 8,
        .y = level_top + static_cast<int>(block.authored.row * tile_size) + 15,
    };
}

void step_power_up_counter(GameState& game) {
    if (game.player.power_transition_ticks != 0)
        --game.player.power_transition_ticks;
}

void collect_player_power_up(GameState& game) {
    collect_power_up(game);
}

void step_power_up_actor(GameState& game) {
    tick_power_up(game);
    retire_original_power_up(game);
}

void step_player_power_transition(GameState& game) {
    tick_player_power_transition(game);
}

void step_player_invincibility(GameState& game) {
    tick_player_invincibility(game);
}

void step_power_up_after_actors(GameState& game) {
    step_power_up_actor(game);
    step_player_power_transition(game);
    step_player_invincibility(game);
}

} // namespace sml
