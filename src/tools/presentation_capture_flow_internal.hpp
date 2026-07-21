#pragma once

#include "content/game_resources.hpp"
#include "tools/presentation_capture.hpp"

namespace sml::capture::flow_detail {

bool capture_pipe(const content::Catalog& catalog, const GameResources& resources,
                  const std::filesystem::path& directory, std::string& error);
bool capture_completion(const content::Catalog& catalog, const GameResources& resources,
                        const std::filesystem::path& directory, std::string& error);
bool capture_bonus(const content::Catalog& catalog, const GameResources& resources,
                   const std::filesystem::path& directory, std::string& error);
bool capture_timeout(const content::Catalog& catalog, const GameResources& resources,
                     const std::filesystem::path& directory, std::string& error);
bool capture_game_over(const content::Catalog& catalog, const GameResources& resources,
                       const std::filesystem::path& directory, std::string& error);

} // namespace sml::capture::flow_detail
