#include "content/catalog.hpp"

#include <utility>

namespace sml::content {

bool extract_catalog(const Rom& rom, Catalog& result, std::string& error) {
    // Fixed content addresses become valid only after the complete cartridge
    // profile is proven. No partial catalog escapes a failed decoder.
    if (!validate_supported(rom, error))
        return false;

    Catalog decoded;
    decoded.rom_sha1 = rom.sha1_digest;
    decoded.rom_sha256 = rom.sha256_digest;
    if (!decode_campaign(rom, decoded.levels, error) || !decode_title(rom, decoded.title, error) ||
        !decode_hangar(rom, decoded.hangar, error) ||
        !decode_actors(rom, decoded.actors, decoded.actor_source, error) ||
        !decode_graphics(rom, decoded.graphics, error) ||
        !decode_demos(rom, decoded.demos, error) || !decode_audio(rom, decoded.audio, error) ||
        !decode_presentation(rom, decoded.title, decoded.hangar, decoded.presentation, error)) {
        return false;
    }

    result = std::move(decoded);
    error.clear();
    return true;
}

} // namespace sml::content
