#include "settings.hpp"

namespace sml::settings {

Settings original_settings() {
    Settings settings;
    settings.rules.view = ViewLayout::expanded_follow;
    return settings;
}

Settings enhanced_settings() {
    Settings settings = original_settings();
    settings.rules.behavior = BehaviorPreset::enhanced;
    settings.rules.world = WorldPolicy::expanded_persistent;
    settings.rules.enhancements = enhancements_for(settings.rules.behavior);
    return settings;
}

void apply_behavior(Settings& settings, BehaviorPreset preset) {
    settings.rules.behavior = preset;
    settings.rules.enhancements = enhancements_for(preset);
}

const char* name(BehaviorPreset value) {
    return value == BehaviorPreset::original   ? "original"
           : value == BehaviorPreset::enhanced ? "enhanced"
                                               : "custom";
}

const char* name(WorldPolicy value) {
    return value == WorldPolicy::original_streaming ? "original" : "expanded";
}

const char* name(ViewLayout value) {
    return value == ViewLayout::original_frame    ? "original"
           : value == ViewLayout::expanded_follow ? "expanded"
           : value == ViewLayout::fullscreen      ? "fullscreen"
                                                  : "free";
}

const char* name(CameraFollow value) {
    return value == CameraFollow::centered         ? "centered"
           : value == CameraFollow::forward_biased ? "forward"
                                                   : "smw";
}

const char* name(BacktrackingPolicy value) {
    return value == BacktrackingPolicy::allowed ? "allowed" : "locked";
}

const char* name(video::RenderBackend value) {
    return value == video::RenderBackend::gpu_atlas ? "gpu" : "cpu";
}

} // namespace sml::settings
