#pragma once

#include "game/rules.hpp"
#include "video/backend.hpp"

#include <filesystem>
#include <string>

namespace sml::settings {

struct Settings {
    GameRules rules{original_rules()};
    bool fullscreen{};
    video::RenderBackend renderer{video::RenderBackend::gpu_atlas};
    bool motion_interpolation{true};
    int render_rate_limit{240};
    bool vsync{true};
    bool suspend_when_inactive{true};
    int control_profile{};
    float music_volume{0.8F};
    float effects_volume{0.9F};

    bool operator==(const Settings&) const = default;
};

Settings original_settings();
Settings enhanced_settings();
void apply_behavior(Settings& settings, BehaviorPreset preset);
bool load(const std::filesystem::path& path, Settings& settings, std::string& error);
bool save(const std::filesystem::path& path, const Settings& settings, std::string& error);

const char* name(BehaviorPreset value);
const char* name(WorldPolicy value);
const char* name(ViewLayout value);
const char* name(CameraFollow value);
const char* name(BacktrackingPolicy value);
const char* name(video::RenderBackend value);

} // namespace sml::settings
