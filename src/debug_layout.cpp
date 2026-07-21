#include "debug_layout.hpp"

#include "controls_menu.hpp"
#include "debug_menu.hpp"
#include "window.hpp"

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace sml {
namespace {

struct TesterGrid {
    float margin{};
    float top{};
    float gap{};
    float left_width{};
    float middle_x{};
    float middle_width{};
    float right_x{};
    float right_width{};
    float height{};
};

TesterGrid tester_grid() {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    constexpr float margin = 12.0F;
    constexpr float top = 36.0F;
    constexpr float gap = 8.0F;
    const float left_width = std::clamp(display.x * 0.22F, 260.0F, 315.0F);
    const float middle_width = std::clamp(display.x * 0.30F, 340.0F, 440.0F);
    const float middle_x = margin + left_width + gap;
    const float right_x = middle_x + middle_width + gap;
    return {
        .margin = margin,
        .top = top,
        .gap = gap,
        .left_width = left_width,
        .middle_x = middle_x,
        .middle_width = middle_width,
        .right_x = right_x,
        .right_width = std::max(display.x - right_x - margin, 1.0F),
        .height = std::max(display.y - top - margin, 1.0F),
    };
}

void place(float x, float y, float width, float height) {
    ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
    if (width > 0.0F && height > 0.0F)
        ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
}

void place_deployed(ToolWindow window) {
    constexpr float margin = 16.0F;
    constexpr float top = 36.0F;
    constexpr float tools_width = 315.0F;
    constexpr float launcher_height = 170.0F;
    constexpr float gap = 12.0F;
    constexpr float display_y = top + launcher_height + gap;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float columns_x = margin + tools_width + gap;
    const float column_width = std::max((display.x - columns_x - gap - margin) * 0.5F, 1.0F);
    const float full_height = std::max(display.y - top - margin, 1.0F);
    switch (window) {
    case ToolWindow::launcher: place(margin, top, tools_width, launcher_height); break;
    case ToolWindow::display:
        place(margin, display_y, tools_width, std::max(display.y - display_y - margin, 1.0F));
        break;
    case ToolWindow::enhancements: place(columns_x, top, column_width, full_height); break;
    default: break;
    }
}

void place_tester(ToolWindow window) {
    const TesterGrid grid = tester_grid();
    constexpr float launcher_height = 216.0F;
    constexpr float display_height = 200.0F;
    constexpr float state_height = 292.0F;
    const float display_y = grid.top + launcher_height + grid.gap;
    const float overlays_y = display_y + display_height + grid.gap;
    const float setup_y = grid.top + state_height + grid.gap;
    switch (window) {
    case ToolWindow::launcher:
        place(grid.margin, grid.top, grid.left_width, launcher_height);
        break;
    case ToolWindow::display: place(grid.margin, display_y, grid.left_width, display_height); break;
    case ToolWindow::overlays:
        place(grid.margin, overlays_y, grid.left_width,
              std::max(grid.top + grid.height - overlays_y, 1.0F));
        break;
    case ToolWindow::state: place(grid.middle_x, grid.top, grid.middle_width, state_height); break;
    case ToolWindow::setup:
        place(grid.middle_x, setup_y, grid.middle_width,
              std::max(grid.top + grid.height - setup_y, 1.0F));
        break;
    case ToolWindow::entities: place(grid.right_x, grid.top, grid.right_width, grid.height); break;
    default: break;
    }
}

} // namespace

void apply_tool_layout(DebugUi& ui, ControlsMenu& controls, ToolLayout layout) {
    ui.layout = layout;
    ui.visible = true;
    ui.debug_tools_window = false;
    ui.content_window = false;
    ui.audio_window = false;
    ui.replay_window = false;
    if (layout == ToolLayout::deployed) {
        ui.settings_window = true;
        ui.display_window = true;
        ui.overlays_window = false;
        ui.state_window = false;
        ui.entities_window = false;
        ui.setup_window = false;
        controls.visible = true;
    } else {
        ui.settings_window = false;
        ui.display_window = true;
        ui.overlays_window = true;
        ui.state_window = true;
        ui.entities_window = true;
        ui.setup_window = true;
        controls.visible = false;
    }
    ui.arrange_requested = true;
}

void toggle_tool_layout(DebugUi& ui, ControlsMenu& controls, ToolLayout layout) {
    if (ui.visible && ui.layout == layout) {
        ui.visible = false;
        controls.visible = false;
        return;
    }
    apply_tool_layout(ui, controls, layout);
}

void apply_tool_shortcuts(DebugUi& ui, ControlsMenu& controls, const WindowInput& input) {
    if (input.toggle_deployed_tools)
        toggle_tool_layout(ui, controls, ToolLayout::deployed);
    if (input.toggle_tester_tools)
        toggle_tool_layout(ui, controls, ToolLayout::tester);
    if (input.toggle_debug_overlays)
        ui.overlays_visible = !ui.overlays_visible;
    if (input.gamepad_changed)
        refresh_controls_navigation(controls);
    sync_controls_navigation(controls);
}

void begin_tool_layout_frame(DebugUi& ui) {
    ui.arranging = std::exchange(ui.arrange_requested, false);
}

void place_tool_window(const DebugUi& ui, ToolWindow window) {
    if (!ui.arranging)
        return;
    if (ui.layout == ToolLayout::deployed)
        place_deployed(window);
    else
        place_tester(window);
}

bool place_controls_window(const DebugUi& ui) {
    if (!ui.arranging || ui.layout != ToolLayout::deployed)
        return false;
    constexpr float margin = 16.0F;
    constexpr float top = 36.0F;
    constexpr float tools_width = 315.0F;
    constexpr float gap = 12.0F;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float columns_x = margin + tools_width + gap;
    const float column_width = std::max((display.x - columns_x - gap - margin) * 0.5F, 1.0F);
    place(columns_x + column_width + gap, top, column_width,
          std::max(display.y - top - margin, 1.0F));
    return true;
}

} // namespace sml
