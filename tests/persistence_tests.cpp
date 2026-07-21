#include "storage/campaign.hpp"
#include "test_assert.hpp"

#include <filesystem>
#include <fstream>

namespace {

std::filesystem::path temporary(const char* name) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "sml-modern-persistence-tests";
    std::error_code ignored;
    std::filesystem::create_directories(root, ignored);
    return root / name;
}

void round_trip_campaign_progress() {
    const std::filesystem::path path = temporary("round-trip.cfg");
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    const sml::storage::CampaignProgress expected{.top_score = 654'321, .wins = 2};
    std::string error;
    assert(sml::storage::save_campaign(path, expected, error));
    sml::storage::CampaignProgress actual;
    assert(sml::storage::load_campaign(path, actual, error));
    assert(actual == expected);
    std::filesystem::remove(path, ignored);
}

void merge_never_loses_progress() {
    const std::filesystem::path path = temporary("merge.cfg");
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::string error;
    assert(sml::storage::save_campaign(path, {.top_score = 900'000, .wins = 1}, error));
    sml::storage::CampaignProgress stale{.top_score = 100'000, .wins = 3};
    assert(sml::storage::merge_and_save_campaign(path, stale, error));
    assert(stale == (sml::storage::CampaignProgress{.top_score = 900'000, .wins = 3}));
    std::filesystem::remove(path, ignored);
}

void malformed_progress_does_not_partially_apply() {
    const std::filesystem::path path = temporary("malformed.cfg");
    {
        std::ofstream output(path);
        output << "native-gb-sml-campaign 1\ntop_score=123\n";
    }
    const sml::storage::CampaignProgress expected{.top_score = 456, .wins = 2};
    sml::storage::CampaignProgress actual = expected;
    std::string error;
    assert(!sml::storage::load_campaign(path, actual, error));
    assert(actual == expected);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

} // namespace

int main() {
    round_trip_campaign_progress();
    merge_never_loses_progress();
    malformed_progress_does_not_partially_apply();
    return 0;
}
