#pragma once

#include "controls_menu.hpp"

#include <string>

class GubsyRuntime;

namespace sml::controls_detail {

void draw_controllers(GubsyRuntime& runtime, std::string& status);
void draw_profile(ControlsMenu& menu, GubsyRuntime& runtime, int slot);

} // namespace sml::controls_detail
