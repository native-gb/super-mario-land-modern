#include "controls_menu_internal.hpp"

#include "controls.hpp"

#include <gubsy/input/binds_profile.hpp>
#include <gubsy/runtime.hpp>
#include <imgui.h>

#include <array>

namespace sml::controls_detail {

struct ActionRow {
    HostAction action;
    const char* label;
};

constexpr std::array actions{
    ActionRow{HostAction::left, "Left"},
    ActionRow{HostAction::right, "Right"},
    ActionRow{HostAction::up, "Up"},
    ActionRow{HostAction::down, "Down"},
    ActionRow{HostAction::jump, "A / jump"},
    ActionRow{HostAction::run, "Run"},
    ActionRow{HostAction::powerball, "Powerball / fire"},
    ActionRow{HostAction::start, "Start / pause"},
    ActionRow{HostAction::select, "Select"},
    ActionRow{HostAction::quit, "Quit"},
};

bool save(GubsyRuntime& runtime, const BindsProfile& profile, std::string& status) {
    if (!gubsy_replace_binds_profile(runtime, profile)) {
        status = "Could not save bindings";
        return false;
    }
    status = "Bindings saved";
    return true;
}

void choice_heading(int code) {
    if (code == static_cast<int>(GubsyButton::KB_A))
        ImGui::TextDisabled("Keyboard");
    else if (code == static_cast<int>(GubsyButton::MOUSE_LEFT))
        ImGui::TextDisabled("Mouse");
    else if (code == static_cast<int>(GubsyButton::GP_A))
        ImGui::TextDisabled("Controller");
}

bool draw_binding_combo(GubsyRuntime& runtime, const BindsProfile& profile, int binding_index,
                        int action, const char* id, std::string& status) {
    const std::vector<ginput::ButtonBind>& bindings = profile.button_binds();
    const bool adding = binding_index < 0;
    const int current =
        adding ? -1 : bindings[static_cast<std::size_t>(binding_index)].device_button;
    const std::string preview =
        adding ? "Add binding..." : binds_input_label(BindsActionType::Button, current);
    ImGui::SetNextItemWidth(270.0F);
    if (!ImGui::BeginCombo(id, preview.c_str()))
        return false;

    bool changed = false;
    for (const InputChoice choice : binds_input_choices(BindsActionType::Button)) {
        choice_heading(choice.code);
        const bool selected = choice.code == current;
        if (ImGui::Selectable(choice.label, selected)) {
            BindsProfile updated = profile;
            if (!replace_bind_at(updated, BindsActionType::Button, binding_index, choice.code,
                                 action)) {
                status = "That binding already exists";
            } else {
                changed = save(runtime, updated, status);
            }
        }
        if (selected)
            ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
    return changed;
}

bool draw_axis_combo(GubsyRuntime& runtime, const BindsProfile& profile, int binding_index,
                     AnalogAction action, const char* id, std::string& status) {
    const std::vector<ginput::Axis1DBind>& bindings = profile.axis_1d_binds();
    const bool adding = binding_index < 0;
    const int current = adding ? -1 : bindings[static_cast<std::size_t>(binding_index)].device_axis;
    const std::string preview =
        adding ? "Add trigger..." : binds_input_label(BindsActionType::Analog1D, current);
    ImGui::SetNextItemWidth(270.0F);
    if (!ImGui::BeginCombo(id, preview.c_str()))
        return false;

    bool changed = false;
    for (const InputChoice choice : binds_input_choices(BindsActionType::Analog1D)) {
        const bool selected = choice.code == current;
        if (ImGui::Selectable(choice.label, selected)) {
            BindsProfile updated = profile;
            if (!replace_bind_at(updated, BindsActionType::Analog1D, binding_index, choice.code,
                                 static_cast<int>(action))) {
                status = "That binding already exists";
            } else {
                changed = save(runtime, updated, status);
            }
        }
        if (selected)
            ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
    return changed;
}

bool draw_action(GubsyRuntime& runtime, const BindsProfile& profile, ActionRow row,
                 std::string& status) {
    const int action = static_cast<int>(row.action);
    ImGui::SeparatorText(row.label);
    bool found = false;
    for (std::size_t index = 0; index < profile.button_binds().size(); ++index) {
        if (profile.button_binds()[index].action != action)
            continue;
        found = true;
        ImGui::PushID(static_cast<int>(index));
        const bool changed = draw_binding_combo(runtime, profile, static_cast<int>(index), action,
                                                "##binding", status);
        ImGui::SameLine();
        const bool remove = ImGui::SmallButton("Remove");
        ImGui::PopID();
        if (changed)
            return true;
        if (remove) {
            BindsProfile updated = profile;
            if (remove_bind_at(updated, BindsActionType::Button, static_cast<int>(index))) {
                return save(runtime, updated, status);
            }
            status = "Could not remove binding";
        }
    }
    if (!found)
        ImGui::TextDisabled("Unbound");
    ImGui::PushID(action);
    const bool changed = draw_binding_combo(runtime, profile, -1, action, "##add-binding", status);
    ImGui::PopID();
    return changed;
}

bool draw_action_axes(GubsyRuntime& runtime, const BindsProfile& profile, AnalogAction action,
                      const char* id, std::string& status) {
    ImGui::TextDisabled("Analog trigger");
    bool found = false;
    for (std::size_t index = 0; index < profile.axis_1d_binds().size(); ++index) {
        if (profile.axis_1d_binds()[index].axis_1d != static_cast<int>(action))
            continue;
        found = true;
        ImGui::PushID(id);
        ImGui::PushID(static_cast<int>(index));
        const bool changed =
            draw_axis_combo(runtime, profile, static_cast<int>(index), action, "##axis", status);
        ImGui::SameLine();
        const bool remove = ImGui::SmallButton("Remove");
        ImGui::PopID();
        ImGui::PopID();
        if (changed)
            return true;
        if (remove) {
            BindsProfile updated = profile;
            if (remove_bind_at(updated, BindsActionType::Analog1D, static_cast<int>(index)))
                return save(runtime, updated, status);
            status = "Could not remove binding";
        }
    }
    if (!found)
        ImGui::TextDisabled("Unbound");
    ImGui::PushID(id);
    const bool changed = draw_axis_combo(runtime, profile, -1, action, "##add-axis", status);
    ImGui::PopID();
    return changed;
}

void draw_profile(ControlsMenu& menu, GubsyRuntime& runtime, int slot) {
    const BindsProfile* source = gubsy_find_binds_profile(runtime, control_profile_id(slot));
    if (source == nullptr) {
        ImGui::TextUnformatted("Binding profile is unavailable.");
        return;
    }
    const BindsProfile profile = *source;
    ImGui::TextUnformatted("Changes apply immediately and persist between runs.");
    if (ImGui::Button("Reset to defaults")) {
        menu.status = reset_controls(runtime, slot) ? "Default bindings restored"
                                                    : "Could not restore default bindings";
        return;
    }
    for (const ActionRow row : actions) {
        if (draw_action(runtime, profile, row, menu.status))
            return;
        if (row.action == HostAction::run &&
            draw_action_axes(runtime, profile, AnalogAction::run, "run-axis", menu.status)) {
            return;
        }
        if (row.action == HostAction::powerball &&
            draw_action_axes(runtime, profile, AnalogAction::powerball, "powerball-axis",
                             menu.status)) {
            return;
        }
    }
}

} // namespace sml::controls_detail
