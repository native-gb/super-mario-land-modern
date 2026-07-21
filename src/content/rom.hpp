#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sml::content {

inline constexpr std::size_t supported_rom_size = 64U * 1024U;
inline constexpr std::string_view supported_rom_title = "SUPER MARIOLAND";
inline constexpr std::string_view supported_sha1 = "418203621b887caa090215d97e3f509b79affd3e";
inline constexpr std::string_view supported_sha256 =
    "49fbd2f61f953d5ef28cab73e357e524c3009ad19fcf30f6a9ee0ae273be41dc";

struct Rom {
    std::filesystem::path path;
    std::vector<std::uint8_t> bytes;
    std::string sha1_digest;
    std::string sha256_digest;
    std::string title;
    std::uint8_t cartridge_type{};
    std::uint8_t rom_size_code{};
    std::uint8_t ram_size_code{};
    std::uint8_t destination_code{};
    std::uint8_t licensee_code{};
    std::uint8_t revision{};
    std::uint8_t stored_header_checksum{};
    std::uint8_t computed_header_checksum{};
    std::uint16_t stored_global_checksum{};
    std::uint16_t computed_global_checksum{};

    bool header_checksum_valid() const;
    bool global_checksum_valid() const;
    std::span<const std::uint8_t> range(std::size_t begin, std::size_t end) const;
};

bool load_rom(const std::filesystem::path& path, Rom& result, std::string& error);
bool load_rom(std::span<const std::uint8_t> bytes, Rom& result, std::string& error);
bool validate_supported(const Rom& rom, std::string& error);
bool is_supported(const Rom& rom);
std::string describe(const Rom& rom);

} // namespace sml::content
