#include "audio/director.hpp"
#include "audio/driver.hpp"
#include "content/catalog.hpp"
#include "content/rom.hpp"
#include "test_assert.hpp"

#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace {

#ifdef SML_MODERN_TEST_ROM
sml::content::Catalog load_catalog() {
    sml::content::Rom rom;
    sml::content::Catalog catalog;
    std::string error;
    assert(sml::content::load_rom(SML_MODERN_TEST_ROM, rom, error));
    assert(sml::content::extract_catalog(rom, catalog, error));
    return catalog;
}

void world_music_matches_driver_landmarks(const sml::content::Catalog& catalog) {
    sml::audio::Driver driver;
    sml::audio::attach_driver(driver, catalog.audio);
    sml::audio::set_music(driver, 7);
    sml::audio::step_driver(driver);

    assert(driver.active_music == 7);
    assert(driver.output.stereo_mask == 0x7F);
    assert(driver.music[0].resting && driver.music[0].timer == 64);
    assert(driver.music[0].instrument == (std::array<std::uint8_t, 3>{0x62, 0x00, 0x80}));
    assert(!driver.music[1].resting && driver.music[1].note == 0x52);
    assert(driver.music[1].timer == 8);
    assert(driver.music[1].instrument == (std::array<std::uint8_t, 3>{0x92, 0x00, 0x80}));
    assert(driver.music[2].note == 0x70 && driver.music[2].timer == 8);
    assert(driver.output.voices[2].wave_ram[0] == 0x01);
    assert(driver.output.voices[2].wave_ram[15] == 0x00);
    assert(driver.music[3].note == 0x06 && driver.music[3].timer == 12);
    assert(driver.output.voices[3].registers ==
           (std::array<std::uint8_t, 5>{0x3A, 0xA1, 0x00, 0xC0, 0x00}));
}

void effects_preserve_ownership_and_priorities(const sml::content::Catalog& catalog) {
    sml::audio::Driver driver;
    sml::audio::attach_driver(driver, catalog.audio);
    sml::audio::trigger_square_effect(driver, 1);
    sml::audio::step_driver(driver);
    assert(driver.square_effect.id == 1 && driver.music[0].locked);
    assert(driver.output.voices[0].registers ==
           (std::array<std::uint8_t, 5>{0x00, 0x80, 0xD2, 0x0A, 0x86}));
    for (int tick = 0; tick < 16; ++tick)
        sml::audio::step_driver(driver);
    assert(driver.square_effect.id == 0 && !driver.music[0].locked);

    sml::audio::trigger_square_effect(driver, 5);
    sml::audio::step_driver(driver);
    sml::audio::trigger_square_effect(driver, 9);
    sml::audio::step_driver(driver);
    assert(driver.square_effect.id == 5);
    sml::audio::trigger_noise_effect(driver, 1);
    sml::audio::step_driver(driver);
    sml::audio::trigger_noise_effect(driver, 2);
    sml::audio::step_driver(driver);
    assert(driver.noise_effect.id == 1);
}

void pause_and_wave_restore_music(const sml::content::Catalog& catalog) {
    sml::audio::Driver driver;
    sml::audio::attach_driver(driver, catalog.audio);
    sml::audio::set_music(driver, 7);
    sml::audio::step_driver(driver);
    const auto music_wave = driver.output.voices[2].wave_ram;

    sml::audio::trigger_wave_effect(driver);
    sml::audio::step_driver(driver, 1);
    assert(driver.wave_effect.id == 1 && driver.music[2].locked);
    assert(driver.output.voices[2].wave_ram[15] == 0xBB);
    for (int tick = 0; tick < 30; ++tick)
        sml::audio::step_driver(driver, static_cast<std::uint8_t>(tick));
    assert(driver.wave_effect.id == 0 && !driver.music[2].locked);
    assert(driver.output.voices[2].wave_ram == music_wave);

    sml::audio::pause_music(driver);
    sml::audio::step_driver(driver);
    assert(driver.paused && driver.output.voices[1].registers[3] == 0x83);
    for (int tick = 0; tick < 8; ++tick)
        sml::audio::step_driver(driver);
    assert(driver.output.voices[1].registers[3] == 0xC1);
    sml::audio::unpause_music(driver);
    sml::audio::step_driver(driver);
    assert(!driver.paused);
}

