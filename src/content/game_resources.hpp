#pragma once

#include "content/catalog.hpp"
#include "game/resources.hpp"

namespace sml::content {

GameResources make_game_resources(const Catalog& catalog);

} // namespace sml::content
