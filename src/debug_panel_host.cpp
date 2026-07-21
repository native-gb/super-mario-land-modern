#include "debug_panels.hpp"

#include <imgui.h>

#include <array>

namespace sml::debug_ui {

void draw_content(DebugUi& ui, const content::Catalog& content) {
    if (!ui.content_window)
        return;
    if (ImGui::Begin("SML ROM Content", &ui.content_window)) {
        ImGui::Text("SHA-1: %s", content.rom_sha1.c_str());
        ImGui::Text("SHA-256: %s", content.rom_sha256.c_str());
        ImGui::Text("Levels: %zu  Actors: %zu  Demos: %zu", content.levels.size(),
                    content.actors.size(), content.demos.size());
        ImGui::Text("Songs: %zu  Square/noise effects: %zu/%zu", content.audio.songs.size(),
                    content.audio.square_effects.size(), content.audio.noise_effects.size());
        ImGui::Text("Graphics worlds: %zu", content.graphics.worlds.size());
        ImGui::Text("Actor provenance: %zu spans, %zu bytes (%s)",
                    content.actor_source.spans.size(), content.actor_source.byte_count(),
                    content.actor_source.decoder.c_str());
        for (const content::Level& level : content.levels) {
            const std::size_t source_bytes =
                level.terrain_source.byte_count() + level.spawn_source.byte_count() +
                level.item_source.byte_count() + level.warp_source.byte_count() +
                level.navigation_source.byte_count();
            ImGui::BulletText("Level %u: %zu columns, %zu spawns, %zu rooms, %zu source bytes",
                              level.index, level.columns.size(), level.spawns.size(),
                              level.rooms.size(), source_bytes);
        }
    }
    ImGui::End();
}

void draw_audio(DebugUi& ui, audio::Output& output) {
    if (!ui.audio_window)
        return;
    if (ImGui::Begin("SML Audio", &ui.audio_window)) {
        const audio::Director& director = output.director();
        ImGui::Text("Output: %s  Queued: %d", output.available() ? "available" : "unavailable",
                    output.queued_bytes());
        ImGui::Text("Song: %u  Stereo: %02X  SFX voices: %zu", director.driver.active_music,
                    director.driver.output.stereo_mask, output.polyphonic_voice_count());
        const auto music = output.music_meters();
        const auto effects = output.effect_meters();
        constexpr std::array labels{"Pulse 1", "Pulse 2", "Wave", "Noise"};
        for (std::size_t index = 0; index < labels.size(); ++index) {
            ImGui::Text("%s", labels[index]);
            ImGui::SameLine(70.0F);
            ImGui::ProgressBar(music[index], ImVec2(90, 0), "music");
            ImGui::SameLine();
            ImGui::ProgressBar(effects[index], ImVec2(90, 0), "sfx");
        }
        for (std::uint8_t song = 1; song <= 19; ++song) {
            ImGui::PushID(song);
            if (ImGui::SmallButton("music"))
                output.audition_music(song);
            ImGui::SameLine();
            ImGui::Text("%u", song);
            ImGui::PopID();
            if (song % 5U != 0)
                ImGui::SameLine();
        }
        ImGui::SeparatorText("Effects");
        for (std::uint8_t effect = 1; effect <= 11; ++effect) {
            ImGui::PushID(100 + effect);
            if (ImGui::SmallButton("square"))
                output.audition_square(effect);
            ImGui::SameLine();
            ImGui::Text("%u", effect);
            ImGui::PopID();
            if (effect % 4U != 0)
                ImGui::SameLine();
        }
        for (std::uint8_t effect = 1; effect <= 4; ++effect) {
            ImGui::PushID(200 + effect);
            if (ImGui::SmallButton("noise"))
                output.audition_noise(effect);
            ImGui::SameLine();
            ImGui::Text("%u", effect);
            ImGui::PopID();
            if (effect != 4)
                ImGui::SameLine();
        }
        if (ImGui::Button("Wave / boss hit"))
            output.audition_wave();
    }
    ImGui::End();
}

void draw_replay(DebugUi& ui, const Replay& replay) {
    if (!ui.replay_window)
        return;
    if (ImGui::Begin("SML Replay", &ui.replay_window)) {
        if (ImGui::Button("Record"))
            ui.replay_request = ReplayRequest::record;
        ImGui::SameLine();
        if (ImGui::Button("Stop"))
            ui.replay_request = ReplayRequest::stop;
        ImGui::SameLine();
        if (ImGui::Button("Play"))
            ui.replay_request = ReplayRequest::play;
        ImGui::SameLine();
        if (ImGui::Button("Clear"))
            ui.replay_request = ReplayRequest::clear;
        ImGui::Text("%s  %zu / %zu",
                    replay.recording ? "recording"
                    : replay.playing ? "playing"
                                     : "idle",
                    replay.position, replay.inputs.size());
        ImGui::Text("Identity schema: %u  ROM: %s", replay.identity.schema,
                    replay.identity.rom_sha1.c_str());
    }
    ImGui::End();
}

} // namespace sml::debug_ui
