#pragma once

#include "game/rules.hpp"
#include "settings.hpp"

#include <filesystem>
#include <optional>

namespace sml {

// Command-line values remain separate from persisted settings. Optional fields
// are applied only when the user explicitly selects an override.
struct LaunchOptions {
    // Cartridge and window.
    std::filesystem::path rom = std::filesystem::path(SML_MODERN_SOURCE_DIR) / "roms" /
                                "Super Mario Land (World) (Rev A).gb";
    int width{1280};
    int height{720};
    std::optional<bool> fullscreen;

    // Gameplay and presentation overrides.
    std::optional<BehaviorPreset> behavior;
    std::optional<WorldPolicy> world;
    std::optional<ViewLayout> view;
    std::optional<float> zoom;

    // Development modes.
    bool smoke{};
    bool render_smoke{};
    bool tools{};
    bool help{};
};

bool parse_launch_options(int argc, char** argv, LaunchOptions& options);
void print_launch_usage(const char* executable);
void apply_launch_overrides(const LaunchOptions& options, settings::Settings& settings);

} // namespace sml
