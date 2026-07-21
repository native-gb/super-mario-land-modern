#include "content/game_resources_internal.hpp"

namespace sml::content {
namespace {

BonusPrize bonus_prize(std::uint8_t tile) {
    switch (tile) {
    case 1: return BonusPrize::one_life;
    case 2: return BonusPrize::two_lives;
    case 3: return BonusPrize::three_lives;
    case 0xE5: return BonusPrize::flower;
    case 0x2C: return BonusPrize::blank;
    default: return BonusPrize::none;
    }
}

} // namespace

GameResources make_game_resources(const Catalog& catalog) {
    GameResources resources;
    for (std::size_t rotation = 0; rotation < resources.bonus_prize_rotations.size(); ++rotation) {
        for (std::size_t floor = 0; floor < resources.bonus_prize_rotations[rotation].size();
             ++floor) {
            resources.bonus_prize_rotations[rotation][floor] =
                bonus_prize(catalog.presentation.bonus_sprites.prize_rotations[rotation][floor]);
        }
    }
    resources.actors = resource_detail::make_actor_resources(catalog.actors);
    resources.levels = resource_detail::make_level_resources(catalog.levels);

    resources.demos.reserve(catalog.demos.size());
    for (const Demo& source : catalog.demos) {
        DemoResource demo;
        demo.level = source.level;
        demo.inputs.reserve(source.inputs.size());
        for (const DemoInputRun& input : source.inputs) {
            demo.inputs.push_back({
                .held_buttons = input.held_buttons,
                .duration = input.duration,
            });
        }
        resources.demos.push_back(std::move(demo));
    }
    return resources;
}

} // namespace sml::content
