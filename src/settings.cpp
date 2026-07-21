#include "settings.hpp"

#include "storage/atomic_file.hpp"

#include <charconv>
#include <fstream>
#include <string_view>

namespace sml::settings {
namespace {

constexpr int current_schema = 7;

bool parse_bool(std::string_view text, bool& value) {
    if (text == "true") {
        value = true;
        return true;
    }
    if (text == "false") {
        value = false;
        return true;
    }
    return false;
}

bool parse_float(std::string_view text, float minimum, float maximum, float& value) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end && value >= minimum && value <= maximum;
}

bool parse_int(std::string_view text, int& value) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse_enum(Settings& settings, std::string_view key, std::string_view value) {
    if (key == "behavior") {
        settings.rules.behavior = value == "original"   ? BehaviorPreset::original
                                  : value == "enhanced" ? BehaviorPreset::enhanced
                                                        : BehaviorPreset::custom_rules;
        return value == "original" || value == "enhanced" || value == "custom";
    }
    if (key == "world") {
        settings.rules.world = value == "original" ? WorldPolicy::original_streaming
                                                   : WorldPolicy::expanded_persistent;
        return value == "original" || value == "expanded";
    }
    if (key == "view") {
        settings.rules.view = value == "original"     ? ViewLayout::original_frame
                              : value == "expanded"   ? ViewLayout::expanded_follow
                              : value == "fullscreen" ? ViewLayout::fullscreen
                                                      : ViewLayout::free_debug;
        return value == "original" || value == "expanded" || value == "fullscreen" ||
               value == "free";
    }
    if (key == "camera_follow") {
        settings.rules.camera_follow = value == "centered"  ? CameraFollow::centered
                                       : value == "forward" ? CameraFollow::forward_biased
                                                            : CameraFollow::smw_directional;
        return value == "centered" || value == "forward" || value == "smw";
    }
    if (key == "backtracking") {
        settings.rules.backtracking =
            value == "allowed" ? BacktrackingPolicy::allowed : BacktrackingPolicy::forward_lock;
        return value == "allowed" || value == "locked";
    }
    if (key == "renderer") {
        settings.renderer =
            value == "gpu" ? video::RenderBackend::gpu_atlas : video::RenderBackend::cpu_raster;
        return value == "gpu" || value == "cpu";
    }
    return false;
}

bool parse_enhancement(Enhancements& enhancements, std::string_view key, std::string_view value) {
    if (key == "airborne_reversal")
        return parse_bool(value, enhancements.airborne_reversal);
    if (key == "airborne_run_acceleration")
        return parse_bool(value, enhancements.airborne_run_acceleration);
    if (key == "crouched_air_steering")
        return parse_bool(value, enhancements.crouched_air_steering);
    if (key == "coyote_time")
        return parse_bool(value, enhancements.coyote_time);
    if (key == "smooth_ledge_fall")
        return parse_bool(value, enhancements.smooth_ledge_fall);
    if (key == "reversal_jump_fix")
        return parse_bool(value, enhancements.reversal_jump_fix);
    if (key == "vehicle_damage_fix")
        return parse_bool(value, enhancements.vehicle_damage_fix);
    if (key == "star_score_feedback_fix")
        return parse_bool(value, enhancements.star_score_feedback_fix);
    if (key == "fast_score_conversion")
        return parse_bool(value, enhancements.fast_score_conversion);
    if (key == "polyphonic_effects")
        return parse_bool(value, enhancements.polyphonic_effects);
    if (key == "two_superballs")
        return parse_bool(value, enhancements.two_superballs);
    if (key == "axis_separated_superball_reflection")
        return parse_bool(value, enhancements.axis_separated_superball_reflection);
    if (key == "independent_block_actors")
        return parse_bool(value, enhancements.independent_block_actors);
    if (key == "bonus_climb_animation")
        return parse_bool(value, enhancements.bonus_climb_animation);
    if (key == "duplicate_bonus_flower_reward")
        return parse_bool(value, enhancements.duplicate_bonus_flower_reward);
    if (key == "extended_vehicle_projectiles")
        return parse_bool(value, enhancements.extended_vehicle_projectiles);
    if (key == "dragonzamasu_patrol_cycle")
        return parse_bool(value, enhancements.dragonzamasu_patrol_cycle);
    return false;
}

bool parse_setting(Settings& settings, std::string_view key, std::string_view value) {
    if (parse_enum(settings, key, value))
        return true;
    if (key == "zoom")
        return parse_float(value, 0.125F, 8.0F, settings.rules.zoom);
    if (key == "fullscreen")
        return parse_bool(value, settings.fullscreen);
    if (key == "motion_interpolation")
        return parse_bool(value, settings.motion_interpolation);
    if (key == "render_rate_limit") {
        int rate = 0;
        if (!parse_int(value, rate) || !video::valid_render_rate(rate))
            return false;
        settings.render_rate_limit = rate;
        return true;
    }
    if (key == "vsync")
        return parse_bool(value, settings.vsync);
    if (key == "suspend_when_inactive")
        return parse_bool(value, settings.suspend_when_inactive);
    if (key == "infinite_lives")
        return parse_bool(value, settings.rules.infinite_lives);
    if (key == "control_profile") {
        int profile = 0;
        if (!parse_int(value, profile) || profile < 0 || profile > 1)
            return false;
        settings.control_profile = profile;
        return true;
    }
    if (key == "music_volume")
        return parse_float(value, 0.0F, 1.0F, settings.music_volume);
    if (key == "effects_volume")
        return parse_float(value, 0.0F, 1.0F, settings.effects_volume);
    return parse_enhancement(settings.rules.enhancements, key, value);
}

void write_bool(std::ofstream& output, std::string_view key, bool value) {
    output << key << '=' << (value ? "true" : "false") << '\n';
}

} // namespace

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

