#include "tools/presentation_capture_flow_internal.hpp"

namespace sml::capture {

bool capture_flow_sequences(const content::Catalog& catalog, const std::filesystem::path& directory,
                            std::string& error) {
    // Each recipe mirrors one reference setup and captures every observable
    // transition, including the pipe redraw's blank presentation frames.
    const GameResources resources = content::make_game_resources(catalog);
    return flow_detail::capture_pipe(catalog, resources, directory, error) &&
           flow_detail::capture_completion(catalog, resources, directory, error) &&
           flow_detail::capture_bonus(catalog, resources, directory, error) &&
           flow_detail::capture_timeout(catalog, resources, directory, error) &&
           flow_detail::capture_game_over(catalog, resources, directory, error);
}

} // namespace sml::capture
