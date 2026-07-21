#include "video/frame_internal.hpp"

#include <array>

namespace sml::video {
namespace actor_render {

std::size_t power_up_sprite(PowerUpFrame frame) {
    switch (frame) {
    case PowerUpFrame::none: return 0;
    case PowerUpFrame::mushroom: return 0x16;
    case PowerUpFrame::heart: return 0x17;
    case PowerUpFrame::star: return 0x19;
    case PowerUpFrame::flower_one: return 0x1A;
    case PowerUpFrame::flower_two: return 0x1B;
    }
    return 0;
}

void draw_metasprite(RenderFrame& frame, const content::Metasprite& sprite, MotionPoint position,
                     EntityId entity = {}, bool force_behind_terrain = false) {
    for (const content::SpritePart& part : sprite.parts) {
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = part.tile,
            .x = position.x + static_cast<float>(part.x),
            .y = position.y + static_cast<float>(part.y),
            .flip_x = part.flip_x,
            .flip_y = part.flip_y,
            .behind_background = part.behind_background,
            .behind_terrain = force_behind_terrain,
            .entity = entity,
        });
    }
}

std::uint8_t player_sprite(const GameState& game) {
    if (game.vehicle.mode == VehicleMode::marine_pop)
        return 0x0A;
    if (game.vehicle.mode == VehicleMode::sky_pop)
        return 0x0C;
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

bool terrain_embedded_actor(ActorKind actor) {
    // Pipe plants, fists, stationary shooters, and pipe cannons need the same
    // background-priority mask as Mario's pipe travel. Only their overlap with
    // nonzero terrain pixels is hidden; the metasprite above the mouth remains.
    switch (actor) {
    case ActorKind::pakkun_flower:
    case ActorKind::genkotsu:
    case ActorKind::gao_or_nyololin:
    case ActorKind::pipe_cannon:
    case ActorKind::reverse_pakkun_flower: return true;
    default: return false;
    }
}

bool foreground_hostile(ActorKind actor) {
    // Detached hostile rounds read clearly over Mario/vehicles. Composite
    // actor children remain with the ordinary entity ordering.
    switch (actor) {
    case ActorKind::fire_breath:
    case ActorKind::gunion_fireball:
    case ActorKind::fireball:
    case ActorKind::torion:
    case ActorKind::arrow:
    case ActorKind::gira:
    case ActorKind::pompon_spore: return true;
    default: return false;
    }
}

void draw_score_floaties(RenderFrame& frame, const GameState& game, const MotionView& motion,
                         float view_x, float view_y) {
    for (std::size_t slot = 0; slot < game.combat.score_floaties.size(); ++slot) {
        const ScoreFloaty& floaty = game.combat.score_floaties[slot];
        if (!floaty.active)
            continue;
        std::uint8_t left{};
        std::uint8_t right{};
        switch (floaty.score) {
        case ScoreKind::points_100:
            left = 0x59;
            right = 0x58;
            break;
        case ScoreKind::points_200:
            left = 0x5A;
            right = 0x58;
            break;
        case ScoreKind::points_400:
            left = 0x5B;
            right = 0x58;
            break;
        case ScoreKind::points_500:
            left = 0x5C;
            right = 0x58;
            break;
        case ScoreKind::points_800:
            left = 0x5D;
            right = 0x58;
            break;
        case ScoreKind::points_1000:
            left = 0x59;
            right = 0x57;
            break;
        case ScoreKind::points_2000:
            left = 0x5A;
            right = 0x57;
            break;
        case ScoreKind::points_4000:
            left = 0x5B;
            right = 0x57;
            break;
        case ScoreKind::points_5000:
            left = 0x5C;
            right = 0x57;
            break;
        case ScoreKind::points_8000:
            left = 0x5D;
            right = 0x57;
            break;
        case ScoreKind::coin: {
            constexpr std::array<std::uint8_t, 4> coin{{0xF7, 0xF8, 0xF7, 0xF6}};
            left = coin[floaty.movement_phase & 3U];
            right = 0xFE;
            break;
        }
        case ScoreKind::none: continue;
        }
        const MotionPoint position = score_floaty_position(motion, slot);
        for (int half = 0; half < 2; ++half) {
            frame.tiles.push_back({
                .bank = TileBank::world_sprite,
                .layer = DrawLayer::sprite,
                .tile = half == 0 ? left : right,
                .x = position.x - view_x + static_cast<float>(half * tile_size),
                .y = position.y - view_y,
                .entity = {},
            });
        }
    }
}

void draw_block_fragments(RenderFrame& frame, const GameState& game, const MotionView& motion,
                          float view_x, float view_y) {
    for (std::size_t slot = 0; slot < game.item_effects.block_fragments.size(); ++slot) {
        const BlockFragment& fragment = game.item_effects.block_fragments[slot];
        if (!fragment.active)
            continue;
        const MotionPoint position = block_fragment_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = 0x0F,
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .flip_x = fragment.moving_left,
            .entity = {},
        });
    }
}

