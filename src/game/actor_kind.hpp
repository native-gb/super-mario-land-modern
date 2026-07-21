#pragma once

#include <cstddef>
#include <cstdint>

namespace sml {

// Actor identity is semantic inside gameplay. Raw bytes are converted at the
// content boundary; unnamed cartridge records retain a stable explicit label.
enum class ActorKind : std::uint8_t {
    chibibo = 0x00,
    chibibo_stomped = 0x01,
    pakkun_flower = 0x02,
    ganchan_support = 0x03,
    nokobon = 0x04,
    nokobon_bomb = 0x05,
    genkotsu = 0x06,
    platform_source = 0x07,
    king_totomesu = 0x08,
    pompon_flower = 0x09,
    horizontal_platform = 0x0A,
    vertical_platform = 0x0B,
    falling_slab = 0x0C,
    unknown_0d = 0x0D,
    kumo = 0x0E,
    kumo_stomped = 0x0F,
    honen = 0x10,
    unknown_11 = 0x11,
    unknown_12 = 0x12,
    lift = 0x13,
    ascending_lift = 0x14,
    unknown_15 = 0x15,
    mekabon = 0x16,
    mekabon_head = 0x17,
    mekabon_body = 0x18,
    unknown_19 = 0x19,
    dragonzamasu = 0x1A,
    unknown_1b = 0x1B,
    mekabon_stomped = 0x1C,
    yurarin = 0x1D,
    fire_breath = 0x1E,
    unknown_1f = 0x1F,
    gunion = 0x20,
    gunion_explosion = 0x21,
    gunion_fireball = 0x22,
    fireball = 0x23,
    yurarin_boo = 0x24,
    suu = 0x25,
    unknown_26 = 0x26,
    explosion = 0x27,
    mushroom_emerging = 0x28,
    mushroom = 0x29,
    heart_emerging = 0x2A,
    heart = 0x2B,
    star_emerging = 0x2C,
    flower_growing = 0x2D,
    flower = 0x2E,
    torion_launcher = 0x2F,
    torion = 0x30,
    tokotoko = 0x31,
    hiyoihoi = 0x32,
    unknown_33 = 0x33,
    star = 0x34,
    falling_spike = 0x35,
    drop_block = 0x36,
    falling_drop_block = 0x37,
    diagonal_platform_ne = 0x38,
    diagonal_platform_nw = 0x39,
    small_vertical_platform = 0x3A,
    small_horizontal_platform = 0x3B,
    batadon = 0x3C,
    batadon_stomped = 0x3D,
    unknown_3e = 0x3E,
    gao_or_nyololin = 0x3F,
    gao_or_tokotoko_stomped = 0x40,
    unknown_41 = 0x41,
    bunbun = 0x42,
    bunbun_stomped = 0x43,
    unknown_44 = 0x44,
    arrow = 0x45,
    unknown_46 = 0x46,
    ganchan = 0x47,
    tamao = 0x48,
    pipe_cannon = 0x49,
    pipe_cannon_shot = 0x4A,
    gira = 0x4B,
    unknown_4c = 0x4C,
    unknown_4d = 0x4D,
    unknown_4e = 0x4E,
    defeated_boss = 0x4F,
    unknown_50 = 0x50,
    pompon_spore = 0x51,
    roketon = 0x52,
    chicken = 0x53,
    roto_disc = 0x54,
    reverse_pakkun_flower = 0x55,
    pionpi = 0x56,
    pionpi_stomped = 0x57,
    dragonzamasu_fire = 0x58,
    chikako = 0x59,
    diagonal_gira = 0x5A,
    tatanga_rising = 0x5B,
    cannonball = 0x5C,
    small_cannonball_a = 0x5D,
    small_cannonball_b = 0x5E,
    small_cannonball_c = 0x5F,
    tatanga = 0x60,
    biokinton = 0x61,
    tatanga_positioning = 0x62,
};

inline constexpr std::size_t actor_kind_count = 0x63;
inline constexpr std::uint8_t invalid_actor_id = 0xFF;

constexpr std::uint8_t actor_id(ActorKind kind) {
    return static_cast<std::uint8_t>(kind);
}

constexpr std::size_t actor_index(ActorKind kind) {
    return static_cast<std::size_t>(actor_id(kind));
}

constexpr ActorKind actor_kind(std::uint8_t id) {
    return static_cast<ActorKind>(id);
}

const char* name(ActorKind kind);

} // namespace sml
