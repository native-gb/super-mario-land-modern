#pragma once

#include "content/game_resources.hpp"

namespace sml::content::resource_detail {

std::vector<sml::ActorResource> make_actor_resources(const ActorCatalog& catalog);
std::vector<sml::LevelResource> make_level_resources(const Campaign& levels);

} // namespace sml::content::resource_detail
