#include "tools/presentation_capture_flow_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

namespace sml::capture::flow_detail {
namespace {

const char* completion_name(CompletionStage stage) {
    switch (stage) {
    case CompletionStage::none: return "None";
    case CompletionStage::gate: return "Gate";
    case CompletionStage::score_countdown: return "Score countdown";
    case CompletionStage::delay: return "Completion delay";
    case CompletionStage::next_level: return "Next level";
    case CompletionStage::bonus: return "Bonus";
    case CompletionStage::ending: return "Ending";
    }
    return "Unknown";
}

const char* bonus_name(BonusStage stage) {
    switch (stage) {
    case BonusStage::none: return "none";
    case BonusStage::setup: return "setup";
    case BonusStage::draw: return "draw";
    case BonusStage::player_setup: return "player-setup";
    case BonusStage::waiting: return "waiting";
    case BonusStage::ladder: return "ladder";
    case BonusStage::walking: return "walking";
    case BonusStage::descending: return "descending";
    case BonusStage::ascending: return "ascending";
    case BonusStage::award: return "award";
    case BonusStage::exit: return "exit";
    }
    return "unknown";
}

const char* death_name(DeathStage stage) {
    switch (stage) {
    case DeathStage::none: return "None";
    case DeathStage::pre_death: return "Pre-death";
    case DeathStage::falling: return "Falling";
    case DeathStage::time_up: return "Time up";
    case DeathStage::restart_delay: return "Restart delay";
    }
    return "Unknown";
}

unsigned native_death_stage(DeathStage stage) {
    if (stage == DeathStage::restart_delay)
        return 3;
    if (stage == DeathStage::time_up)
        return 4;
    return static_cast<unsigned>(stage);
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

} // namespace

bool capture_completion(const content::Catalog& catalog, const GameResources& resources,
                        const std::filesystem::path& directory, std::string& error) {
    GameState game;
    if (!start_capture_level(game, resources, error))
        return false;
    prepare_completion(game, 0xA0, 0x86, 8);

    CompletionStage previous = CompletionStage::none;
    for (int tick = 0; tick < 600; ++tick) {
        if (game.completion.stage != previous) {
            previous = game.completion.stage;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-completion-%02u-%s",
                                static_cast<unsigned>(previous), completion_name(previous));
            replace_spaces(name);
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (game.session.level == 1 && game.phase == GamePhase::playing)
            return write_capture(directory, "flow-completion-next-level", game, catalog, error);
        step_game(game);
    }
    error = "ordinary completion did not reach the next level";
    return false;
}

bool capture_bonus(const content::Catalog& catalog, const GameResources& resources,
                   const std::filesystem::path& directory, std::string& error) {
    GameState game;
    if (!start_capture_level(game, resources, error))
        return false;
    game.bonus.prize_rotation = 0;
    game.bonus.start_floor = 1;
    game.bonus.setup_override = true;
    prepare_completion(game, 0xA0, 0x50, 0);

    BonusStage previous = BonusStage::none;
    std::array<bool, 7> captured_ladders{};
    bool selected_ladder = false;
    for (int tick = 0; tick < 1'600; ++tick) {
        const BonusStage current = game.bonus.stage;
        if (current != previous) {
            previous = current;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-bonus-%02u-%s",
                                static_cast<unsigned>(current), bonus_name(current));
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (current == BonusStage::waiting) {
            const std::uint8_t status = game.bonus.ladder_status;
            if (status < captured_ladders.size() && !captured_ladders[status]) {
                captured_ladders[status] = true;
                char name[96]{};
                (void)std::snprintf(name, sizeof(name), "flow-bonus-waiting-ladder-%u",
                                    static_cast<unsigned>(status));
                if (!write_capture(directory, name, game, catalog, error))
                    return false;
            }
            if (!selected_ladder && status == 3) {
                selected_ladder = true;
                step_game(game, {.held = {.jump = true}, .pressed = {.jump = true}});
                continue;
            }
        }
        if (game.session.level == 1 && game.phase == GamePhase::playing)
            return write_capture(directory, "flow-bonus-next-level", game, catalog, error);
        step_game(game);
    }
    error = "bonus transition did not complete";
    return false;
}

bool capture_timeout(const content::Catalog& catalog, const GameResources& resources,
                     const std::filesystem::path& directory, std::string& error) {
    GameState game;
    if (!start_capture_level(game, resources, error))
        return false;
    game.session.time = 0;
    game.session.timer_divider = 40;
    game.session.timer_start_delay = 0;
    step_game(game);

    DeathStage previous = DeathStage::none;
    for (int tick = 0; tick < 320; ++tick) {
        if (game.death.stage != previous) {
            previous = game.death.stage;
            char name[96]{};
            (void)std::snprintf(name, sizeof(name), "flow-death-%02u-%s",
                                native_death_stage(previous), death_name(previous));
            replace_spaces(name);
            if (!write_capture(directory, name, game, catalog, error))
                return false;
        }
        if (game.phase == GamePhase::playing && tick != 0)
            return true;
        step_game(game);
    }
    error = "timeout death did not restart play";
    return false;
}

bool capture_game_over(const content::Catalog& catalog, const GameResources& resources,
                       const std::filesystem::path& directory, std::string& error) {
    GameState game;
    if (!start_capture_level(game, resources, error))
        return false;
    game.session.lives = 0;
    game.session.score = 100'000;
    game.session.continues = 0;
    game.player.position = {64, 156};
    game.player.jump = JumpPhase::none;
    game.player.jump_curve = 0;
    game.player.grounded = false;
    step_game(game);
    step_game(game);

    constexpr std::array<int, 4> capture_rows{{143, 112, 80, 64}};
    std::array<bool, capture_rows.size()> captured_rows{};
    for (int tick = 0; tick < 600; ++tick) {
        if (game.phase == GamePhase::game_over) {
            for (std::size_t index = 0; index < capture_rows.size(); ++index) {
                if (captured_rows[index] || game.game_over.window_y > capture_rows[index])
                    continue;
                captured_rows[index] = true;
                char name[96]{};
                (void)std::snprintf(name, sizeof(name), "flow-game-over-y-%03d",
                                    game.game_over.window_y);
                if (!write_capture(directory, name, game, catalog, error))
                    return false;
            }
        } else if (game.phase == GamePhase::title) {
            for (int settle = 0; settle < 5; ++settle)
                step_game(game);
            if (!write_capture(directory, "flow-game-over-return-title", game, catalog, error))
                return false;
            step_game(game, {.held = {.select = true}, .pressed = {.select = true}});
            return write_capture(directory, "flow-game-over-continue-selected", game, catalog,
                                 error);
        }
        step_game(game);
    }
    error = "game over did not return to the continue title";
    return false;
}

} // namespace sml::capture::flow_detail
