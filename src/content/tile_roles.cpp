#include "content/levels_internal.hpp"

namespace sml::content::level_detail {

bool semisolid(std::size_t world, std::uint8_t tile) {
    switch (world) {
    case 0: return tile == 0x68 || tile == 0x69 || tile == 0x6A || tile == 0x7C;
    case 1: return tile == 0x60 || tile == 0x61 || tile == 0x63 || tile == 0x7C;
    case 2:
    case 3: return tile == 0x7C;
    default: return false;
    }
}

} // namespace sml::content::level_detail

namespace sml::content {

BlockContent classify_block_content(std::uint8_t code) {
    switch (code) {
    case 0x28: return BlockContent::power_up;
    case 0x2A: return BlockContent::extra_life;
    case 0x2C: return BlockContent::star;
    case 0xC0: return BlockContent::multi_coin;
    case 0xF0: return BlockContent::empty;
    case 0x07: return BlockContent::special_actor;
    default: return BlockContent::unknown;
    }
}

TileRole classify_tile(std::size_t world_index, std::uint8_t tile) {
    switch (tile) {
    case 0x5F: return TileRole::hidden_block;
    case 0xF4: return TileRole::collectible;
    case 0xED: return TileRole::spike;
    case 0x70:
    case 0x77: return TileRole::pipe_candidate;
    case 0xE1: return TileRole::boss_switch;
    case 0x7F:
    case 0x80:
    case 0x81:
    case 0x82: return TileRole::block;
    default: break;
    }
    if (tile < 0x60)
        return TileRole::passable;
    if (level_detail::semisolid(world_index, tile))
        return TileRole::semisolid;
    return TileRole::solid;
}

const char* name(BlockContent content) {
    switch (content) {
    case BlockContent::power_up: return "power-up";
    case BlockContent::extra_life: return "extra life";
    case BlockContent::star: return "star";
    case BlockContent::multi_coin: return "multi-coin";
    case BlockContent::empty: return "empty";
    case BlockContent::special_actor: return "special actor";
    case BlockContent::unknown: return "unknown";
    }
    return "unknown";
}

const char* name(TileRole role) {
    switch (role) {
    case TileRole::passable: return "passable";
    case TileRole::solid: return "solid";
    case TileRole::semisolid: return "semisolid";
    case TileRole::hidden_block: return "hidden block";
    case TileRole::collectible: return "collectible";
    case TileRole::spike: return "spike";
    case TileRole::pipe_candidate: return "pipe candidate";
    case TileRole::boss_switch: return "boss switch";
    case TileRole::block: return "block";
    }
    return "unknown";
}

} // namespace sml::content
