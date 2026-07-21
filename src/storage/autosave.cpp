#include "storage/autosave.hpp"

#include "game/session.hpp"

#include <cstdio>

namespace sml::storage {

void autosave(SettingsAutosave& store, const settings::Settings& current) {
    if (!store.enabled || store.failed || current == store.saved)
        return;
    if (settings::save(store.path, current, store.error)) {
        store.saved = current;
        return;
    }

    store.failed = true;
    std::fprintf(stderr, "could not autosave settings: %s\n", store.error.c_str());
}

void autosave(CampaignAutosave& store, CampaignProgress& current) {
    if (!store.enabled || store.failed || current == store.saved)
        return;
    if (merge_and_save_campaign(store.path, current, store.error)) {
        store.saved = current;
        return;
    }

    store.failed = true;
    std::fprintf(stderr, "could not autosave campaign progress: %s\n", store.error.c_str());
}

void autosave(CampaignAutosave& store, sml::Session& session) {
    CampaignProgress current{
        .top_score = session.top_score,
        .wins = session.wins,
    };
    autosave(store, current);
    session.top_score = current.top_score;
    session.wins = current.wins;
}

bool save_final(SettingsAutosave& store, const settings::Settings& current) {
    if (!store.enabled)
        return true;
    if (settings::save(store.path, current, store.error)) {
        store.saved = current;
        return true;
    }

    std::fprintf(stderr, "could not save settings: %s\n", store.error.c_str());
    return false;
}

} // namespace sml::storage
