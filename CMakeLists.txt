cmake_minimum_required(VERSION 3.21)

project(native_gb_super_mario_land_modern VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
include(FetchContent)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SML_MODERN_STRICT "Enable strict compiler warnings" ON)
option(SML_MODERN_WARN_AS_ERROR "Treat compiler warnings as errors" ON)
option(SML_MODERN_SANITIZERS "Enable address and undefined sanitizers" OFF)
option(SML_MODERN_BUILD_EXECUTABLE "Build the SDL3 game executable" ON)
set(SML_MODERN_TEST_ROM
    "${CMAKE_CURRENT_SOURCE_DIR}/roms/Super Mario Land (World) (Rev A).gb"
    CACHE FILEPATH "Optional supported Rev A ROM used by content tests")

function(sml_modern_target_defaults target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        if(SML_MODERN_WARN_AS_ERROR)
            target_compile_options(${target} PRIVATE /WX)
        endif()
        return()
    endif()

    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(SML_MODERN_STRICT)
        target_compile_options(${target} PRIVATE
            -Wconversion -Wsign-conversion -Wshadow -Wnon-virtual-dtor)
    endif()
    if(SML_MODERN_WARN_AS_ERROR)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
    if(SML_MODERN_SANITIZERS)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

add_library(sml-modern-content STATIC
    src/content/actors.cpp
    src/content/audio.cpp
    src/content/audio_effects.cpp
    src/content/audio_music.cpp
    src/content/audit.cpp
    src/content/catalog.cpp
    src/content/demos.cpp
    src/content/game_resources.cpp
    src/content/game_actor_resources.cpp
    src/content/game_level_resources.cpp
    src/content/graphics.cpp
    src/content/hash.cpp
    src/content/level_metadata.cpp
    src/content/level_terrain.cpp
    src/content/levels.cpp
    src/content/presentation.cpp
    src/content/presentation_bonus.cpp
    src/content/presentation_ending.cpp
    src/content/presentation_layout.cpp
    src/content/rom.cpp
    src/content/sprites.cpp
    src/content/tile_roles.cpp
)
target_include_directories(sml-modern-content PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
sml_modern_target_defaults(sml-modern-content)

add_library(sml-modern-game STATIC
    src/game/actor_kind.cpp
    src/game/actor_combat.cpp
    src/game/actor_contacts.cpp
    src/game/actor_hits.cpp
    src/game/actor_interpreter.cpp
    src/game/actor_lifecycle.cpp
    src/game/actor_movement.cpp
    src/game/actor_orientation.cpp
    src/game/actor_platforms.cpp
    src/game/actor_policy.cpp
    src/game/actor_runtime.cpp
    src/game/actor_rewards.cpp
    src/game/actor_spawning.cpp
    src/game/bonus.cpp
    src/game/camera.cpp
    src/game/completion.cpp
    src/game/death.cpp
    src/game/entities.cpp
    src/game/entity_activation.cpp
    src/game/encounter.cpp
    src/game/ending.cpp
    src/game/ending_final.cpp
    src/game/game_over.cpp
    src/game/input.cpp
    src/game/item_effects.cpp
    src/game/items.cpp
    src/game/level_start.cpp
    src/game/pipe.cpp
    src/game/play.cpp
    src/game/player_collision.cpp
    src/game/player_motion.cpp
    src/game/player.cpp
    src/game/player_power.cpp
    src/game/powerup_motion.cpp
    src/game/powerup_flower.cpp
    src/game/powerup_star.cpp
    src/game/powerup_walking.cpp
    src/game/powerups.cpp
    src/game/projectiles.cpp
    src/game/replay.cpp
    src/game/rules.cpp
    src/game/session.cpp
    src/game/state.cpp
    src/game/title.cpp
    src/game/vehicle.cpp
    src/game/vehicle_motion.cpp
    src/game/vehicle_projectiles.cpp
    src/game/world.cpp
)
target_include_directories(sml-modern-game PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
sml_modern_target_defaults(sml-modern-game)

add_library(sml-modern-storage STATIC
    src/storage/atomic_file.cpp
    src/storage/campaign.cpp
)
target_include_directories(sml-modern-storage PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
sml_modern_target_defaults(sml-modern-storage)

add_library(sml-modern-settings STATIC
    src/settings.cpp
    src/settings_io.cpp
)
target_include_directories(sml-modern-settings PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(sml-modern-settings PUBLIC sml-modern-game sml-modern-storage)
sml_modern_target_defaults(sml-modern-settings)

add_library(sml-modern-presentation STATIC
    src/video/actors.cpp
    src/video/bonus.cpp
    src/video/ending.cpp
    src/video/frame.cpp
    src/video/frame_layout.cpp
    src/video/hud.cpp
    src/video/interpolation.cpp
    src/video/interpolation_boulder.cpp
    src/video/raster.cpp
)
target_include_directories(sml-modern-presentation PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(sml-modern-presentation PUBLIC sml-modern-game sml-modern-content)
sml_modern_target_defaults(sml-modern-presentation)

if(SML_MODERN_BUILD_EXECUTABLE)
    set(SML_MODERN_GUBSY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../Splonks/gubsy"
        CACHE PATH "Gubsy source tree")
    set(SML_MODERN_GB_AUDIO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../gb-audio"
        CACHE PATH "gb-audio source tree")
    set(SML_MODERN_RUNTIME_PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
        CACHE STRING "Project path exposed to the runtime")

    # Prefer the sibling development trees while retaining reproducible public
    # fallbacks for clean checkouts of this repository.
    set(GUB_MODE consumer CACHE STRING "" FORCE)
    set(GUB_BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
    set(GUB_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(GUB_ENABLE_LUA_MOD_HOST OFF CACHE BOOL "" FORCE)
    set(GUB_ENABLE_STEAM OFF CACHE BOOL "" FORCE)
    set(GUB_FETCH_DEPS ON CACHE BOOL "" FORCE)
    set(GUB_SDL_DEPS fetch CACHE STRING "" FORCE)
    if(EXISTS "${SML_MODERN_GUBSY_DIR}/CMakeLists.txt")
        add_subdirectory("${SML_MODERN_GUBSY_DIR}" gubsy)
    else()
        FetchContent_Declare(gubsy
            GIT_REPOSITORY https://github.com/wegfawefgawefg/gubsy.git
            GIT_TAG c5e8140d14ff7f92da2f83e2d71e3208bae2b575)
        FetchContent_MakeAvailable(gubsy)
        set(SML_MODERN_GUBSY_DIR "${gubsy_SOURCE_DIR}")
    endif()
    set(SML_MODERN_RUNTIME_ENGINE_ASSETS_ROOT "${SML_MODERN_GUBSY_DIR}/src/assets"
        CACHE STRING "Gubsy asset path exposed to the runtime")

    if(EXISTS "${SML_MODERN_GB_AUDIO_DIR}/CMakeLists.txt")
        add_subdirectory("${SML_MODERN_GB_AUDIO_DIR}" gb-audio)
    else()
        FetchContent_Declare(gb_audio
            GIT_REPOSITORY https://github.com/native-gb/gb-audio.git
            GIT_TAG 0bf23d645e9132147f42237cdaa51cb7e84946d5)
        FetchContent_MakeAvailable(gb_audio)
    endif()

    add_library(sml-modern-audio STATIC
        src/audio/director.cpp
        src/audio/director_music.cpp
        src/audio/driver.cpp
        src/audio/driver_effects.cpp
        src/audio/driver_music.cpp
        src/audio/output.cpp
        src/audio/output_mix.cpp
    )
    target_include_directories(sml-modern-audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(sml-modern-audio PUBLIC
        sml-modern-content sml-modern-game native-gb::audio SDL3::SDL3)
    sml_modern_target_defaults(sml-modern-audio)

    add_library(sml-modern-scenario STATIC
        src/tools/scenario_input.cpp
        src/tools/scenario_setup.cpp
        src/tools/scenario_setup_parse.cpp
        src/tools/scenario_observation.cpp
        src/tools/scenario_observation_actors.cpp
        src/tools/scenario_observation_names.cpp
    )
    target_include_directories(sml-modern-scenario PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src" PRIVATE
        "${SML_MODERN_GUBSY_DIR}/third_party")
    target_link_libraries(sml-modern-scenario PUBLIC
        sml-modern-audio sml-modern-content sml-modern-game)
    sml_modern_target_defaults(sml-modern-scenario)

    add_executable(sml-modern-scenario-trace src/tools/scenario_trace.cpp)
    target_link_libraries(sml-modern-scenario-trace PRIVATE sml-modern-scenario)
    sml_modern_target_defaults(sml-modern-scenario-trace)

    add_executable(sml-modern-audio-trace src/tools/audio_trace.cpp)
    target_link_libraries(sml-modern-audio-trace PRIVATE sml-modern-audio sml-modern-content)
    sml_modern_target_defaults(sml-modern-audio-trace)

    add_library(sml-modern-controls STATIC src/controls.cpp)
    target_include_directories(sml-modern-controls PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${SML_MODERN_GUBSY_DIR}/include")
    target_link_libraries(sml-modern-controls PUBLIC sml-modern-game gubsy::engine)
    sml_modern_target_defaults(sml-modern-controls)

    add_executable(sml-modern-controller-scenario-trace
        src/tools/controller_scenario_trace.cpp)
    target_link_libraries(sml-modern-controller-scenario-trace PRIVATE
        sml-modern-controls sml-modern-scenario gubsy::engine SDL3::SDL3)
    sml_modern_target_defaults(sml-modern-controller-scenario-trace)

    add_library(sml-modern-host STATIC
        src/controls_bindings.cpp
        src/controls_devices.cpp
        src/controls_menu.cpp
        src/debug_commands.cpp
        src/debug_panel_entities.cpp
        src/debug_panel_host.cpp
        src/debug_panel_setup.cpp
        src/debug_menu.cpp
        src/debug_layout.cpp
        src/debug_overlay.cpp
        src/debug_overlay_entities.cpp
        src/debug_overlay_terrain.cpp
        src/debug_overlay_view.cpp
        src/debug_panels.cpp
        src/frame.cpp
        src/launch_options.cpp
        src/storage/autosave.cpp
        src/video/output.cpp
        src/video/output_cpu.cpp
        src/video/output_gpu.cpp
        src/video/presentation.cpp
        src/view_commands.cpp
        src/window.cpp
    )
    target_include_directories(sml-modern-host PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${SML_MODERN_GUBSY_DIR}/include"
        "${SML_MODERN_GUBSY_DIR}"
        "${SML_MODERN_GUBSY_DIR}/imgui"
        "${SML_MODERN_GUBSY_DIR}/imgui/backends")
    target_compile_definitions(sml-modern-host PUBLIC
        SML_MODERN_SOURCE_DIR="${SML_MODERN_RUNTIME_PROJECT_ROOT}"
        SML_MODERN_GUBSY_ASSETS_DIR="${SML_MODERN_RUNTIME_ENGINE_ASSETS_ROOT}")
    target_link_libraries(sml-modern-host PUBLIC
        sml-modern-audio sml-modern-controls sml-modern-presentation sml-modern-settings
        gubsy::engine SDL3::SDL3)
    sml_modern_target_defaults(sml-modern-host)

    add_executable(native-gb-super-mario-land-modern src/main.cpp)
    target_compile_definitions(native-gb-super-mario-land-modern PRIVATE
        SML_MODERN_SOURCE_DIR="${SML_MODERN_RUNTIME_PROJECT_ROOT}")
    target_link_libraries(native-gb-super-mario-land-modern PRIVATE
        sml-modern-host sml-modern-content sml-modern-settings sml-modern-storage)
    sml_modern_target_defaults(native-gb-super-mario-land-modern)

    if(BUILD_TESTING)
        add_executable(sml-modern-audio-tests tests/audio_tests.cpp)
        target_link_libraries(sml-modern-audio-tests PRIVATE sml-modern-audio)
        if(EXISTS "${SML_MODERN_TEST_ROM}")
            target_compile_definitions(sml-modern-audio-tests PRIVATE
                SML_MODERN_TEST_ROM="${SML_MODERN_TEST_ROM}")
        endif()
        sml_modern_target_defaults(sml-modern-audio-tests)
        add_test(NAME sml_modern_audio COMMAND sml-modern-audio-tests)

        add_executable(sml-modern-input-tests tests/input_tests.cpp)
        target_link_libraries(sml-modern-input-tests PRIVATE
            sml-modern-controls sml-modern-game)
        sml_modern_target_defaults(sml-modern-input-tests)
        add_test(NAME sml_modern_input COMMAND sml-modern-input-tests)
        set_tests_properties(sml_modern_input PROPERTIES
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")

        add_executable(sml-modern-output-tests tests/output_tests.cpp)
        target_link_libraries(sml-modern-output-tests PRIVATE sml-modern-host)
        if(EXISTS "${SML_MODERN_TEST_ROM}")
            target_compile_definitions(sml-modern-output-tests PRIVATE
                SML_MODERN_TEST_ROM="${SML_MODERN_TEST_ROM}")
        endif()
        sml_modern_target_defaults(sml-modern-output-tests)
        add_test(NAME sml_modern_output COMMAND sml-modern-output-tests)
        set_tests_properties(sml_modern_output PROPERTIES
            ENVIRONMENT
                "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;SDL_RENDER_DRIVER=software")

        add_executable(sml-modern-launch-options-tests tests/launch_options_tests.cpp)
        target_link_libraries(sml-modern-launch-options-tests PRIVATE sml-modern-host)
        sml_modern_target_defaults(sml-modern-launch-options-tests)
        add_test(NAME sml_modern_launch_options COMMAND sml-modern-launch-options-tests)
    endif()
endif()

add_executable(sml-modern-actor-audit src/tools/actor_audit.cpp)
target_link_libraries(sml-modern-actor-audit PRIVATE sml-modern-content)
sml_modern_target_defaults(sml-modern-actor-audit)

add_executable(sml-modern-presentation-capture
    src/tools/presentation_capture.cpp
    src/tools/presentation_capture_ending.cpp
    src/tools/presentation_capture_flow.cpp
    src/tools/presentation_capture_outcomes.cpp
    src/tools/presentation_capture_pipe.cpp
    src/tools/presentation_capture_rooms.cpp
)
target_link_libraries(sml-modern-presentation-capture PRIVATE sml-modern-presentation)
sml_modern_target_defaults(sml-modern-presentation-capture)

if(BUILD_TESTING)
    add_executable(sml-modern-state-tests tests/state_tests.cpp)
    target_link_libraries(sml-modern-state-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-state-tests)
    add_test(NAME sml_modern_state COMMAND sml-modern-state-tests)

    add_executable(sml-modern-actor-tests tests/actor_tests.cpp)
    target_link_libraries(sml-modern-actor-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-actor-tests)
    add_test(NAME sml_modern_actor COMMAND sml-modern-actor-tests)

    add_executable(sml-modern-settings-tests tests/settings_tests.cpp)
    target_link_libraries(sml-modern-settings-tests PRIVATE sml-modern-settings)
    sml_modern_target_defaults(sml-modern-settings-tests)
    add_test(NAME sml_modern_settings COMMAND sml-modern-settings-tests)

    add_executable(sml-modern-persistence-tests tests/persistence_tests.cpp)
    target_link_libraries(sml-modern-persistence-tests PRIVATE sml-modern-storage)
    sml_modern_target_defaults(sml-modern-persistence-tests)
    add_test(NAME sml_modern_persistence COMMAND sml-modern-persistence-tests)

    add_executable(sml-modern-replay-tests tests/replay_tests.cpp)
    target_link_libraries(sml-modern-replay-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-replay-tests)
    add_test(NAME sml_modern_replay COMMAND sml-modern-replay-tests)

    add_executable(sml-modern-expanded-policy-tests tests/expanded_policy_tests.cpp)
    target_link_libraries(sml-modern-expanded-policy-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-expanded-policy-tests)
    add_test(NAME sml_modern_expanded_policy COMMAND sml-modern-expanded-policy-tests)

    add_executable(sml-modern-vehicle-tests tests/vehicle_tests.cpp)
    target_link_libraries(sml-modern-vehicle-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-vehicle-tests)
    add_test(NAME sml_modern_vehicle COMMAND sml-modern-vehicle-tests)

    add_executable(sml-modern-ending-tests tests/ending_tests.cpp)
    target_link_libraries(sml-modern-ending-tests PRIVATE sml-modern-game)
    sml_modern_target_defaults(sml-modern-ending-tests)
    add_test(NAME sml_modern_ending COMMAND sml-modern-ending-tests)

    add_executable(sml-modern-boss-tests tests/boss_tests.cpp)
    target_link_libraries(sml-modern-boss-tests PRIVATE
        sml-modern-content sml-modern-game)
    if(EXISTS "${SML_MODERN_TEST_ROM}")
        target_compile_definitions(sml-modern-boss-tests PRIVATE
            SML_MODERN_TEST_ROM="${SML_MODERN_TEST_ROM}")
    endif()
    sml_modern_target_defaults(sml-modern-boss-tests)
    add_test(NAME sml_modern_boss COMMAND sml-modern-boss-tests)

    add_executable(sml-modern-content-tests tests/content_tests.cpp)
    target_link_libraries(sml-modern-content-tests PRIVATE sml-modern-content sml-modern-game)
    if(EXISTS "${SML_MODERN_TEST_ROM}")
        target_compile_definitions(sml-modern-content-tests PRIVATE
            SML_MODERN_TEST_ROM="${SML_MODERN_TEST_ROM}")
    endif()
    sml_modern_target_defaults(sml-modern-content-tests)
    add_test(NAME sml_modern_content COMMAND sml-modern-content-tests)

    add_executable(sml-modern-presentation-tests tests/presentation_tests.cpp)
    target_link_libraries(sml-modern-presentation-tests PRIVATE sml-modern-presentation)
    if(EXISTS "${SML_MODERN_TEST_ROM}")
        target_compile_definitions(sml-modern-presentation-tests PRIVATE
            SML_MODERN_TEST_ROM="${SML_MODERN_TEST_ROM}")
    endif()
    sml_modern_target_defaults(sml-modern-presentation-tests)
    add_test(NAME sml_modern_presentation COMMAND sml-modern-presentation-tests)
endif()
