#include "actor_fixtures.hpp"
#include "content/audit.hpp"
#include "content/catalog.hpp"
#include "content/game_resources.hpp"
#include "content/hash.hpp"
#include "content/provenance.hpp"
#include "content/rom.hpp"
#include "game/state.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (condition)
        return;
    std::fprintf(stderr, "FAIL: %s\n", message.c_str());
    ++failures;
}

sml::content::Rom supported_profile() {
    using namespace sml::content;
    Rom rom;
    rom.bytes.resize(supported_rom_size);
    rom.title = std::string(supported_rom_title);
    rom.sha1_digest = std::string(supported_sha1);
    rom.sha256_digest = std::string(supported_sha256);
    rom.cartridge_type = 0x01;
    rom.rom_size_code = 0x01;
    rom.ram_size_code = 0;
    rom.destination_code = 0;
    rom.licensee_code = 0x01;
    rom.revision = 1;
    rom.bytes[0x143] = 0;
    rom.bytes[0x146] = 0;
    rom.stored_header_checksum = 0x9D;
    rom.computed_header_checksum = 0x9D;
    rom.stored_global_checksum = 0x5ECF;
    rom.computed_global_checksum = 0x5ECF;
    return rom;
}

void test_hashes() {
    constexpr std::array<std::uint8_t, 3> abc{{'a', 'b', 'c'}};
    expect(sml::content::sha1(abc) == "a9993e364706816aba3e25717850c26c9cd0d89d",
           "SHA-1 matches the standard abc vector");
    expect(sml::content::sha256(abc) ==
               "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
           "SHA-256 matches the standard abc vector");
    expect(sml::content::sha1({}) == "da39a3ee5e6b4b0d3255bfef95601890afd80709",
           "SHA-1 matches the empty-message vector");
    expect(sml::content::sha256({}) ==
               "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
           "SHA-256 matches the empty-message vector");
}

void test_profile_validation_errors() {
    using namespace sml::content;
    const Rom rom = supported_profile();
    std::string error;
    expect(validate_supported(rom, error), "the exact supported profile validates");

    Rom changed = rom;
    changed.bytes.pop_back();
    expect(!validate_supported(changed, error) && error.find("size") != std::string::npos,
           "wrong size reports an actionable mismatch");
    changed = rom;
    changed.title = "NOT MARIO";
    expect(!validate_supported(changed, error) && error.find("title") != std::string::npos,
           "wrong title reports an actionable mismatch");
    changed = rom;
    changed.revision = 0;
    expect(!validate_supported(changed, error) && error.find("revision") != std::string::npos,
           "wrong revision is identified explicitly");
    changed = rom;
    changed.cartridge_type = 0;
    expect(!validate_supported(changed, error) && error.find("metadata") != std::string::npos,
           "wrong cartridge metadata is identified explicitly");
    changed = rom;
    changed.computed_header_checksum ^= 1U;
    expect(!validate_supported(changed, error) &&
               error.find("header checksum") != std::string::npos,
           "bad header checksum is identified explicitly");
    changed = rom;
    changed.computed_global_checksum ^= 1U;
    expect(!validate_supported(changed, error) &&
               error.find("global checksum") != std::string::npos,
           "bad global checksum is identified explicitly");
    changed = rom;
    changed.sha1_digest.front() = '0';
    expect(!validate_supported(changed, error) && error.find("SHA-1") != std::string::npos,
           "wrong SHA-1 is identified explicitly");
    changed = rom;
    changed.sha256_digest.front() = '0';
    expect(!validate_supported(changed, error) && error.find("SHA-256") != std::string::npos,
           "wrong SHA-256 is identified explicitly");
}

void test_range_and_provenance() {
    using namespace sml::content;
    Rom rom;
    rom.bytes = {0, 1, 2, 3};
    expect(
        std::ranges::equal(rom.range(1, 3), std::span<const std::uint8_t>(rom.bytes).subspan(1, 2)),
        "valid ROM ranges are exact half-open spans");
    expect(rom.range(3, 2).empty() && rom.range(0, 5).empty(),
           "invalid ROM ranges are rejected safely");

    const Provenance source = provenance("test", RomSpan{1, 3}, "identity", 2, 2);
    expect(source.validated && source.byte_count() == 2 && source.spans.size() == 1,
           "provenance records validated counts and exact source bytes");
}

#ifdef SML_MODERN_TEST_ROM
bool same_entity_state(const sml::Entity& left, const sml::Entity& right) {
    return left.id == right.id && left.spawn == right.spawn && left.actor == right.actor &&
           left.lifecycle == right.lifecycle && left.position == right.position &&
           left.velocity == right.velocity && left.health == right.health &&
           left.reward == right.reward && left.movement == right.movement &&
           left.bounds == right.bounds && left.speed == right.speed &&
           left.moving_right == right.moving_right && left.moving_down == right.moving_down &&
           left.frame == right.frame && left.command == right.command &&
           left.duration == right.duration && left.motion_phase == right.motion_phase &&
           left.motion_interval == right.motion_interval &&
           left.jump_patrol_step == right.jump_patrol_step &&
           left.behavior_timer == right.behavior_timer &&
           left.entrance_ticks == right.entrance_ticks && left.parent == right.parent &&
           left.facing_right == right.facing_right && left.carrying_player == right.carrying_player;
}