bool load(const std::filesystem::path& path, Settings& settings, std::string& error) {
    error.clear();
    std::ifstream input(path);
    if (!input)
        return !std::filesystem::exists(path);
    Settings loaded;
    int schema = 0;
    int line_number = 0;
    std::string line;
    while (std::getline(input, line)) {
        ++line_number;
        if (line.empty() || line.front() == '#')
            continue;
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) {
            error = "invalid setting on line " + std::to_string(line_number);
            return false;
        }
        const std::string_view key = std::string_view(line).substr(0, separator);
        const std::string_view value = std::string_view(line).substr(separator + 1U);
        if (key == "schema") {
            if (!parse_int(value, schema) || schema < 0 || schema > current_schema) {
                error = "unsupported settings schema on line " + std::to_string(line_number);
                return false;
            }
        } else if (!parse_setting(loaded, key, value)) {
            error = "invalid setting on line " + std::to_string(line_number);
            return false;
        }
    }

    // Schema three split the cartridge's shared block-content record from
    // world population policy. Preserve the Enhanced preset for older files.
    if (schema < 3 && loaded.rules.behavior == BehaviorPreset::enhanced)
        loaded.rules.enhancements.independent_block_actors = true;

    // Schema five added the bonus-presentation, duplicate-prize, and vehicle
    // projectile choices to the Enhanced preset. Older Enhanced files inherit
    // the preset; Custom files keep their explicitly granular state.
    if (schema < 5 && loaded.rules.behavior == BehaviorPreset::enhanced) {
        loaded.rules.enhancements.bonus_climb_animation = true;
        loaded.rules.enhancements.duplicate_bonus_flower_reward = true;
        loaded.rules.enhancements.extended_vehicle_projectiles = true;
        loaded.rules.enhancements.dragonzamasu_patrol_cycle = true;
    }

    // Schema six makes the simplest camera the primary default. Existing
    // files came from a release where SMW directional was selected by default,
    // so migrate that former default once while retaining later explicit
    // choices through the new schema.
    if (schema < 6)
        loaded.rules.camera_follow = CameraFollow::centered;

    // Schema seven makes the modern browser/desktop profile genuinely modern:
    // expanded views use persistent world actors, and interpolated presentation
    // may run at the compositor's refresh rate up to 240 Hz. Repair profiles
    // written with the former inherited defaults while preserving explicit
    // Original behavior and original-frame presentation.
    if (schema < 7) {
        if (loaded.rules.behavior == BehaviorPreset::enhanced &&
            loaded.rules.view != ViewLayout::original_frame &&
            loaded.rules.world == WorldPolicy::original_streaming) {
            loaded.rules.world = WorldPolicy::expanded_persistent;
        }
        if (loaded.motion_interpolation && loaded.render_rate_limit == 60)
            loaded.render_rate_limit = 240;
    }

    // Schema zero predated the explicit Custom label. Any granular mismatch
    // is migrated to Custom without conflating world or view policy.
    const Enhancements expected = enhancements_for(loaded.rules.behavior);
    if (loaded.rules.enhancements != expected)
        loaded.rules.behavior = BehaviorPreset::custom_rules;

    // Zoom is a per-run viewing tool, not a durable preference. Older files
    // remain readable, but every launch starts from the clean 5x 720p scale.
    loaded.rules.zoom = default_expanded_zoom;
    settings = loaded;
    return true;
}

