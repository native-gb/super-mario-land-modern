#pragma once

#include "debug_menu.hpp"

namespace sml::debug_ui {

void draw_state(DebugUi& ui, const GameState& game);
void draw_entities(DebugUi& ui, const GameState& game);
void draw_content(DebugUi& ui, const content::Catalog& content);
void draw_audio(DebugUi& ui, audio::Output& output);
void draw_replay(DebugUi& ui, const Replay& replay);
void draw_setup(DebugUi& ui, const GameState& game);

} // namespace sml::debug_ui
