#include "tools/scenario_trace.hpp"

#include "game/camera.hpp"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <string_view>
#include <utility>

namespace sml::scenario {
namespace {

std::string trim(std::string text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

bool add_button(std::string_view name, Buttons& buttons) {
    if (name == "RIGHT")
        buttons.right = true;
    else if (name == "LEFT")
        buttons.left = true;
    else if (name == "UP")
        buttons.up = true;
    else if (name == "DOWN")
        buttons.down = true;
    else if (name == "A")
        buttons.jump = true;
    else if (name == "B") {
        buttons.run = true;
        buttons.powerball = true;
    } else if (name == "SELECT")
        buttons.select = true;
    else if (name == "START")
        buttons.start = true;
    else
        return name == "NONE" || name.empty();
    return true;
}

bool parse_buttons(const std::string& text, Buttons& buttons) {
    buttons = {};
    std::string token;
    for (const char character : text) {
        if (character == '+' || character == '|' || character == ' ' || character == '\t') {
            if (!token.empty() && !add_button(token, buttons))
                return false;
            token.clear();
            continue;
        }
        token.push_back(character);
    }
    return token.empty() || add_button(token, buttons);
}

int environment_integer(const char* name, int fallback) {
    const char* text = std::getenv(name);
    if (text == nullptr)
        return fallback;
    int value{};
    const std::string_view view = text;
    const auto result = std::from_chars(view.data(), view.data() + view.size(), value);
    return result.ec == std::errc{} && result.ptr == view.data() + view.size() ? value : fallback;
}

float environment_zoom() {
    const char* text = std::getenv("SML_MODERN_SCENARIO_ZOOM");
    if (text == nullptr)
        return 1.0F;
    char* end{};
    const float value = std::strtof(text, &end);
    return end != text && *end == '\0' ? value : 1.0F;
}

} // namespace

bool load_inputs(const std::filesystem::path& path, std::vector<InputEvent>& out,
                 std::string& error) {
    std::ifstream input(path);
    if (!input) {
        error = "could not open input schedule";
        return false;
    }
    std::vector<InputEvent> events;
    std::string line;
    std::uint64_t previous_tick{};
    bool first = true;
    while (std::getline(input, line)) {
        line = trim(line.substr(0, line.find('#')));
        if (line.empty())
            continue;
        const std::size_t comma = line.find(',');
        if (comma == std::string::npos) {
            error = "input row must contain tick,keys";
            return false;
        }
        InputEvent event;
        try {
            event.tick = std::stoull(trim(line.substr(0, comma)), nullptr, 0);
        } catch (const std::exception&) {
            error = "input row has an invalid tick";
            return false;
        }
        if ((!first && event.tick <= previous_tick) ||
            !parse_buttons(trim(line.substr(comma + 1)), event.buttons)) {
            error = "input ticks must increase and keys must be Game Boy buttons";
            return false;
        }
        previous_tick = event.tick;
        first = false;
        events.push_back(event);
    }
    if (events.empty()) {
        error = "input schedule is empty";
        return false;
    }
    out = std::move(events);
    return true;
}

GameRules scenario_rules() {
    GameRules rules = original_rules();
    const char* world = std::getenv("SML_MODERN_SCENARIO_WORLD");
    if (world != nullptr && std::string_view(world) == "expanded") {
        rules.world = WorldPolicy::expanded_persistent;
        rules.view = ViewLayout::expanded_follow;
        rules.zoom = environment_zoom();
    }
    return rules;
}

void configure_scenario_camera(GameState& game) {
    const int width = environment_integer("SML_MODERN_SCENARIO_WIDTH", original_view_width);
    const int height = environment_integer("SML_MODERN_SCENARIO_HEIGHT", original_view_height);
    configure_camera(game.camera, game.rules, width, height);
}

} // namespace sml::scenario
