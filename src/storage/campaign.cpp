#include "storage/campaign.hpp"

#include "storage/atomic_file.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <string_view>

namespace sml::storage {
namespace {

constexpr std::string_view header = "native-gb-sml-campaign 1";

template <typename Number> bool parse_number(std::string_view text, Number& value) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

} // namespace

bool load_campaign(const std::filesystem::path& path, CampaignProgress& progress,
                   std::string& error) {
    error.clear();
    std::ifstream input(path);
    if (!input)
        return !std::filesystem::exists(path);

    std::string line;
    if (!std::getline(input, line) || line != header) {
        error = "unsupported campaign progress schema";
        return false;
    }
    CampaignProgress loaded;
    bool found_score = false;
    bool found_wins = false;
    int line_number = 1;
    while (std::getline(input, line)) {
        ++line_number;
        if (line.empty() || line.front() == '#')
            continue;
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) {
            error = "invalid campaign progress on line " + std::to_string(line_number);
            return false;
        }
        const std::string_view key = std::string_view(line).substr(0, separator);
        const std::string_view value = std::string_view(line).substr(separator + 1U);
        if (key == "top_score" && !found_score) {
            found_score = parse_number(value, loaded.top_score) && loaded.top_score <= 999'999U;
            if (!found_score) {
                error = "invalid top score on line " + std::to_string(line_number);
                return false;
            }
        } else if (key == "wins" && !found_wins) {
            unsigned wins = 0;
            found_wins = parse_number(value, wins) && wins <= 255U;
            if (!found_wins) {
                error = "invalid win count on line " + std::to_string(line_number);
                return false;
            }
            loaded.wins = static_cast<std::uint8_t>(wins);
        } else {
            error = "invalid campaign progress on line " + std::to_string(line_number);
            return false;
        }
    }
    if (!found_score || !found_wins) {
        error = "campaign progress is incomplete";
        return false;
    }
    progress = loaded;
    return true;
}

bool save_campaign(const std::filesystem::path& path, const CampaignProgress& progress,
                   std::string& error) {
    error.clear();
    std::error_code filesystem_error;
    std::filesystem::create_directories(path.parent_path(), filesystem_error);
    if (filesystem_error) {
        error = filesystem_error.message();
        return false;
    }
    const std::filesystem::path temporary = path.string() + ".tmp";
    std::ofstream output(temporary, std::ios::trunc);
    if (!output) {
        error = "could not create campaign progress file";
        return false;
    }
    output << header << '\n'
           << "top_score=" << progress.top_score << '\n'
           << "wins=" << static_cast<unsigned>(progress.wins) << '\n';
    output.close();
    if (!output) {
        error = "could not finish campaign progress file";
        return false;
    }
    return replace_file(temporary, path, error);
}

bool merge_and_save_campaign(const std::filesystem::path& path, CampaignProgress& progress,
                             std::string& error) {
    // A later-exiting process cannot erase a score or unlock earned by another
    // process while both were open.
    CampaignProgress stored;
    if (!load_campaign(path, stored, error))
        return false;
    progress.top_score = std::max(progress.top_score, stored.top_score);
    progress.wins = std::max(progress.wins, stored.wins);
    return save_campaign(path, progress, error);
}

} // namespace sml::storage
