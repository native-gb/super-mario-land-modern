#pragma once

#include "game/input.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace sml {

struct GameState;

enum class EndingStage : std::uint8_t {
    none,
    boss_load,
    boss_gate_wait,
    boss_gate_opening,
    boss_gate_open,
    walk_off,
    prepare_fake_daisy,
    scroll_to_fake_daisy,
    approach_fake_daisy,
    fake_daisy_message,
    fake_daisy_morph,
    fake_daisy_monster_leaves,
    tatanga_dying,
    tatanga_walk_off,
    hangar_setup,
    daisy_greeting,
    daisy_approach,
    kiss,
    quest_message,
    walk_to_plane,
    prepare_takeoff,
    takeoff,
    hangar_flight,
    hangar_exit,
    credits_prepare,
    credits_enter,
    credits_hold,
    credits_exit,
    plane_leaves,
    the_end,
};

enum class EndingCloudKind : std::uint8_t { none, small, large };

struct EndingCloud {
    int x{};
    int y{};
    EndingCloudKind kind{EndingCloudKind::none};
};

struct EndingState {
    EndingStage stage{EndingStage::none};
    std::uint16_t timer{};
    std::uint16_t counter{};
    std::uint16_t effect_timer{};
    std::size_t message_characters{};
    std::size_t credits_page{};
    int scroll_x{};
    int scroll_y{};
    int player_x{};
    int player_y{};
    int daisy_x{};
    int daisy_y{};
    int plane_x{};
    int plane_y{};
    int heart_x{};
    int heart_y{};
    // Boss endings retain the presentation alignment visible when the fight
    // ended. A negative value lets synthetic/default states use the ordinary
    // centered native scene.
    int scene_origin_x{-1};
    bool player_visible{};
    bool daisy_visible{};
    bool plane_visible{};
    bool morph_visible{};
    std::uint8_t morph_tile{6};
    std::array<EndingCloud, 3> clouds{};
    std::array<int, 6> letter_x{};
};

void begin_boss_ending(GameState& game);
void begin_final_ending(GameState& game);
void step_ending(GameState& game, const StepInput& input);
std::uint8_t ending_gate_rows_removed(const EndingState& ending);
std::uint8_t ending_disintegration_step(const EndingState& ending);
std::uint8_t ending_hangar_columns_cleared(const EndingState& ending);
bool ending_monster_grounded(const EndingState& ending);

} // namespace sml
