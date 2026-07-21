#include "storage/atomic_file.hpp"

namespace sml::storage {

bool replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination,
                  std::string& error) {
    // POSIX replacement is atomic. Platforms that reject replacement first
    // move the old file aside so a failed second rename remains recoverable.
    std::error_code filesystem_error;
    std::filesystem::rename(temporary, destination, filesystem_error);
    if (!filesystem_error)
        return true;
    if (!std::filesystem::exists(destination)) {
        error = filesystem_error.message();
        return false;
    }

    const std::filesystem::path backup = destination.string() + ".bak";
    filesystem_error.clear();
    std::filesystem::remove(backup, filesystem_error);
    filesystem_error.clear();
    std::filesystem::rename(destination, backup, filesystem_error);
    if (filesystem_error) {
        error = filesystem_error.message();
        return false;
    }
    std::filesystem::rename(temporary, destination, filesystem_error);
    if (filesystem_error) {
        error = filesystem_error.message();
        std::error_code restore_error;
        std::filesystem::rename(backup, destination, restore_error);
        if (restore_error)
            error += "; backup remains at " + backup.string();
        return false;
    }
    std::filesystem::remove(backup, filesystem_error);
    return true;
}

} // namespace sml::storage
