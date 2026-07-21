#pragma once

#include "content/catalog.hpp"
#include "content/rom.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace sml::content {

struct AuditEntry {
    std::string id;
    std::size_t referenced_bytes{};
};

struct CatalogAudit {
    std::vector<AuditEntry> entries;
    std::size_t referenced_bytes{};
    std::size_t unique_rom_bytes{};
};

bool audit_catalog(const Rom& rom, const Catalog& catalog, CatalogAudit& result,
                   std::string& error);

} // namespace sml::content
