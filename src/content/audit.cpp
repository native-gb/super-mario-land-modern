#include "content/audit.hpp"

#include <utility>

namespace sml::content {
namespace {

bool add(const Rom& rom, const Provenance& source, std::vector<bool>& covered, CatalogAudit& audit,
         std::string& error) {
    if (source.id.empty() || source.decoder.empty()) {
        error = "content provenance has an empty identity or decoder";
        return false;
    }
    if (!source.validated || source.expected_count != source.decoded_count) {
        error = source.id + " has an unvalidated decoded count";
        return false;
    }
    std::size_t bytes = 0;
    for (const RomSpan span : source.spans) {
        if (span.begin > span.end || span.end > rom.bytes.size()) {
            error = source.id + " contains an out-of-bounds ROM span";
            return false;
        }
        bytes += span.end - span.begin;
        for (std::size_t offset = span.begin; offset < span.end; ++offset)
            covered[offset] = true;
    }
    audit.entries.push_back({source.id, bytes});
    audit.referenced_bytes += bytes;
    return true;
}

} // namespace

bool audit_catalog(const Rom& rom, const Catalog& catalog, CatalogAudit& result,
                   std::string& error) {
    CatalogAudit audit;
    std::vector<bool> covered(rom.bytes.size());
    const auto record = [&](const Provenance& source) {
        return add(rom, source, covered, audit, error);
    };

    for (const Level& level : catalog.levels) {
        if (!record(level.terrain_source) || !record(level.spawn_source) ||
            !record(level.item_source) || !record(level.warp_source) ||
            !record(level.navigation_source))
            return false;
        for (const AuxiliaryRoom& room : level.rooms) {
            if (!record(room.source))
                return false;
        }
    }
    if (!record(catalog.title.terrain_source) || !record(catalog.hangar.terrain_source) ||
        !record(catalog.actor_source))
        return false;
    for (const ActorDefinition& actor : catalog.actors) {
        if (!record(actor.source))
            return false;
    }

    if (!record(catalog.graphics.title.source) ||
        !record(catalog.graphics.title_expert_cursor_source))
        return false;
    for (const WorldGraphics& world : catalog.graphics.worlds) {
        if (!record(world.source))
            return false;
    }
    for (const DirectedMetasprite& sprite : catalog.graphics.enemy_sprites) {
        if (!record(sprite.left.source) || !record(sprite.right.source))
            return false;
    }
    for (const DirectedMetasprite& sprite : catalog.graphics.player_sprites) {
        if (!record(sprite.left.source) || !record(sprite.right.source))
            return false;
    }

    for (const Demo& demo : catalog.demos) {
        if (!record(demo.source))
            return false;
    }
    for (const Song& song : catalog.audio.songs) {
        if (!record(song.source))
            return false;
        for (const MusicChannel& channel : song.channels) {
            if (channel.list_address >= 0x4000U && !record(channel.source))
                return false;
            for (const MusicSection& section : channel.sections) {
                if (!record(section.source))
                    return false;
            }
        }
    }
    for (const EffectDefinition& effect : catalog.audio.square_effects) {
        if (!record(effect.source))
            return false;
    }
    for (const EffectDefinition& effect : catalog.audio.noise_effects) {
        if (!record(effect.source))
            return false;
    }
    if (!record(catalog.audio.wave_effect.source) || !record(catalog.audio.shared_source) ||
        !record(catalog.presentation.source) || !record(catalog.presentation.title_body.source) ||
        !record(catalog.presentation.title_header.source) ||
        !record(catalog.presentation.gameplay_hud.source) ||
        !record(catalog.presentation.bonus.source) || !record(catalog.presentation.pause.source) ||
        !record(catalog.presentation.game_over.source) ||
        !record(catalog.presentation.time_up.source) ||
        !record(catalog.presentation.ending_hangar.source) ||
        !record(catalog.presentation.bonus_sprites.source) ||
        !record(catalog.presentation.ending.source)) {
        return false;
    }

    for (const bool byte_covered : covered)
        audit.unique_rom_bytes += byte_covered ? 1U : 0U;
    result = std::move(audit);
    error.clear();
    return true;
}

} // namespace sml::content
