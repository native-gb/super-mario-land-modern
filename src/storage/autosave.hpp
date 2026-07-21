#pragma once

#include "settings.hpp"
#include "storage/campaign.hpp"

#include <filesystem>
#include <string>

namespace sml {
struct Session;
}

namespace sml::storage {

struct SettingsAutosave {
    std::filesystem::path path;
    settings::Settings saved;
    std::string error;
    bool enabled{};
    bool failed{};
};

struct CampaignAutosave {
    std::filesystem::path path;
    CampaignProgress saved;
    std::string error;
    bool enabled{};
    bool failed{};
};

void autosave(SettingsAutosave& store, const settings::Settings& current);
void autosave(CampaignAutosave& store, CampaignProgress& current);
void autosave(CampaignAutosave& store, sml::Session& session);
bool save_final(SettingsAutosave& store, const settings::Settings& current);

} // namespace sml::storage
