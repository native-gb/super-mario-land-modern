#include "launch_options.hpp"

#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

namespace sml {
namespace {

template <typename Number> bool parse_number(std::string_view text, Number& value) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

const char* next_value(int argc, char** argv, int& index) {
    if (index + 1 >= argc)
        return nullptr;
    return argv[++index];
}

} // namespace

bool parse_launch_options(int argc, char** argv, LaunchOptions& options) {
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index] == nullptr ? "" : argv[index];

        // Options with values validate their complete argument before changing
        // the launch configuration.
        if (argument == "--rom") {
            const char* path = next_value(argc, argv, index);
            if (path == nullptr)
                return false;
            options.rom = path;
        } else if (argument == "--width") {
            const char* text = next_value(argc, argv, index);
            if (text == nullptr || !parse_number(std::string_view(text), options.width))
                return false;
        } else if (argument == "--height") {
            const char* text = next_value(argc, argv, index);
            if (text == nullptr || !parse_number(std::string_view(text), options.height))
                return false;
        } else if (argument == "--zoom") {
            const char* text = next_value(argc, argv, index);
            float zoom{};
            if (text == nullptr || !parse_number(std::string_view(text), zoom))
                return false;
            options.zoom = zoom;

            // Named choices become explicit overrides of the persisted profile.
        } else if (argument == "--enhanced") {
            options.behavior = BehaviorPreset::enhanced;
        } else if (argument == "--original") {
            options.behavior = BehaviorPreset::original;
        } else if (argument == "--expanded") {
            options.world = WorldPolicy::expanded_persistent;
            options.view = ViewLayout::expanded_follow;
        } else if (argument == "--streaming") {
            options.world = WorldPolicy::original_streaming;
        } else if (argument == "--widescreen") {
            options.view = ViewLayout::expanded_follow;
        } else if (argument == "--original-view") {
            options.view = ViewLayout::original_frame;
        } else if (argument == "--fullscreen") {
            options.fullscreen = true;
            options.view = ViewLayout::fullscreen;
        } else if (argument == "--windowed") {
            options.fullscreen = false;
        } else if (argument == "--smoke") {
            options.smoke = true;
        } else if (argument == "--render-smoke") {
            options.render_smoke = true;
        } else if (argument == "--tools") {
            options.tools = true;
        } else if (argument == "--help" || argument == "-h") {
            options.help = true;
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", argument.c_str());
            return false;
        }
    }

    return options.width >= 160 && options.width <= 8192 && options.height >= 144 &&
           options.height <= 8192 && (!options.zoom || valid_zoom(*options.zoom));
}

void print_launch_usage(const char* executable) {
    std::printf("Usage: %s [--rom path] [--enhanced] [--expanded|--widescreen] "
                "[--original|--streaming|--original-view] [--fullscreen|--windowed] "
                "[--zoom amount] [--width pixels] [--height pixels] "
                "[--tools] [--smoke|--render-smoke]\n",
                executable);
}

void apply_launch_overrides(const LaunchOptions& options, settings::Settings& settings) {
    if (options.behavior)
        settings::apply_behavior(settings, *options.behavior);
    if (options.world)
        settings.rules.world = *options.world;
    if (options.view)
        settings.rules.view = *options.view;
    if (options.zoom)
        settings.rules.zoom = *options.zoom;
    if (options.fullscreen)
        settings.fullscreen = *options.fullscreen;
}

} // namespace sml