bool save(const std::filesystem::path& path, const Settings& settings, std::string& error) {
    error.clear();
    std::error_code filesystem_error;
    std::filesystem::create_directories(path.parent_path(), filesystem_error);
    if (filesystem_error) {
        error = filesystem_error.message();
        return false;
    }
    const std::filesystem::path temporary = path.string() + ".tmp";
    std::ofstream output(temporary, std::ios::trunc);
    if (!output) {
        error = "could not create settings file";
        return false;
    }
    output << "schema=" << current_schema << '\n'
           << "behavior=" << name(settings.rules.behavior) << '\n'
           << "world=" << name(settings.rules.world) << '\n'
           << "view=" << name(settings.rules.view) << '\n'
           << "camera_follow=" << name(settings.rules.camera_follow) << '\n'
           << "backtracking=" << name(settings.rules.backtracking) << '\n'
           << "renderer=" << name(settings.renderer) << '\n';
    write_bool(output, "motion_interpolation", settings.motion_interpolation);
    output << "render_rate_limit=" << settings.render_rate_limit << '\n';
    write_bool(output, "vsync", settings.vsync);
    write_bool(output, "suspend_when_inactive", settings.suspend_when_inactive);
    const Enhancements& e = settings.rules.enhancements;
    write_bool(output, "airborne_reversal", e.airborne_reversal);
    write_bool(output, "airborne_run_acceleration", e.airborne_run_acceleration);
    write_bool(output, "crouched_air_steering", e.crouched_air_steering);
    write_bool(output, "coyote_time", e.coyote_time);
    write_bool(output, "smooth_ledge_fall", e.smooth_ledge_fall);
    write_bool(output, "reversal_jump_fix", e.reversal_jump_fix);
    write_bool(output, "vehicle_damage_fix", e.vehicle_damage_fix);
    write_bool(output, "star_score_feedback_fix", e.star_score_feedback_fix);
    write_bool(output, "fast_score_conversion", e.fast_score_conversion);
    write_bool(output, "polyphonic_effects", e.polyphonic_effects);
    write_bool(output, "two_superballs", e.two_superballs);
    write_bool(output, "axis_separated_superball_reflection",
               e.axis_separated_superball_reflection);
    write_bool(output, "independent_block_actors", e.independent_block_actors);
    write_bool(output, "bonus_climb_animation", e.bonus_climb_animation);
    write_bool(output, "duplicate_bonus_flower_reward", e.duplicate_bonus_flower_reward);
    write_bool(output, "extended_vehicle_projectiles", e.extended_vehicle_projectiles);
    write_bool(output, "dragonzamasu_patrol_cycle", e.dragonzamasu_patrol_cycle);
    write_bool(output, "infinite_lives", settings.rules.infinite_lives);
    write_bool(output, "fullscreen", settings.fullscreen);
    output << "control_profile=" << settings.control_profile << '\n'
           << "music_volume=" << settings.music_volume << '\n'
           << "effects_volume=" << settings.effects_volume << '\n';
    output.close();
    if (!output) {
        error = "could not finish settings file";
        return false;
    }

    return storage::replace_file(temporary, path, error);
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
