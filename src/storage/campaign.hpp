#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace sml::storage {

struct CampaignProgress {
    std::uint32_t top_score{};
    std::uint8_t wins{};

    bool operator==(const CampaignProgress&) const = default;
};

bool load_campaign(const std::filesystem::path& path, CampaignProgress& progress,
                   std::string& error);
bool save_campaign(const std::filesystem::path& path, const CampaignProgress& progress,
                   std::string& error);
bool merge_and_save_campaign(const std::filesystem::path& path, CampaignProgress& progress,
                             std::string& error);

} // namespace sml::storage
