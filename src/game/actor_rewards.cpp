#include "game/actors_internal.hpp"

#include "game/state.hpp"

namespace sml::actor_detail {
namespace {

constexpr std::uint8_t stomp_chain_ticks = 50;

ScoreKind next_chain_score(ScoreKind score) {
    switch (score) {
    case ScoreKind::points_100: return ScoreKind::points_200;
    case ScoreKind::points_200: return ScoreKind::points_400;
    case ScoreKind::points_400: return ScoreKind::points_800;
    case ScoreKind::points_800: return ScoreKind::points_1000;
    case ScoreKind::points_1000: return ScoreKind::points_2000;
    case ScoreKind::points_2000: return ScoreKind::points_4000;
    case ScoreKind::points_4000: return ScoreKind::points_8000;
    default: return ScoreKind::none;
    }
}

} // namespace

std::uint32_t score_value(ScoreKind score) {
    switch (score) {
    case ScoreKind::points_100: return 100;
    case ScoreKind::points_200: return 200;
    case ScoreKind::points_400: return 400;
    case ScoreKind::points_500: return 500;
    case ScoreKind::points_800: return 800;
    case ScoreKind::points_1000: return 1'000;
    case ScoreKind::points_2000: return 2'000;
    case ScoreKind::points_4000: return 4'000;
    case ScoreKind::points_5000: return 5'000;
    case ScoreKind::points_8000: return 8'000;
    case ScoreKind::none:
    case ScoreKind::coin: return 0;
    }
    return 0;
}

void award_defeat(GameState& game, Entity& entity, ScoreKind score) {
    prepare_defeat_animation(entity);
    if (game.combat.stomp_chain_timer == 0)
        game.combat.stomp_chain = 0;
    else if (game.combat.stomp_chain < 3)
        ++game.combat.stomp_chain;
    if (score != ScoreKind::points_5000) {
        for (std::uint8_t chain = 0; chain < game.combat.stomp_chain; ++chain)
            score = next_chain_score(score);
    }

    add_score(game, score_value(score));
    if (score != ScoreKind::none)
        spawn_score_floaty(game, score, {game.player.position.x + 4, game.player.position.y - 10});
    game.combat.stomp_chain_timer = stomp_chain_ticks;
    game.events.items.push_back(score_event(EventType::actor_defeated, entity.id, score));
}

void step_floaties(GameState& game) {
    if (game.combat.stomp_chain_timer != 0)
        --game.combat.stomp_chain_timer;
    for (ScoreFloaty& floaty : game.combat.score_floaties) {
        if (!floaty.active)
            continue;
        const std::uint8_t mask = floaty.score == ScoreKind::coin ? 3 : 1;
        floaty.movement_phase = static_cast<std::uint8_t>((floaty.movement_phase + 1U) & mask);
        if (floaty.score == ScoreKind::coin || floaty.movement_phase == 0) {
            --floaty.position.y;
            --floaty.ttl;
            if (floaty.ttl == 0)
                floaty.active = false;
        }
    }
}

} // namespace sml::actor_detail

namespace sml {

void spawn_score_floaty(GameState& game, ScoreKind score, Vec2i position) {
    constexpr std::uint8_t score_floaty_ticks = 32;
    ScoreFloaty& floaty = game.combat.score_floaties[game.combat.next_score_floaty];
    const bool world_space = actor_detail::world_rules(game).persistent_entities;
    floaty = {
        .active = true,
        .score = score,
        .ttl = score_floaty_ticks,
        .movement_phase = 0,
        .position = {world_space ? position.x : position.x - static_cast<int>(game.camera.stream_x),
                     position.y},
        .world_space = world_space,
    };
    game.combat.next_score_floaty =
        (game.combat.next_score_floaty + 1U) % game.combat.score_floaties.size();
}

void step_score_floaties(GameState& game) {
    actor_detail::step_floaties(game);
}

void apply_pending_actor_award(GameState& game) {
    if (game.combat.pending_points == 0)
        return;
    add_score(game, game.combat.pending_points);
    if (game.combat.pending_score != ScoreKind::none)
        spawn_score_floaty(game, game.combat.pending_score, game.combat.pending_score_position);
    game.combat.pending_points = 0;
    game.combat.pending_score = ScoreKind::none;
}

} // namespace sml