void draw_death_player(RenderFrame& frame, const GameState& game, float view_x, float view_y) {
    if (game.death.stage != DeathStage::falling && game.death.stage != DeathStage::restart_delay) {
        return;
    }
    const float left = static_cast<float>(game.player.position.x) - view_x;
    const float top = static_cast<float>(game.death.sprite_y - 24) - view_y;
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 2; ++column) {
            frame.tiles.push_back({
                .bank = TileBank::world_sprite,
                .layer = DrawLayer::sprite,
                .tile = static_cast<std::uint8_t>(row == 0 ? 0x0F : 0x1F),
                .x = left + static_cast<float>(column * tile_size),
                .y = top + static_cast<float>(row * tile_size),
                .flip_x = column != 0,
                .entity = {},
            });
        }
    }
}

void draw_entities(RenderFrame& frame, const GameState& game, const content::Catalog& catalog,
                   const MotionView& motion) {
    const float view_x = camera_x(motion);
    const float view_y = camera_y(motion);
    const auto draw_actor_group = [&](bool foreground) {
        for (auto iterator = game.entities.entities.rbegin();
             iterator != game.entities.entities.rend(); ++iterator) {
            const Entity& entity = *iterator;
            const bool terminal = entity.lifecycle == EntityLifecycle::defeated ||
                                  entity.lifecycle == EntityLifecycle::consumed ||
                                  entity.lifecycle == EntityLifecycle::completed;
            if (foreground_hostile(entity.actor) != foreground || !entity.visible || terminal ||
                entity.frame.index >= catalog.graphics.enemy_sprites.size()) {
                continue;
            }
            const content::DirectedMetasprite& directed =
                catalog.graphics.enemy_sprites[entity.frame.index];
            const MotionPoint position = entity_position(motion, entity);
            draw_metasprite(frame, entity.facing_right ? directed.right : directed.left,
                            {position.x - view_x, position.y - view_y}, entity.id,
                            terrain_embedded_actor(entity.actor));
        }
    };
    draw_actor_group(false);

    draw_score_floaties(frame, game, motion, view_x, view_y);

    const PowerUp& item = game.power_up;
    const std::size_t item_frame = power_up_sprite(item.frame);
    if (item.active && item_frame < catalog.graphics.enemy_sprites.size()) {
        const content::DirectedMetasprite& directed = catalog.graphics.enemy_sprites[item_frame];
        const MotionPoint position = power_up_position(motion);
        draw_metasprite(frame, item.moving_right ? directed.right : directed.left,
                        {position.x - view_x - 8.0F, position.y - view_y - 16.0F});
    }
    for (std::size_t slot = 0; slot < game.projectiles.superballs.size(); ++slot) {
        const Superball& ball = game.projectiles.superballs[slot];
        if (!ball.active)
            continue;
        const MotionPoint position = superball_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile = 0x60,
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .entity = {},
        });
    }
    for (std::size_t slot = 0; slot < game.vehicle.projectiles.size(); ++slot) {
        const VehicleProjectile& shot = game.vehicle.projectiles[slot];
        if (!shot.active)
            continue;
        const MotionPoint position = vehicle_shot_position(motion, slot);
        frame.tiles.push_back({
            .bank = TileBank::world_sprite,
            .layer = DrawLayer::sprite,
            .tile =
                static_cast<std::uint8_t>(game.vehicle.mode == VehicleMode::sky_pop ? 0x6E : 0x7A),
            .x = position.x - view_x - 8.0F,
            .y = position.y - view_y - 16.0F,
            .entity = {},
        });
    }

    draw_block_fragments(frame, game, motion, view_x, view_y);
    if (game.phase == GamePhase::player_dying) {
        draw_death_player(frame, game, view_x, view_y);
        draw_actor_group(true);
        return;
    }
    if (game.completion.stage == CompletionStage::ending)
        return;

    const std::uint8_t sprite = player_sprite(game);
    if (game.player.visible && sprite < catalog.graphics.player_sprites.size()) {
        const content::DirectedMetasprite& directed = catalog.graphics.player_sprites[sprite];
        const MotionPoint position = player_position(motion);
        draw_metasprite(frame, game.player.facing_left ? directed.left : directed.right,
                        {position.x - view_x, position.y - view_y}, {},
                        game.pipe.transition != PipeTransition::none);
    }
    draw_actor_group(true);
}

} // namespace actor_render

void draw_entities(RenderFrame& frame, const GameState& game, const content::Catalog& catalog,
                   const MotionView& motion) {
    actor_render::draw_entities(frame, game, catalog, motion);
}

} // namespace sml::video