bool same_expanded_gameplay(const sml::GameState& left, const sml::GameState& right) {
    const bool same_session =
        left.phase == right.phase && left.session.level == right.session.level &&
        left.session.lives == right.session.lives && left.session.coins == right.session.coins &&
        left.session.score == right.session.score && left.session.time == right.session.time &&
        left.session.timer_divider == right.session.timer_divider &&
        left.session.timer_warning == right.session.timer_warning;
    const bool same_player =
        left.player.position == right.player.position &&
        left.player.velocity == right.player.velocity && left.player.form == right.player.form &&
        left.player.jump == right.player.jump &&
        left.player.power_transition == right.player.power_transition &&
        left.player.power_transition_ticks == right.player.power_transition_ticks &&
        left.player.momentum == right.player.momentum && left.player.body == right.player.body &&
        left.player.pose == right.player.pose;
    return same_session && same_player &&
           left.entities.entities.size() == right.entities.entities.size() &&
           std::ranges::equal(left.entities.entities, right.entities.entities, same_entity_state);
}

void test_supported_rom() {
    using namespace sml::content;
    Rom rom;
    std::string error;
    expect(load_rom(SML_MODERN_TEST_ROM, rom, error), "the supported Rev A ROM loads");
    if (rom.bytes.empty())
        return;

    expect(validate_supported(rom, error), "the exact Rev A cartridge is accepted");
    expect(rom.sha1_digest == supported_sha1 && rom.sha256_digest == supported_sha256,
           "both full-cartridge digests match the supported profile");
    expect(rom.title == supported_rom_title && rom.revision == 1,
           "title and revision decode from the cartridge header");
    expect(rom.cartridge_type == 0x01 && rom.rom_size_code == 0x01,
           "the cartridge declares MBC1 and 64 KiB ROM");
    expect(rom.header_checksum_valid() && rom.global_checksum_valid(),
           "both cartridge checksums validate");
    expect(describe(rom).find(std::string(supported_sha256)) != std::string::npos,
           "the cartridge description includes the strong content digest");

    Catalog catalog;
    const bool extracted = extract_catalog(rom, catalog, error);
    expect(extracted, "the supported cartridge extracts into one immutable authored catalog");
    if (!extracted) {
        std::fprintf(stderr, "catalog error: %s\n", error.c_str());
        return;
    }

    std::size_t spawn_count = 0;
    std::size_t item_count = 0;
    std::size_t special_actor_count = 0;
    std::size_t warp_count = 0;
    std::size_t room_route_count = 0;
    for (std::size_t index = 0; index < catalog.levels.size(); ++index) {
        const Level& level = catalog.levels[index];
        expect(level.index == index && level.world == index / 3U + 1U,
               "campaign levels retain semantic indices and worlds");
        expect(!level.columns.empty() && level.columns.size() % columns_per_screen == 0,
               "every campaign level contains complete decoded screens");
        expect(level.terrain_source.validated && level.spawn_source.validated &&
                   level.item_source.validated && level.warp_source.validated &&
                   level.navigation_source.validated,
               "every level content stream publishes validated provenance");
        expect(level.checkpoints.front().world_x == 0 && level.checkpoints.back().world_x == 3200 &&
                   !level.goals.empty() && level.goals.front().kind == GoalKind::level_boundary,
               "each level publishes checkpoint anchors and explicit completion goals");
        for (std::size_t record = 0; record < level.spawns.size(); ++record) {
            expect(level.spawns[record].id == SpawnId{static_cast<std::uint8_t>(index),
                                                      static_cast<std::uint16_t>(record)},
                   "every authored spawn has a stable level/record identity");
        }
        for (const BlockItem& item : level.items) {
            expect(item.content != BlockContent::unknown,
                   "every decoded block-content code has a runtime meaning");
            if (item.content == BlockContent::special_actor)
                ++special_actor_count;
        }
        spawn_count += level.spawns.size();
        item_count += level.items.size();
        warp_count += level.warps.size();
        for (const AuxiliaryRoom& room : level.rooms) {
            expect(room.columns.size() == columns_per_screen + 1U && room.source.validated,
                   "each auxiliary room includes one screen and collision lookahead");
            room_route_count += room.route_indices.size();
        }
    }
    expect(spawn_count > 0, "the shared catalog contains authored enemy spawns");
    expect(item_count == 75, "all 75 main-level item records are decoded");
    expect(special_actor_count == 3, "both World 1-3 lifts and the World 3-2 lift are cataloged");
    expect(warp_count == 18, "all 18 main-level pipe routes are decoded");
    expect(room_route_count == warp_count,
           "every pipe route resolves to one decoded auxiliary room view");
    const bool has_boss_switch = std::ranges::any_of(catalog.levels, [](const auto& level) {
        return std::ranges::any_of(
            level.goals, [](const auto& goal) { return goal.kind == GoalKind::boss_switch; });
    });
    expect(has_boss_switch, "boss-switch goals are identified from authored terrain");
    expect(catalog.title.columns.size() == columns_per_screen,
           "the title contains one decoded 20-column screen");
    expect(!catalog.hangar.columns.empty() && catalog.actor_source.validated,
           "the ending hangar and complete actor catalog are decoded");
    expect(catalog.actors.size() == 0x63 && catalog.actors[0].commands.size() > 1,
           "all 99 actor definitions contain executable script commands");
    expect(catalog.actors[0].flags == 0x06 && catalog.actors[0].dimensions == 0x11,
           "Chibibo configuration matches the supported cartridge");
    expect(catalog.actors[0].commands[0].type == ActorCommandType::sprite,
           "Chibibo begins with its decoded sprite command");
    expect(catalog.graphics.title.tiles[0].rom_offset == 0x9032 &&
               catalog.graphics.title.tiles[0x30].rom_offset == 0xB91A &&
               catalog.graphics.title.tiles[0x80].rom_offset == 0xBE1A,
           "title tiles retain exact source provenance after VRAM composition");
    for (std::size_t world = 0; world < catalog.graphics.worlds.size(); ++world) {
        const WorldGraphics& graphics = catalog.graphics.worlds[world];
        expect(graphics.world == world + 1U && graphics.source.validated,
               "every world graphics overlay has validated provenance");
        expect(graphics.background.tiles[0x31].rom_offset != unknown_rom_offset &&
                   graphics.sprites.tiles[0xA0].rom_offset != unknown_rom_offset,
               "world background and enemy overlay tiles retain cartridge sources");
    }
    expect(catalog.graphics.enemy_sprites.size() == 0x69 &&
               catalog.graphics.enemy_sprites[0].right.parts.size() == 1 &&
               catalog.graphics.enemy_sprites[0].right.parts[0].tile == 0x90,
           "all enemy metasprites and the initial Chibibo composition decode");
    for (const DirectedMetasprite& directed : catalog.graphics.enemy_sprites) {
        for (const Metasprite* sprite : {&directed.left, &directed.right}) {
            for (const SpritePart& part : sprite->parts) {
                expect(part.x >= -32 && part.x + 8 <= 32 && part.y >= -32 && part.y + 8 <= 32,
                       "the camera visibility margin encloses every enemy metasprite part");
            }
        }
    }
    expect(catalog.graphics.player_sprites.size() == 36 &&
               catalog.graphics.player_sprites.front().right.parts.size() == 4,
           "all reachable player and ending-object metasprites decode");
    expect(catalog.graphics.player_sprites.back().id == 0x2A &&
               !catalog.graphics.player_sprites.back().right.parts.empty(),
           "the complete ending object table reaches animation $2A");
    expect(catalog.graphics.title_expert_cursor.rom_offset == 0x8E72 &&
               catalog.graphics.title_expert_cursor_source.validated,
           "the post-win title cursor retains exact cartridge provenance");
    const PresentationCatalog& presentation = catalog.presentation;
    expect(presentation.title_body.width == 20 && presentation.title_body.height == 16 &&
               presentation.title_header.at(4, 0) == 0x94 &&
               presentation.title_header.at(2, 1) == 0x95,
           "the title body and post-decompression header edits are immutable layouts");
    expect(presentation.gameplay_hud.tiles.size() == 40 &&
               presentation.gameplay_hud.source.validated &&
               presentation.dmg_palettes == std::array<std::uint8_t, 3>{0xE4, 0xE4, 0x54},
           "the exact ROM HUD and original DMG palette registers decode");
    expect(presentation.bonus.at(0, 0) == 0xF5 && presentation.bonus.at(19, 17) == 0xE9 &&
               presentation.pause.tiles.size() == 9 &&
               presentation.ending_hangar.width == catalog.hangar.columns.size(),
           "bonus, pause, and ending hangar layouts are complete");
    expect(presentation.credits.size() == 11 && presentation.credits.front().lines.size() == 2 &&
               presentation.credits.front().lines.back().size() == 7 &&
               presentation.source.validated,
           "all eleven original credit pages are present in the presentation catalog");
    CatalogAudit audit;
    expect(audit_catalog(rom, catalog, audit, error),
           "every catalog provenance range and decoded count passes one audit");
    if (!error.empty()) {
        std::fprintf(stderr, "catalog audit error: %s\n", error.c_str());
        return;
    }
    expect(audit.entries.size() > 400 && audit.unique_rom_bytes > 20'000 &&
               audit.referenced_bytes >= audit.unique_rom_bytes,
           "catalog accounting covers substantial unique ROM content and overlap explicitly");
    const Tile& round_trip_tile = catalog.graphics.title.tiles[0x30];
    expect(
        std::ranges::equal(encode_tile(round_trip_tile),
                           rom.range(round_trip_tile.rom_offset, round_trip_tile.rom_offset + 16U)),
        "decoded 2bpp graphics round-trip to their exact cartridge bytes");
    const sml::GameResources resources = make_game_resources(catalog);
    expect(resources.levels.size() == level_count &&
               resources.levels.front().columns.size() + 3U * columns_per_screen ==
                   catalog.levels.front().columns.size(),
           "the headless campaign contract crops the three preparation screens");
    expect(resources.levels.front().spawns.size() == catalog.levels.front().spawns.size() &&
               resources.levels.front().spawns.front().id ==
                   sml::SpawnId{catalog.levels.front().spawns.front().id.level,
                                catalog.levels.front().spawns.front().id.record},
           "the headless contract preserves every authored stable spawn identity");
    std::size_t overworld_coins = 0;
    std::size_t room_coins = 0;
    for (std::size_t level_index = 0; level_index < resources.levels.size(); ++level_index) {
        const sml::LevelResource& runtime = resources.levels[level_index];
        const Level& decoded = catalog.levels[level_index];
        constexpr std::size_t preparation_columns = 3U * columns_per_screen;
        for (std::size_t column = 0; column < runtime.columns.size(); ++column) {
            for (std::size_t row = 0; row < rows_per_column; ++row) {
                const std::uint8_t runtime_tile = runtime.columns[column].tiles[row];
                const std::uint8_t decoded_tile =
                    decoded.columns[column + preparation_columns].tiles[row];
                if (runtime_tile == 0xF4 || decoded_tile == 0xF4) {
                    expect(runtime_tile == decoded_tile,
                           "loose coin world coordinates survive preparation-screen cropping");
                    ++overworld_coins;
                }
            }
        }
        for (std::size_t room_index = 0; room_index < runtime.rooms.size(); ++room_index) {
            const sml::RoomResource& runtime_room = runtime.rooms[room_index];
            const AuxiliaryRoom& decoded_room = decoded.rooms[room_index];
            for (std::size_t column = 0; column < runtime_room.columns.size(); ++column) {
                for (std::size_t row = 0; row < rows_per_column; ++row) {
                    const std::uint8_t runtime_tile = runtime_room.columns[column].tiles[row];
                    const std::uint8_t decoded_tile = decoded_room.columns[column].tiles[row];
                    if (runtime_tile == 0xF4 || decoded_tile == 0xF4) {
                        expect(runtime_tile == decoded_tile,
                               "auxiliary-room coin coordinates survive runtime conversion");
                        ++room_coins;
                    }
                }
            }
        }
    }
    expect(overworld_coins != 0 && room_coins != 0,
           "the campaign-wide loose and auxiliary-room coin audit has coverage");
    bool last_hits_match = true;
    for (std::size_t hit = 0; hit < resources.actors.back().hit_responses.size(); ++hit) {
        last_hits_match = last_hits_match && resources.actors.back().hit_responses[hit] ==
                                                 actor_fixture::hit_response(
                                                     catalog.actors.back().hit_replacements[hit]);
    }
    expect(resources.actors.size() == catalog.actors.size() &&
               resources.actors.front().commands.size() == catalog.actors.front().commands.size() &&
               last_hits_match,
           "the game contract carries all 99 actor definitions and semantic commands");
    for (const sml::ActorResource& actor : resources.actors) {
        const auto first_sprite = std::ranges::find_if(actor.commands, [](const auto& command) {
            return command.type == sml::ActorCommandType::sprite;
        });
        expect(first_sprite == actor.commands.end() || actor.preview_frame == first_sprite->frame,
               "each actor's dormant preview uses its first semantic sprite command");
    }
    std::size_t game_pipe_count = 0;
    std::size_t game_room_count = 0;
    std::size_t game_block_count = 0;
    for (const sml::LevelResource& level : resources.levels) {
        game_pipe_count += level.pipes.size();
        game_room_count += level.rooms.size();
        game_block_count += level.blocks.size();
        for (const sml::PipeRoute& pipe : level.pipes) {
            expect(pipe.column < level.columns.size() && pipe.exit_camera_x >= 0,
                   "game pipe routes use cropped deterministic world coordinates");
        }
    }
    expect(game_pipe_count == 18 && game_room_count > 0 && game_block_count > 0 &&
               resources.levels.front().goals.front().kind == sml::GoalKind::level_boundary,
           "the headless contract carries every pipe, room, block, and navigation goal");

    // World 2-1 and 2-2 intentionally address the same cartridge room screens.
    // Their level-local item overlays and overworld return records stay distinct.
    const AuxiliaryRoom& world_2_1_room = catalog.levels[3].rooms[0];
    const AuxiliaryRoom& world_2_2_room = catalog.levels[4].rooms[0];
    const bool shared_visible_terrain = std::ranges::equal(
        world_2_1_room.columns.begin(), world_2_1_room.columns.begin() + columns_per_screen,
        world_2_2_room.columns.begin(), world_2_2_room.columns.begin() + columns_per_screen,
        [](const TileColumn& left, const TileColumn& right) {
            return left.tiles == right.tiles && left.source == right.source;
        });
    expect(world_2_1_room.id == 1 && world_2_2_room.id == 1 && shared_visible_terrain,
           "World 2-1 and 2-2 authentically reuse auxiliary room 1 terrain");
    expect(world_2_1_room.items.size() == 2 && world_2_2_room.items.size() == 1 &&
               resources.levels[3].pipes[0].exit_camera_x == 640 &&
               resources.levels[4].pipes[0].exit_camera_x == 320,
           "reused World 2 room terrain retains level-local items and exits");

    const auto special_blocks = [](const sml::LevelResource& level) {
        return std::ranges::count_if(level.blocks, [](const sml::AuthoredBlock& block) {
            return block.content.kind == sml::BlockContentKind::actor &&
                   block.content.actor == sml::ActorKind::platform_source;
        });
    };
    expect(special_blocks(resources.levels[2]) == 2 && special_blocks(resources.levels[7]) == 1,
           "the runtime contract retains both 1-3 lifts and the 3-2 lift");

    const auto marine_family = [&resources](std::uint8_t actor) {
        return std::ranges::count(resources.levels[5].spawns, sml::actor_kind(actor),
                                  &sml::AuthoredSpawn::actor);
    };
    expect(resources.levels[5].spawns.size() == 39 && marine_family(0x2F) == 6 &&
               marine_family(0x10) == 5 && marine_family(0x1D) == 15 && marine_family(0x20) == 7 &&
               marine_family(0x24) == 3 && marine_family(0x48) == 2 && marine_family(0x1A) == 1,
           "World 2-3 retains every launcher, Honen, aquatic family, and boss record");

    // Yurarin Boo's decoded Expanded cycle is a vertical emergence, one shot,
    // and return. It must not drift horizontally or oscillate around its home.
    sml::GameRules aquatic_rules = sml::original_rules();
    aquatic_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState aquatic;
    sml::start_game(aquatic, resources, aquatic_rules);
    expect(sml::start_level(aquatic, 5), "the Yurarin Boo behavior fixture starts World 2-3");
    const auto boo = std::ranges::find(aquatic.entities.entities, sml::ActorKind::yurarin_boo,
                                       &sml::Entity::actor);
    expect(boo != aquatic.entities.entities.end(), "World 2-3 contains a Yurarin Boo source");
    if (boo != aquatic.entities.entities.end()) {
        const std::size_t source_index =
            static_cast<std::size_t>(boo - aquatic.entities.entities.begin());
        for (std::size_t index = 0; index < aquatic.entities.authored_count; ++index) {
            if (index != source_index)
                aquatic.entities.entities[index].lifecycle = sml::EntityLifecycle::completed;
        }
        sml::Entity& source = aquatic.entities.entities[source_index];
        const int home_x = source.authored_position.x;
        const int home_y = source.authored_position.y;
        int minimum_y = home_y;
        bool fired = false;
        bool returned_down = false;
        aquatic.player.position = {home_x - 24, 80};
        for (int tick = 0; tick < 480 && !returned_down; ++tick) {
            sml::activate_entities(aquatic.entities, aquatic.rules.world, false,
                                   aquatic.player.position.x, 0, aquatic.resources.actors,
                                   aquatic.events);
            sml::step_actors_after_contacts(aquatic);
            const sml::Entity& current = aquatic.entities.entities[source_index];
            minimum_y = std::min(minimum_y, current.position.y);
            fired = fired ||
                    std::ranges::any_of(aquatic.entities.entities, [](const sml::Entity& entity) {
                        return entity.parent && entity.actor == sml::ActorKind::fireball;
                    });
            returned_down = fired && current.position.y > minimum_y;
        }
        expect(aquatic.entities.entities[source_index].position.x == home_x && minimum_y < home_y &&
                   fired && returned_down,
               "Yurarin Boo rises vertically, shoots once, and begins returning home");
    }

    sml::GameRules dragon_rules = sml::enhanced_rules();
    dragon_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState dragon;
    sml::start_game(dragon, resources, dragon_rules);
    expect(sml::start_level(dragon, 5), "the Dragonzamasu behavior fixture starts World 2-3");
    const auto dragon_source = std::ranges::find(dragon.entities.entities,
                                                 sml::ActorKind::dragonzamasu, &sml::Entity::actor);
    expect(dragon_source != dragon.entities.entities.end(),
           "World 2-3 contains the Dragonzamasu boss source");
    if (dragon_source != dragon.entities.entities.end()) {
        const std::size_t source_index =
            static_cast<std::size_t>(dragon_source - dragon.entities.entities.begin());
        for (std::size_t index = 0; index < dragon.entities.authored_count; ++index) {
            if (index != source_index)
                dragon.entities.entities[index].lifecycle = sml::EntityLifecycle::completed;
        }
        const sml::EntityId source_id = dragon.entities.entities[source_index].id;
        const int home_x = dragon.entities.entities[source_index].authored_position.x;
        const int home_y = dragon.entities.entities[source_index].authored_position.y;
        int minimum_y = home_y;
        bool fired_at_top = false;
        bool fired_at_bottom = false;
        bool descended = false;
        bool completed_cycle = false;
        dragon.player.position = {home_x - 24, 80};
        for (int tick = 0; tick < 1'200 && !completed_cycle; ++tick) {
            const std::uint8_t phase_before =
                dragon.entities.entities[source_index].jump_patrol_step;
            sml::activate_entities(dragon.entities, dragon.rules.world, false,
                                   dragon.player.position.x, 0, dragon.resources.actors,
                                   dragon.events);
            sml::step_actors_after_contacts(dragon);
            const sml::Entity& current = dragon.entities.entities[source_index];
            minimum_y = std::min(minimum_y, current.position.y);
            for (const sml::Entity& child : dragon.entities.entities) {
                if (child.parent != source_id || child.actor != sml::ActorKind::unknown_1f)
                    continue;
                fired_at_top = fired_at_top || child.authored_position.y < home_y - 8;
                fired_at_bottom = fired_at_bottom || child.authored_position.y >= home_y - 8;
            }
            descended =
                descended || (current.jump_patrol_step == 1 && current.position.y > minimum_y);
            completed_cycle = fired_at_top && descended && phase_before == 1 &&
                              current.jump_patrol_step == 0 && current.position.y <= home_y &&
                              current.position.y >= home_y - 2;
        }
        expect(minimum_y < home_y && fired_at_top && !fired_at_bottom && completed_cycle,
               "Enhanced Dragonzamasu rises, fires at the top, descends, and resets home");
    }
    constexpr std::array<std::uint8_t, 12> platform_actors{
        0x07, 0x0A, 0x0B, 0x13, 0x14, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x47,
    };
    for (const std::uint8_t actor : platform_actors) {
        expect(resources.actors[actor].bounds.supports_player &&
                   !resources.actors[actor].commands.empty(),
               "every lift and moving-platform state has standable geometry and a decoded script");
    }

    sml::GameRules decoded_lift_rules = sml::original_rules();
    decoded_lift_rules.world = sml::WorldPolicy::expanded_persistent;
    sml::GameState decoded_lift;
    sml::start_game(decoded_lift, resources, decoded_lift_rules);
    expect(sml::start_level(decoded_lift, 2), "the decoded 1-3 lift fixture starts");
    const auto lift_block =
        std::ranges::find_if(resources.levels[2].blocks, [](const sml::AuthoredBlock& block) {
            return block.content.kind == sml::BlockContentKind::actor &&
                   block.content.actor == sml::ActorKind::platform_source;
        });
    if (lift_block != resources.levels[2].blocks.end()) {
        sml::spawn_block_actor(decoded_lift, sml::ActorKind::platform_source,
                               {static_cast<int>(lift_block->column * sml::tile_size),
                                static_cast<int>(lift_block->row * sml::tile_size) + 15});
        for (int tick = 0;
             tick < 20 && decoded_lift.entities.entities.back().actor != sml::ActorKind::lift;
             ++tick) {
            sml::step_actors_after_contacts(decoded_lift);
        }
        expect(decoded_lift.entities.entities.back().actor == sml::ActorKind::lift &&
                   decoded_lift.entities.entities.back().lifecycle == sml::EntityLifecycle::active,
               "the real decoded 1-3 special actor rises and becomes lift 13");
    }

    // Every decoded route enters its authored room, installs that room's
    // item overlay, finds the side exit, and restores its recorded overworld
    // camera/player destination through the ordinary public flow.
    std::size_t exercised_pipes = 0;
    for (const sml::LevelResource& level : resources.levels) {
        for (std::size_t route_index = 0; route_index < level.pipes.size(); ++route_index) {
            const sml::PipeRoute& pipe = level.pipes[route_index];
            sml::GameState game;
            sml::start_game(game, resources);
            const bool started = sml::start_level(game, level.index);
            expect(started, "each pipe fixture starts its owning campaign level");
            if (!started)
                continue;
            const bool entered = sml::begin_pipe_route(game, route_index);
            expect(entered, "the public semantic launcher starts every authored $70 pipe route");
            if (!entered)
                continue;
            for (int tick = 0;
                 tick < 80 && game.world.location != sml::WorldLocation::auxiliary_room; ++tick) {
                sml::step_game(game);
            }
            expect(game.world.location == sml::WorldLocation::auxiliary_room &&
                       game.world.room == pipe.room,
                   "each campaign pipe installs its recorded auxiliary room");
            if (game.world.location != sml::WorldLocation::auxiliary_room)
                continue;

            const auto expected_room =
                std::ranges::find_if(level.rooms, [&pipe](const sml::RoomResource& room) {
                    return room.id == pipe.room;
                });
            expect(expected_room != level.rooms.end() &&
                       game.world.blocks.size() == expected_room->blocks.size(),
                   "each auxiliary room installs exactly its authored item overlay");

            std::size_t exit_column = game.world.columns.size();
            std::size_t exit_row = sml::level_rows;
            for (std::size_t column = 0;
                 column < game.world.columns.size() && exit_column == game.world.columns.size();
                 ++column) {
                for (std::size_t row = 0; row < sml::level_rows; ++row) {
                    if (sml::tile_at(game.world, column, row) != 0x77)
                        continue;
                    exit_column = column;
                    exit_row = row;
                    break;
                }
            }
            expect(exit_column < game.world.columns.size(),
                   "each campaign pipe room contains its side-exit tile");
            if (exit_column >= game.world.columns.size())
                continue;
            game.player.position = {
                static_cast<int>(exit_column * sml::tile_size) - 14,
                sml::level_top + static_cast<int>(exit_row * sml::tile_size) - 13,
            };
            expect(sml::try_begin_room_exit(game,
                                            {.held = {.right = true}, .pressed = {.right = true}}),
                   "each decoded side exit begins its room-leave transition");
            for (int tick = 0;
                 tick < 200 && (game.world.location != sml::WorldLocation::overworld ||
                                game.pipe.transition != sml::PipeTransition::none);
                 ++tick) {
                sml::step_game(game, {.held = {.right = true}, .pressed = {}});
            }
            expect(game.world.location == sml::WorldLocation::overworld &&
                       game.pipe.transition == sml::PipeTransition::none &&
                       static_cast<int>(game.camera.stream_x) == pipe.exit_camera_x &&
                       game.player.position.y == pipe.exit_player.y - 18 &&
                       game.player.position.x >= pipe.exit_player.x &&
                       game.player.position.x <= pipe.exit_player.x + 3,
                   "each room exit restores its stream and applies held emergence movement");
            ++exercised_pipes;
        }
    }
    expect(exercised_pipes == 18, "all 18 campaign pipe routes execute end to end");

    // The same immutable campaign starts and dispatches every level under
    // both spawn selections. Vehicle stages and ordinary stages share this
    // root contract; expert mode only changes authored spawn filtering.
    for (const bool expert : {false, true}) {
        for (const sml::LevelResource& level : resources.levels) {
            sml::GameState game;
            sml::start_game(game, resources);
            const bool started = sml::start_level(game, level.index, expert);
            expect(started && game.session.level == level.index &&
                       game.session.expert_mode == expert &&
                       game.entities.authored_count == level.spawns.size(),
                   "every normal/expert campaign level materializes from shared content");
            if (!started)
                continue;
            sml::step_game(game);
            expect(game.phase == sml::GamePhase::playing,
                   "every normal/expert campaign level completes an initial game dispatch");
        }
    }

    // Traverse every world-space trigger in Expanded mode under two unrelated
    // presentation sizes. Exercise the encounter domain directly: vehicle
    // steering bounds intentionally depend on visible arena width, while actor
    // activation, scripts, children, and terminal state never may.
    for (const bool expert : {false, true}) {
        for (const sml::LevelResource& level : resources.levels) {
            sml::GameRules near_rules = sml::original_rules();
            near_rules.world = sml::WorldPolicy::expanded_persistent;
            near_rules.view = sml::ViewLayout::expanded_follow;
            near_rules.zoom = 2.0F;
            sml::GameRules far_rules = near_rules;
            far_rules.zoom = 0.25F;
            sml::GameState near;
            sml::GameState far;
            sml::start_game(near, resources, near_rules);
            sml::start_game(far, resources, far_rules);
            const bool near_started = sml::start_level(near, level.index, expert);
            const bool far_started = sml::start_level(far, level.index, expert);
            expect(near_started && far_started,
                   "each expanded encounter sweep starts both camera variants");
            if (!near_started || !far_started)
                continue;
            sml::configure_camera(near.camera, near.rules, 320, 180);
            sml::configure_camera(far.camera, far.rules, 3'440, 1'440);

            const auto step_encounter = [](sml::GameState& game) {
                sml::activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                                       game.player.position.x,
                                       static_cast<int>(game.camera.stream_x),
                                       game.resources.actors, game.events);
                sml::step_actors_after_contacts(game);
            };

            bool deterministic = true;
            const int last_x = std::max(sml::world_width(near.world) - 16, 34);
            for (int player_x = 34; player_x <= last_x && deterministic; player_x += 32) {
                near.player.position = {player_x, 32};
                far.player.position = near.player.position;
                near.player.power_transition = sml::PowerTransition::hurt;
                far.player.power_transition = sml::PowerTransition::hurt;
                near.player.power_transition_ticks = 0x50;
                far.player.power_transition_ticks = 0x50;
                step_encounter(near);
                step_encounter(far);
                deterministic = same_expanded_gameplay(near, far);
            }
            for (int tick = 0; tick < 128 && deterministic; ++tick) {
                near.player.position = {last_x, 32};
                far.player.position = near.player.position;
                near.player.power_transition = sml::PowerTransition::hurt;
                far.player.power_transition = sml::PowerTransition::hurt;
                near.player.power_transition_ticks = 0x50;
                far.player.power_transition_ticks = 0x50;
                step_encounter(near);
                step_encounter(far);
                deterministic = same_expanded_gameplay(near, far);
            }
            expect(deterministic && near.entities.entities.size() <= 1'024U,
                   "expanded encounter outcomes are independent from camera size and zoom");
            for (std::size_t index = 0; index < near.entities.authored_count; ++index) {
                const sml::Entity& entity = near.entities.entities[index];
                if (!entity.expert_only || expert) {
                    expect(entity.lifecycle != sml::EntityLifecycle::waiting,
                           "the expanded sweep reaches every eligible authored trigger");
                }
            }
        }
    }

    constexpr std::array<std::uint8_t, 3> demo_levels{{0, 1, 8}};
    for (std::size_t index = 0; index < catalog.demos.size(); ++index) {
        const Demo& demo = catalog.demos[index];
        expect(demo.level == demo_levels[index] && !demo.inputs.empty() && demo.source.validated,
               "each title demonstration has its level, input runs, and provenance");
        expect(demo.source.spans.front().begin == demo.inputs.front().source.begin &&
                   demo.source.spans.front().end > demo.inputs.back().source.end,
               "demo provenance includes every run and its terminator");
        expect(resources.demos[index].level == demo.level &&
                   resources.demos[index].inputs.size() == demo.inputs.size() &&
                   resources.demos[index].inputs.front().held_buttons ==
                       demo.inputs.front().held_buttons &&
                   resources.demos[index].inputs.front().duration == demo.inputs.front().duration,
               "the headless contract carries each immutable title recording");
    }
    for (std::size_t index = 0; index < catalog.audio.songs.size(); ++index) {
        const Song& song = catalog.audio.songs[index];
        expect(song.id == index + 1U && song.source.validated,
               "all 19 song headers and stereo programs decode with provenance");
        const bool has_channel = std::ranges::any_of(
            song.channels, [](const auto& channel) { return !channel.sections.empty(); });
        expect(has_channel, "every song contains at least one decoded command channel");
    }
    expect(catalog.audio.songs.front().note_lengths_address == 0x6F5B &&
               catalog.audio.songs.front().stereo ==
                   std::array<std::uint8_t, 4>{0x02, 0x24, 0xED, 0xDE},
           "song one retains its exact duration and stereo tables");
    expect(catalog.audio.songs[9].channels[1].sections.size() >= 2 &&
               catalog.audio.songs[9].channels[1].sections[1].address ==
                   catalog.audio.songs[9].channels[2].sections[0].address,
           "bonus walk music preserves its shared channel-list suffix");
    expect(catalog.audio.pitches.front() == 0x0F00 && catalog.audio.pitches.back() == 0x07DF &&
               catalog.audio.waves.front().front() == 0x01 && catalog.audio.shared_source.validated,
           "pitch, vibrato, noise, and waveform tables are fully accounted");
    expect(catalog.audio.square_effects.front().register_count == 5 &&
               catalog.audio.noise_effects.front().register_count == 4 &&
               catalog.audio.square_effects.back().source.validated,
           "all square and noise effect register programs decode");
    expect(catalog.audio.square_effects[2].stages.size() == 1 &&
               catalog.audio.square_effects[4].stages.size() == 1 &&
               catalog.audio.square_effects[7].stages.size() == 5 &&
               !catalog.audio.square_effects[5].modulation.empty(),
           "stomp, coin, One-Up, and injury continuation programs decode");
    expect(!catalog.audio.noise_effects[2].modulation.empty() &&
               catalog.audio.wave_effect.duration == 0x1E &&
               catalog.audio.wave_effect.source.validated,
           "death-noise and boss-cry wave continuation programs decode");
    constexpr std::array<bool, 12> animated{{
        false,
        false,
        true,
        true,
        true,
        false,
        false,
        true,
        true,
        false,
        true,
        false,
    }};
    for (std::size_t level = 0; level < animated.size(); ++level) {
        expect(level_has_animated_background(static_cast<std::uint8_t>(level)) == animated[level],
               "animated background level selection matches the cartridge flow");
    }
}
#endif

} // namespace

int main() {
    test_hashes();
    test_profile_validation_errors();
    test_range_and_provenance();
#ifdef SML_MODERN_TEST_ROM
    test_supported_rom();
#endif
    return failures == 0 ? 0 : 1;
}
