#pragma once

#include <cstdint>

namespace sml {

struct ControlsMenu;
struct DebugUi;
struct WindowInput;

enum class ToolLayout : std::uint8_t { deployed, tester };

enum class ToolWindow : std::uint8_t {
    launcher,
    display,
    enhancements,
    overlays,
    state,
    setup,
    entities,
};

void apply_tool_layout(DebugUi& ui, ControlsMenu& controls, ToolLayout layout);
void toggle_tool_layout(DebugUi& ui, ControlsMenu& controls, ToolLayout layout);
void apply_tool_shortcuts(DebugUi& ui, ControlsMenu& controls, const WindowInput& input);
void begin_tool_layout_frame(DebugUi& ui);
void place_tool_window(const DebugUi& ui, ToolWindow window);
bool place_controls_window(const DebugUi& ui);

} // namespace sml
