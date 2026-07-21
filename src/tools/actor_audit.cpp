#include "content/catalog.hpp"

#include <cstdio>
#include <filesystem>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: sml-modern-actor-audit <rev-a-rom>\n");
        return 2;
    }
    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::string error;
    if (!sml::content::load_rom(std::filesystem::path(argv[1]), rom, error) ||
        !sml::content::extract_catalog(rom, catalog, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }

    // This report is intentionally derived from semantic catalog objects. It
    // audits all direct, parented, and transformed actor contexts without
    // publishing private disassembly addresses in the modern repository.
    for (const sml::content::ActorDefinition& actor : catalog.actors) {
        std::printf("%02X direct=", static_cast<unsigned>(actor.id));
        bool any = false;
        for (const sml::content::Level& level : catalog.levels) {
            for (const sml::content::SpawnRecord& spawn : level.spawns) {
                if (spawn.actor_id != actor.id)
                    continue;
                std::printf("%sL%u:R%u%s", any ? "," : "", static_cast<unsigned>(level.index),
                            static_cast<unsigned>(spawn.id.record), spawn.expert_only ? "E" : "N");
                any = true;
            }
        }
        if (!any)
            std::printf("-");

        std::printf(" parents=");
        any = false;
        for (const sml::content::ActorDefinition& parent : catalog.actors) {
            for (const sml::content::ActorCommand& command : parent.commands) {
                if (command.type != sml::content::ActorCommandType::spawn_actor ||
                    command.value != actor.id) {
                    continue;
                }
                std::printf("%s%02X", any ? "," : "", static_cast<unsigned>(parent.id));
                any = true;
            }
        }
        if (!any)
            std::printf("-");

        std::printf(" transforms=");
        any = false;
        for (const sml::content::ActorDefinition& source : catalog.actors) {
            for (std::size_t hit = 0; hit < source.hit_replacements.size(); ++hit) {
                if (actor.id == 0 || source.hit_replacements[hit] != actor.id)
                    continue;
                std::printf("%s%02X:H%zu", any ? "," : "", static_cast<unsigned>(source.id), hit);
                any = true;
            }
            for (const sml::content::ActorCommand& command : source.commands) {
                if (command.type != sml::content::ActorCommandType::transform ||
                    command.value != actor.id) {
                    continue;
                }
                std::printf("%s%02X:S", any ? "," : "", static_cast<unsigned>(source.id));
                any = true;
            }
        }
        if (!any)
            std::printf("-");

        std::printf(" commands=");
        for (std::size_t index = 0; index < actor.commands.size(); ++index) {
            const sml::content::ActorCommand& command = actor.commands[index];
            std::printf("%s%s:%02X", index == 0 ? "" : ",", sml::content::name(command.type),
                        static_cast<unsigned>(command.value));
        }
        std::printf("\n");
    }
    return 0;
}
