#pragma once

#include "content/catalog.hpp"
#include "game/state.hpp"

#include <filesystem>
#include <string>

namespace sml::capture {

bool write_capture(const std::filesystem::path& directory, const char* name, const GameState& game,
                   const content::Catalog& catalog, std::string& error);
bool capture_flow(const content::Catalog& catalog, const std::filesystem::path& directory,
                  std::string& error);
bool capture_flow_sequences(const content::Catalog& catalog, const std::filesystem::path& directory,
                            std::string& error);
bool capture_campaign(const content::Catalog& catalog, const std::filesystem::path& directory,
                      std::string& error);
bool capture_rooms(const content::Catalog& catalog, const std::filesystem::path& directory,
                   std::string& error);
bool capture_ending(const content::Catalog& catalog, const std::filesystem::path& directory,
                    std::string& error);

} // namespace sml::capture
