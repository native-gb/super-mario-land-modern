#include "settings.hpp"
#include "test_assert.hpp"

#include <filesystem>
#include <fstream>
#include <string>

namespace {

void round_trip_every_independent_axis() {
    sml::settings::Settings expected = sml::settings::enhanced_settings();
    expected.rules.world = sml::WorldPolicy::expanded_persistent;
    expected.rules.view = sml::ViewLayout::free_debug;
    expected.rules.camera_follow = sml::CameraFollow::forward_biased;
    expected.rules.backtracking = sml::BacktrackingPolicy::forward_lock;
    expected.rules.zoom = 0.375F;
    expected.rules.infinite_lives = true;
    expected.rules.behavior = sml::BehaviorPreset::custom_rules;
    expected.fullscreen = true;
    expected.renderer = sml::video::RenderBackend::cpu_raster;
    expected.motion_interpolation = false;
    expected.render_rate_limit = 240;
    expected.vsync = false;
    expected.suspend_when_inactive = false;
    expected.control_profile = 1;
    expected.music_volume = 0.25F;
    expected.effects_volume = 0.75F;

    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "sml-modern-settings-test";
    const std::filesystem::path path = root / "settings.cfg";
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    std::string error;
    assert(sml::settings::save(path, expected, error));
    sml::settings::Settings actual;
    assert(sml::settings::load(path, actual, error));
    expected.rules.zoom = sml::default_expanded_zoom;
    assert(actual == expected);
    std::filesystem::remove_all(root, ignored);
}

void invalid_files_do_not_replace_live_settings() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-invalid-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=999\n";
    }
    const sml::settings::Settings expected = sml::settings::enhanced_settings();
    sml::settings::Settings actual = expected;
    std::string error;
    assert(!sml::settings::load(path, actual, error));
    assert(actual == expected);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_zero_granular_rules_migrate_to_custom() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-zero-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=0\n"
               << "behavior=original\n"
               << "world=expanded\n"
               << "view=fullscreen\n"
               << "zoom=0.5\n"
               << "airborne_reversal=true\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.rules.behavior == sml::BehaviorPreset::custom_rules);
    assert(migrated.rules.world == sml::WorldPolicy::expanded_persistent);
    assert(migrated.rules.view == sml::ViewLayout::fullscreen);
    assert(migrated.rules.zoom == sml::default_expanded_zoom);
    assert(migrated.rules.enhancements.airborne_reversal);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_one_defaults_to_primary_controls() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-one-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=1\n"
               << "behavior=original\n"
               << "world=original\n"
               << "view=original\n"
               << "zoom=1\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.control_profile == 0);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_two_enhanced_rules_gain_independent_block_actors() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-two-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=2\n"
               << "behavior=enhanced\n"
               << "world=original\n"
               << "view=expanded\n"
               << "zoom=5\n"
               << "airborne_reversal=true\n"
               << "airborne_run_acceleration=true\n"
               << "crouched_air_steering=true\n"
               << "coyote_time=true\n"
               << "smooth_ledge_fall=true\n"
               << "reversal_jump_fix=true\n"
               << "vehicle_damage_fix=true\n"
               << "star_score_feedback_fix=true\n"
               << "fast_score_conversion=true\n"
               << "polyphonic_effects=true\n"
               << "two_superballs=true\n"
               << "axis_separated_superball_reflection=true\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.rules.behavior == sml::BehaviorPreset::enhanced);
    assert(migrated.rules.enhancements.independent_block_actors);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_three_defaults_to_bounded_gpu_presentation() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-three-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=3\n"
               << "behavior=original\n"
               << "world=original\n"
               << "view=original\n"
               << "zoom=1\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.renderer == sml::video::RenderBackend::gpu_atlas);
    assert(migrated.motion_interpolation && migrated.render_rate_limit == 240 && migrated.vsync);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_five_adopts_centered_camera_default() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-five-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=5\n"
               << "behavior=original\n"
               << "world=expanded\n"
               << "view=expanded\n"
               << "camera_follow=smw\n"
               << "zoom=5\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.rules.camera_follow == sml::CameraFollow::centered);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void schema_six_repairs_the_inherited_modern_profile() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "sml-modern-schema-six-settings.cfg";
    {
        std::ofstream output(path);
        output << "schema=6\n"
               << "behavior=enhanced\n"
               << "world=original\n"
               << "view=expanded\n"
               << "camera_follow=centered\n"
               << "zoom=5\n"
               << "motion_interpolation=true\n"
               << "render_rate_limit=60\n";
    }
    sml::settings::Settings migrated;
    std::string error;
    assert(sml::settings::load(path, migrated, error));
    assert(migrated.rules.world == sml::WorldPolicy::expanded_persistent);
    assert(migrated.render_rate_limit == 240);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void behavior_presets_do_not_change_infinite_lives() {
    sml::settings::Settings settings;
    settings.rules.infinite_lives = true;
    sml::settings::apply_behavior(settings, sml::BehaviorPreset::enhanced);
    assert(settings.rules.infinite_lives);
    sml::settings::apply_behavior(settings, sml::BehaviorPreset::original);
    assert(settings.rules.infinite_lives);
}

} // namespace

int main() {
    const sml::settings::Settings defaults = sml::settings::original_settings();
    assert(defaults.rules.view == sml::ViewLayout::expanded_follow &&
           defaults.rules.zoom == sml::default_expanded_zoom &&
           !defaults.fullscreen && defaults.renderer == sml::video::RenderBackend::gpu_atlas &&
           defaults.motion_interpolation && defaults.render_rate_limit == 240 && defaults.vsync &&
           defaults.suspend_when_inactive &&
           defaults.rules.camera_follow == sml::CameraFollow::centered &&
           defaults.rules.backtracking == sml::BacktrackingPolicy::allowed);
    const sml::settings::Settings modern = sml::settings::enhanced_settings();
    assert(modern.rules.behavior == sml::BehaviorPreset::enhanced &&
           modern.rules.world == sml::WorldPolicy::expanded_persistent &&
           modern.motion_interpolation && modern.render_rate_limit == 240);
    static_assert(sml::video::effective_render_rate(false, 240) == 60);
    static_assert(sml::video::effective_render_rate(true, 240) == 240);
    round_trip_every_independent_axis();
    invalid_files_do_not_replace_live_settings();
    schema_zero_granular_rules_migrate_to_custom();
    schema_one_defaults_to_primary_controls();
    schema_two_enhanced_rules_gain_independent_block_actors();
    schema_three_defaults_to_bounded_gpu_presentation();
    schema_five_adopts_centered_camera_default();
    schema_six_repairs_the_inherited_modern_profile();
    behavior_presets_do_not_change_infinite_lives();
    return 0;
}
