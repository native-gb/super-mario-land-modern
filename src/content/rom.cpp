#include "content/rom.hpp"

#include "content/hash.hpp"

#include <fstream>
#include <sstream>

namespace sml::content {
namespace {

constexpr std::size_t header_size = 0x150;
constexpr std::size_t maximum_cartridge_size = 16U * 1024U * 1024U;

std::string read_title(std::span<const std::uint8_t> bytes) {
    std::string title;
    for (std::size_t offset = 0x134; offset <= 0x143; ++offset) {
        const std::uint8_t value = bytes[offset];
        if (value < 0x20 || value > 0x7E)
            break;
        title.push_back(static_cast<char>(value));
    }
    return title;
}

std::uint8_t header_checksum(std::span<const std::uint8_t> bytes) {
    std::uint8_t checksum = 0;
    for (std::size_t offset = 0x134; offset < 0x14D; ++offset)
        checksum = static_cast<std::uint8_t>(checksum - bytes[offset] - 1U);
    return checksum;
}

std::uint16_t global_checksum(std::span<const std::uint8_t> bytes) {
    std::uint32_t checksum = 0;
    for (std::size_t offset = 0; offset < bytes.size(); ++offset) {
        if (offset != 0x14E && offset != 0x14F)
            checksum += bytes[offset];
    }
    return static_cast<std::uint16_t>(checksum & 0xFFFFU);
}

} // namespace

bool Rom::header_checksum_valid() const {
    return stored_header_checksum == computed_header_checksum;
}

bool Rom::global_checksum_valid() const {
    return stored_global_checksum == computed_global_checksum;
}

std::span<const std::uint8_t> Rom::range(std::size_t begin, std::size_t end) const {
    if (begin > end || end > bytes.size())
        return {};
    return std::span<const std::uint8_t>(bytes).subspan(begin, end - begin);
}

bool load_rom(const std::filesystem::path& path, Rom& result, std::string& error) {
    // Read the complete cartridge before interpreting any profile fields so
    // desktop and future browser hosts share one memory decoder.
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        error = "could not open ROM: " + path.string();
        return false;
    }
    const std::streamoff stream_size = file.tellg();
    if (stream_size < static_cast<std::streamoff>(header_size) ||
        stream_size > static_cast<std::streamoff>(maximum_cartridge_size)) {
        error = "file is not a supported Game Boy ROM size";
        return false;
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(stream_size));
    file.seekg(0, std::ios::beg);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(stream_size));
    if (!file) {
        error = "could not read ROM: " + path.string();
        return false;
    }
    if (!load_rom(bytes, result, error))
        return false;
    result.path = path;
    return true;
}

bool load_rom(std::span<const std::uint8_t> bytes, Rom& result, std::string& error) {
    error.clear();
    if (bytes.size() < header_size || bytes.size() > maximum_cartridge_size) {
        error = "data is not a supported Game Boy ROM size";
        return false;
    }

    // Own bytes and publish all identity fields required before any content
    // decoder is allowed to use fixed cartridge offsets.
    Rom loaded;
    loaded.bytes.assign(bytes.begin(), bytes.end());
    loaded.sha1_digest = sha1(loaded.bytes);
    loaded.sha256_digest = sha256(loaded.bytes);
    loaded.title = read_title(loaded.bytes);
    loaded.cartridge_type = loaded.bytes[0x147];
    loaded.rom_size_code = loaded.bytes[0x148];
    loaded.ram_size_code = loaded.bytes[0x149];
    loaded.destination_code = loaded.bytes[0x14A];
    loaded.licensee_code = loaded.bytes[0x14B];
    loaded.revision = loaded.bytes[0x14C];
    loaded.stored_header_checksum = loaded.bytes[0x14D];
    loaded.computed_header_checksum = header_checksum(loaded.bytes);
    loaded.stored_global_checksum = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(loaded.bytes[0x14E]) << 8U) | loaded.bytes[0x14F]);
    loaded.computed_global_checksum = global_checksum(loaded.bytes);
    result = std::move(loaded);
    return true;
}

bool validate_supported(const Rom& rom, std::string& error) {
    // Report actionable cartridge metadata failures before strict content
    // digests, whose offsets are meaningful only for the exact Rev A profile.
    error.clear();
    if (rom.bytes.size() != supported_rom_size) {
        error = "unsupported ROM size: expected 65536 bytes, received " +
                std::to_string(rom.bytes.size());
        return false;
    }
    if (rom.title != supported_rom_title) {
        error = "unsupported ROM title: expected SUPER MARIOLAND, received " + rom.title;
        return false;
    }
    if (rom.revision != 1U) {
        error = "unsupported ROM revision: expected 1, received " + std::to_string(rom.revision);
        return false;
    }
    if (rom.bytes[0x143] != 0 || rom.bytes[0x146] != 0 || rom.cartridge_type != 0x01 ||
        rom.rom_size_code != 0x01 || rom.ram_size_code != 0 || rom.destination_code != 0 ||
        rom.licensee_code != 0x01) {
        error = "unsupported Super Mario Land cartridge metadata";
        return false;
    }
    if (!rom.header_checksum_valid()) {
        error = "ROM header checksum is invalid";
        return false;
    }
    if (!rom.global_checksum_valid()) {
        error = "ROM global checksum is invalid";
        return false;
    }
    if (rom.sha1_digest != supported_sha1) {
        error = "unsupported ROM SHA-1: expected " + std::string(supported_sha1) + ", received " +
                rom.sha1_digest;
        return false;
    }
    if (rom.sha256_digest != supported_sha256) {
        error = "unsupported ROM SHA-256: expected " + std::string(supported_sha256) +
                ", received " + rom.sha256_digest;
        return false;
    }
    return true;
}

bool is_supported(const Rom& rom) {
    std::string error;
    return validate_supported(rom, error);
}

std::string describe(const Rom& rom) {
    std::ostringstream text;
    text << rom.title << " rev " << static_cast<unsigned int>(rom.revision) << ", "
         << rom.bytes.size() << " bytes, SHA-1 " << rom.sha1_digest << ", SHA-256 "
         << rom.sha256_digest << ", header checksum "
         << (rom.header_checksum_valid() ? "ok" : "BAD") << ", global checksum "
         << (rom.global_checksum_valid() ? "ok" : "BAD");
    return text.str();
}

} // namespace sml::content
