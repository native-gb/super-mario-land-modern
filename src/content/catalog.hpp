#pragma once

#include "content/actors.hpp"
#include "content/audio.hpp"
#include "content/demos.hpp"
#include "content/graphics.hpp"
#include "content/levels.hpp"
#include "content/presentation.hpp"
#include "content/rom.hpp"

#include <string>

namespace sml::content {

struct Catalog {
    std::string rom_sha1;
    std::string rom_sha256;
    Campaign levels;
    Level title;
    Level hangar;
    ActorCatalog actors;
    Provenance actor_source;
    GraphicsCatalog graphics;
    DemoCatalog demos;
    AudioCatalog audio;
    PresentationCatalog presentation;
};

bool extract_catalog(const Rom& rom, Catalog& result, std::string& error);

} // namespace sml::content