void every_song_executes_and_synthesizes(const sml::content::Catalog& catalog) {
    for (std::uint8_t song = 1; song <= 19; ++song) {
        sml::audio::Driver driver;
        sml::audio::attach_driver(driver, catalog.audio);
        sml::audio::set_music(driver, song);
        for (int tick = 0; tick < 256; ++tick)
            sml::audio::step_driver(driver);
    }

    sml::audio::Driver driver;
    sml::audio::attach_driver(driver, catalog.audio);
    sml::audio::set_music(driver, 7);
    sml::audio::step_driver(driver);
    gb_audio::Synth synth;
    synth.reset(48'000);
    std::vector<float> samples(4'800);
    synth.render(driver.output, std::span<float>(samples));
    bool audible = false;
    for (const float sample : samples)
        audible = audible || std::abs(sample) > 0.00001F;
    assert(audible);
    assert(synth.channel_meter(gb_audio::Channel::Pulse2) > 0.0F);
    assert(synth.channel_meter(gb_audio::Channel::Wave) > 0.0F);
    assert(synth.channel_meter(gb_audio::Channel::Noise) > 0.0F);

    // Song ten shares a section-list suffix between pulse two and wave. It
    // must cross that boundary instead of treating the next list as an end.
    sml::audio::Driver bonus_walk;
    sml::audio::attach_driver(bonus_walk, catalog.audio);
    sml::audio::set_music(bonus_walk, 10);
    for (int tick = 0; tick < 470; ++tick)
        sml::audio::step_driver(bonus_walk);
    assert(bonus_walk.active_music == 10);
}

void semantic_events_route_without_state_scraping(const sml::content::Catalog& catalog) {
    sml::audio::Director director;
    sml::audio::attach_director(director, catalog.audio);
    sml::GameState game;
    game.phase = sml::GamePhase::playing;
    game.session.level = 0;
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 7);

    game.events.items = {{sml::EventType::level_prepared}};
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 0);
    game.events.items = {{sml::EventType::level_started, {}, 0}};
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 7);

    game.events.items = {
        {sml::EventType::player_jumped},
        {sml::EventType::coin_collected},
    };
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.effects.size() == 2);
    assert(director.driver.square_effect.id == 5);

    game.events.items = {{sml::EventType::room_entered}};
    game.world.location = sml::WorldLocation::auxiliary_room;
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 4);
    game.events.items = {{sml::EventType::invincibility_started}};
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 0x0C);
}

void enhanced_effects_keep_order_and_multiplicity(const sml::content::Catalog& catalog) {
    sml::audio::Director director;
    sml::audio::attach_director(director, catalog.audio);
    sml::GameState game;
    game.phase = sml::GamePhase::playing;
    game.rules.enhancements.polyphonic_effects = true;
    game.events.items = {
        {sml::EventType::coin_collected},
        {sml::EventType::player_stomped},
        {sml::EventType::coin_collected},
    };
    sml::audio::direct_audio(director, game);
    assert(director.effects.size() == 3);
    assert(director.effects[0].id == 5);
    assert(director.effects[1].id == 3);
    assert(director.effects[2].id == 5);
    assert(director.driver.pending_square_effect == 0);
}

void final_boss_completion_does_not_start_victory_music(const sml::content::Catalog& catalog) {
    sml::audio::Director director;
    sml::audio::attach_director(director, catalog.audio);
    sml::GameState game;
    game.phase = sml::GamePhase::level_complete;
    game.vehicle.final_boss_defeated = true;
    game.events.items = {{sml::EventType::level_completed}};
    sml::audio::direct_audio(director, game);
    sml::audio::advance_director(director);
    assert(director.driver.active_music == 0);

    game.rules.enhancements.polyphonic_effects = true;
    game.events.items = {
        {sml::EventType::vehicle_boss_hit},
        {sml::EventType::boss_hit},
    };
    sml::audio::direct_audio(director, game);
    assert(director.effects.size() == 1);
    assert(director.effects.front().kind == sml::audio::EffectKind::wave);
}
#endif

} // namespace

int main() {
#ifdef SML_MODERN_TEST_ROM
    const sml::content::Catalog catalog = load_catalog();
    world_music_matches_driver_landmarks(catalog);
    effects_preserve_ownership_and_priorities(catalog);
    pause_and_wave_restore_music(catalog);
    every_song_executes_and_synthesizes(catalog);
    semantic_events_route_without_state_scraping(catalog);
    enhanced_effects_keep_order_and_multiplicity(catalog);
    final_boss_completion_does_not_start_victory_music(catalog);
#endif
    return 0;
}
