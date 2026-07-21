#pragma once

#include <filesystem>
#include <string>

namespace sml::storage {

bool replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination,
                  std::string& error);

} // namespace sml::storage
