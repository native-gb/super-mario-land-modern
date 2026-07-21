#include "launch_options.hpp"
#include "test_assert.hpp"

#include <string>
#include <vector>

namespace {

bool parse(std::vector<std::string> arguments, sml::LaunchOptions& options) {
    std::vector<char*> argv;
    argv.reserve(arguments.size());
    for (std::string& argument : arguments)
        argv.push_back(argument.data());
    return sml::parse_launch_options(static_cast<int>(argv.size()), argv.data(), options);
}

void defaults_do_not_override_persistent_choices() {
    sml::LaunchOptions options;
    assert(parse({"sml-modern"}, options));
    assert(options.width == 1280 && options.height == 720);
    assert(!options.behavior && !options.world && !options.view && !options.zoom &&
           !options.fullscreen);

    sml::settings::Settings settings = sml::settings::enhanced_settings();
    const sml::settings::Settings expected = settings;
    sml::apply_launch_overrides(options, settings);
    assert(settings == expected);
}

void explicit_choices_replace_only_their_settings_axes() {
    sml::LaunchOptions options;
    assert(parse({"sml-modern", "--enhanced", "--expanded", "--zoom", "3", "--fullscreen",
                  "--width", "1920", "--height", "1080", "--tools"},
                 options));
    assert(options.width == 1920 && options.height == 1080 && options.tools);
    assert(options.behavior == sml::BehaviorPreset::enhanced);
    assert(options.world == sml::WorldPolicy::expanded_persistent);
    assert(options.view == sml::ViewLayout::fullscreen);
    assert(options.zoom == 3.0F);
    assert(options.fullscreen == true);

    sml::settings::Settings settings = sml::settings::original_settings();
    const int control_profile = settings.control_profile;
    sml::apply_launch_overrides(options, settings);
    assert(settings.rules.behavior == sml::BehaviorPreset::enhanced);
    assert(settings.rules.world == sml::WorldPolicy::expanded_persistent);
    assert(settings.rules.view == sml::ViewLayout::fullscreen);
    assert(settings.rules.zoom == 3.0F);
    assert(settings.fullscreen);
    assert(settings.control_profile == control_profile);
}

void later_axis_choices_win_without_changing_independent_axes() {
    sml::LaunchOptions options;
    assert(parse({"sml-modern", "--expanded", "--streaming", "--original-view", "--windowed"},
                 options));
    assert(options.world == sml::WorldPolicy::original_streaming);
    assert(options.view == sml::ViewLayout::original_frame);
    assert(options.fullscreen == false);
}

void invalid_values_are_rejected() {
    sml::LaunchOptions options;
    assert(!parse({"sml-modern", "--width", "159"}, options));
    options = {};
    assert(!parse({"sml-modern", "--height", "8193"}, options));
    options = {};
    assert(!parse({"sml-modern", "--zoom", "9"}, options));
    options = {};
    assert(!parse({"sml-modern", "--rom"}, options));
    options = {};
    assert(!parse({"sml-modern", "--unknown"}, options));
}

} // namespace

int main() {
    defaults_do_not_override_persistent_choices();
    explicit_choices_replace_only_their_settings_axes();
    later_axis_choices_win_without_changing_independent_axes();
    invalid_values_are_rejected();
    return 0;
}
