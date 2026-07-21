#include "tools/presentation_capture.hpp"

#include "content/game_resources.hpp"
#include "game/actors.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace sml::capture {
namespace {

constexpr std::array<std::string_view, 30> ending_names{{
    "None",
    "Boss load",
    "Boss gate wait",
    "Boss gate opening",
    "Boss gate open",
    "Walk off",
    "Prepare fake Daisy",
    "Scroll to fake Daisy",
    "Approach fake Daisy",
    "Fake Daisy message",
    "Fake Daisy morph",
    "Monster leaves",
    "Tatanga dying",
    "Tatanga walk off",
    "Hangar setup",
    "Daisy greeting",
    "Daisy approach",
    "Kiss",
    "Quest message",
    "Walk to plane",
    "Prepare takeoff",
    "Takeoff",
    "Hangar flight",
    "Hangar exit",
    "Credits prepare",
    "Credits enter",
    "Credits hold",
    "Credits exit",
    "Plane leaves",
    "The End",
}};

void replace_spaces(char* text) {
    for (; *text != '\0'; ++text) {
        if (*text == ' ')
            *text = '-';
    }
}

unsigned native_stage_number(EndingStage stage) {
    return static_cast<unsigned>(stage) + 27U;
}

std::string_view ending_name(EndingStage stage) {
    return ending_names[static_cast<std::size_t>(stage)];
}

void prepare_completion(GameState& game, std::uint8_t screen_x, std::uint8_t y,
                        std::uint16_t time) {
    const int maximum_camera = std::max(world_width(game.world) - original_view_width, 0);
    game.camera.stream_x = static_cast<float>(maximum_camera);
    game.camera.x = game.camera.stream_x;
    game.player.position = {maximum_camera + static_cast<int>(screen_x) - 16,
                            static_cast<int>(y) - 22};
    game.player.jump = JumpPhase::none;
    game.player.jump_curve = 0;
    game.player.jump_restore = 0;
    game.player.grounded = true;
    game.player.coyote_ticks = 0;
    game.player.smooth_fall = false;
    game.player.facing_left = false;
    game.player.momentum = 6;
    game.player.direction = DirectionState::right;
    game.player.movement = MovementMode::running;
    game.player.movement_phase = 0;
    game.player.animation_counter = 0;
    game.session.time = time;
    game.session.timer_divider = 40;
    game.session.timer_start_delay = 0;
    begin_level_completion(game);
}

bool capture_stage(const std::filesystem::path& directory, const char* prefix, EndingStage stage,
                   unsigned age, const GameState& game, const content::Catalog& catalog,
                   std::string& error) {
    char name[96]{};
    const std::string_view stage_name = ending_name(stage);
    (void)std::snprintf(name, sizeof(name), "%s-%02u-%.*s-age-%02u", prefix,
                        native_stage_number(stage), static_cast<int>(stage_name.size()),
                        stage_name.data(), age);
    replace_spaces(name);
    return write_capture(directory, name, game, catalog, error);
}

bool capture_fake_daisy(const content::Catalog& catalog, const std::filesystem::path& directory,
                        std::string& error) {
    GameState game;
    start_game(game, content::make_game_resources(catalog), enhanced_rules());
    if (!start_level(game, 2)) {
        error = "could not prepare Fake Daisy ending";
        return false;
    }
    prepare_completion(game, 0xA0, 0x86, 0);

    EndingStage previous = EndingStage::none;
    unsigned stage_age = 0;
    for (int tick = 0; tick < 4'000 && game.completion.stage != CompletionStage::bonus; ++tick) {
        step_game(game);
        if (game.ending.stage != previous) {
            previous = game.ending.stage;
            stage_age = 0;
        } else {
            ++stage_age;
        }
        if (previous == EndingStage::none || (stage_age != 0 && stage_age != 30))
            continue;
        if (!capture_stage(directory, "fake-daisy", previous, stage_age, game, catalog, error))
            return false;
    }
    if (game.completion.stage == CompletionStage::bonus)
        return true;
    error = "Fake Daisy ending did not reach the bonus game";
    return false;
}

GameResources final_resources(const content::Catalog& catalog) {
    GameResources resources = content::make_game_resources(catalog);
    LevelResource level;
    level.index = 11;
    level.world = 4;
    level.columns.resize(200);
    for (AuthoredColumn& column : level.columns)
        column.tiles.fill(0x2C);
    resources.levels = {std::move(level)};

    ActorResource& tatanga = resources.actors[actor_index(ActorKind::tatanga)];
    tatanga.kind = ActorKind::tatanga;
    tatanga.bounds = {.width = 16, .height = 32, .movement_height = 32, .aim_offset = 8};
    tatanga.hit_points = 0;
    tatanga.reward = ScoreKind::points_100;
    tatanga.hit_responses = {};
    tatanga.hit_responses[static_cast<std::size_t>(ActorHit::vehicle_or_star)] = {
        .kind = HitResponseKind::transform,
        .actor = ActorKind::defeated_boss,
    };
    tatanga.preview_frame = {actor_id(ActorKind::tatanga)};
    tatanga.commands = {};
    ActorCommand wait;
    wait.type = ActorCommandType::wait;
    wait.wait_ticks = 0xFF;
    tatanga.commands.push_back(wait);

    ActorResource& defeated = resources.actors[actor_index(ActorKind::defeated_boss)];
    defeated.kind = ActorKind::defeated_boss;
    defeated.bounds = {.width = 16, .height = 32, .movement_height = 32, .aim_offset = 8};
    defeated.reward = ScoreKind::points_100;
    defeated.preview_frame = {actor_id(ActorKind::defeated_boss)};
    defeated.commands = {wait};
    return resources;
}

bool capture_final_ending(const content::Catalog& catalog, const std::filesystem::path& directory,
                          std::string& error) {
    GameState game;
    start_game(game, final_resources(catalog), enhanced_rules());
    step_game(game);
    game.session.wins = 2;
    game.title.selected_level = 11;
    step_game(game, {.held = {.start = true}, .pressed = {.start = true}});
    game.session.wins = 0;
    step_game(game);

    Entity boss;
    boss.id = {0x8000'0060U};
    boss.actor = ActorKind::tatanga;
    boss.authored_actor = ActorKind::tatanga;
    boss.authored_position = {44, 140};
    boss.position = boss.authored_position;
    initialize_entity(boss, game.resources.actors);
    boss.lifecycle = EntityLifecycle::active;
    boss.visible = true;
    game.entities.entities.push_back(boss);

    step_game(game, {.held = {.jump = true}, .pressed = {.jump = true}});
    step_game(game, {.held = {.jump = true}, .pressed = {}});
    step_game(game);
    step_game(game);

    EndingStage previous = EndingStage::none;
    unsigned stage_age = 0;
    for (int tick = 0; tick < 12'000 && game.ending.stage != EndingStage::the_end; ++tick) {
        step_game(game);
        if (game.ending.stage != previous) {
            previous = game.ending.stage;
            stage_age = 0;
        } else {
            ++stage_age;
        }
        if (previous == EndingStage::none || (stage_age != 0 && stage_age != 30))
            continue;
        if (!capture_stage(directory, "final", previous, stage_age, game, catalog, error))
            return false;
    }
    if (game.ending.stage != EndingStage::the_end) {
        error = "final ending did not reach THE END";
        return false;
    }

    for (int tick = 0; tick < 1'000; ++tick)
        step_game(game);
    if (!write_capture(directory, "final-the-end", game, catalog, error))
        return false;

    step_game(game, {.held = {.start = true}, .pressed = {.start = true}});
    for (int tick = 0; tick < 6'000 && game.phase != GamePhase::title; ++tick)
        step_game(game);
    if (game.phase != GamePhase::title) {
        error = "final ending did not return to title";
        return false;
    }
    for (int tick = 0; tick < 5; ++tick)
        step_game(game);
    return write_capture(directory, "final-post-completion-title", game, catalog, error);
}

} // namespace

bool capture_ending(const content::Catalog& catalog, const std::filesystem::path& directory,
                    std::string& error) {
    return capture_fake_daisy(catalog, directory, error) &&
           capture_final_ending(catalog, directory, error);
}

} // namespace sml::capture
