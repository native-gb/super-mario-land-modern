# Implementation checklist

`PLAN.md` defines the completion standard. A checked item means the complete
applicable behavior, content, tests, presentation, and integration gates pass.

## Repository and build

- [x] Create the local and GitHub repository.
- [x] Record architecture and expanded-world requirements.
- [x] Seed the complete 99-entry actor-policy audit.
- [x] Add strict C++20 Debug, Release, and ASan/UBSan presets.
- [x] Add pinned/local Gubsy and `gb-audio` dependency resolution.
- [x] Add baseline build, run, and test scripts.
- [x] Add clean-checkout and formatting scripts after the full dependency graph exists.
- [x] Add VS Code build/run configuration.
- [x] Prove ROM-independent clean-checkout configuration and tests.

## Content boundary

- [x] Validate exact World Rev A ROM size, header, checksums, revision, SHA-1,
  and SHA-256.
- [x] Extract tiles, palettes, fonts, title/menu/HUD/bonus/ending layouts.
- [x] Extract player animations and every actor metasprite.
- [x] Extract all twelve level streams with source provenance.
- [x] Extract collision roles, items, blocks, checkpoints, and goals.
- [x] Extract all 18 pipe/room routes.
- [x] Extract normal/expert spawn streams.
- [x] Extract the 99 actor definitions, hit tables, scripts, and commands.
- [x] Extract demos and title-attract input data.
- [x] Extract all 19 songs, instruments, waves, noise, and effects.
- [x] Complete byte-accounting and bounds/round-trip tests.

## Clean game foundation

- [x] Establish transparent `GameState`, rules, input, events, replay, and
  content contracts.
- [x] Establish explicit level/room world coordinates and mutable terrain.
- [x] Establish stable `SpawnId`/`EntityId` and explicit entity lifecycle.
- [x] Establish Original and Expanded activation policy boundary.
- [x] Establish Original, Expanded follow, and free/debug camera values.
- [x] Keep the headless game free of SDL, Gubsy, ImGui, filesystem, and ROM
  parsing.

## Original player and terrain

- [x] Horizontal walk/run, acceleration, reversal, and direction behavior.
- [x] Variable jump, release restore, gravity, landing, and stomp bounce.
- [x] Small/Super/Fire/crouched form geometry and animations.
- [x] Terrain probes, side/head/foot collision, snapping, and semisolids.
- [x] Blocks, hidden blocks, bricks, coins, items, hazards, and boss switch.
- [x] Mushroom, flower, heart, star, and Superball behavior.
- [x] Damage, invulnerability, death curves, lives, and checkpoints.
- [x] Score, coins, continues, top score, timer, warning, and timeout.
- [x] Original camera follow, streaming observations, locks, and bounds.

## Original actors

- [x] Original nine ordinary slots and dedicated item-slot semantics.
- [x] Spawn progress, normal/expert selection, exhaustion, and ordering.
- [x] All reachable actor commands and exact command ordering.
- [x] Terrain movement, platforms, carrying, contact, and defeat paths.
- [x] Parent/child allocation and projectiles.
- [x] Every catalog definition and terminal transformation.
- [x] Every direct level spawn and actor family in natural geometry.
- [x] Offscreen retirement, respawn, checkpoint, pipe, and room reset behavior.

## Campaign and exceptional flow

- [x] Title, normal/expert selection, demos, and interruption.
- [x] Level start and all twelve normal/expert levels.
- [x] All pipe rooms, entry/exit redraws, and return restoration.
- [x] Goals, score countdown, bonus selection, and next-level routing.
- [x] Bonus game movement, prizes, and return.
- [x] Marine Pop and Sky Pop stages.
- [x] King Totomesu, Dragonzamasu, Hiyoihoi, Biokinton, and Tatanga.
- [x] Death, time up, game over, continue, and title return.
- [x] Fake Daisy, final rescue, hangar, ship, credits, THE END.
- [x] Win count, expert unlock, and twelve-level select.

## Original presentation and audio

- [x] Exact 160x144 title, menus, HUD, gameplay, rooms, pause, bonus, deaths,
  bosses, endings, and credits.
- [x] World tile overlays, animated backgrounds, metasprites, priority, and
  cadence.
- [x] Original four-channel music/effect driver and every program.
- [x] SDL audio output, volumes, pause/resume, channel ownership, and no stuck
  voices.
- [x] Original render captures and audio semantic/PCM audits.

## Reference enhancements

- [x] Responsive airborne direction reversal.
- [x] Airborne run acceleration.
- [x] Crouched airborne steering.
- [x] Three-tick coyote time.
- [x] Smooth ledge-fall gravity.
- [x] Reversal-jump lock fix.
- [x] Vehicle damage recovery fix.
- [x] Star defeat score feedback fix.
- [x] Fast level-end score conversion.
- [x] Polyphonic sound effects.
- [x] Two press-fired Superballs.
- [x] Axis-separated Superball reflection.
- [x] Independent infinite lives accessibility option.
- [x] Persist independent BehaviorPreset, WorldPolicy, ViewLayout, zoom, and
  granular Custom settings without conflating Expanded world behavior with the
  Enhanced preset.

## Expanded entity model

- [x] Create persistent identities for every authored spawn at level start.
- [x] Separate existence, activation, simulation, visibility, and rendering.
- [x] Preserve entity state through camera departure and return.
- [x] Replace camera-edge activation with world-space encounter triggers.
- [x] Implement visible entrance policies without unexplained pop-in.
- [x] Implement reviewed territory shapes and boundary responses.
- [x] Preserve parent/child identity and bounded projectile lifetimes.
- [x] Define death, checkpoint, room, pipe, and level reset behavior.
- [x] Define boss arena, gate, autoscroll, and ending policies.
- [x] Prove camera size and zoom do not alter deterministic game outcomes.

## Actor policy audit

- [x] Classify IDs `00-0F` and every direct/scripted context.
- [x] Classify IDs `10-1F` and every direct/scripted context.
- [x] Classify IDs `20-2F` and every direct/scripted context.
- [x] Classify IDs `30-3F` and every direct/scripted context.
- [x] Classify IDs `40-4F` and every direct/scripted context.
- [x] Classify IDs `50-5F` and every direct/scripted context.
- [x] Classify IDs `60-62` and every direct/scripted context.
- [x] Implement and test every row in `docs/ACTOR_POLICY_WORKBOOK.md`.
- [ ] Complete normal and expert expanded-mode encounter playtests.

## Expanded rendering and cameras

- [x] Render arbitrary visible terrain columns and valid vertical world rows.
- [x] Render persistent entities by world/camera transform.
- [x] Implement native-resolution widescreen, ultrawide, and fullscreen.
- [x] Implement arbitrary zoom and a real zoomless mode.
- [x] Define supported zoom range and level-edge composition.
- [x] Implement responsive expanded HUD layouts.
- [x] Implement high-refresh interpolation independent from simulation.
- [x] Make interpolation optional, force non-interpolated presentation to 60 Hz,
  and expose bounded 60/120/144/165/240 Hz interpolated limits.
- [x] Default to an SDL texture-atlas backend while retaining a selectable,
  optimized CPU raster fallback over the same render commands.
- [x] Block inactive interactive windows without simulation catch-up.
- [x] Implement free world pan/zoom without activation mutation.
- [x] Add trigger, territory, lifecycle, collision, room, and camera overlays.
- [x] Validate 1080p, 1440p, 4K, ultrawide, and unusual resizable windows.

## Input, persistence, and application

- [x] Direct-domain `main.cpp` with no `Application`/`App` aggregate.
- [x] Visible input/step/render phases in the host loop.
- [x] Keyboard/controller operation and controller-only menu flow.
- [x] Hot-plugging, two action profiles, rebinding, and persistence.
- [x] Buffered rising edges independent from render cadence.
- [x] Fullscreen, resize, zoom, and display controls.
- [x] Settings schema migration and safe autosave.

## F1 tools and replay

- [x] Game/player/vehicle/flow/event inspector.
- [x] Entity identity, lifecycle, activation, territory, and parent inspector.
- [x] Content/provenance and campaign accountability inspector.
- [x] Original/Expanded policy and camera inspector.
- [x] Audio channels, voices, meters, and audition.
- [x] Replay record/playback, pause, single-step, and explicit state setup.
- [x] Policy/rules identity in deterministic replay metadata.
- [ ] Add linked actor inspection: select/filter a live entity row, highlight
  its authored spawn and current territory in-world, and copy one compact
  diagnostic record containing stable entity/spawn IDs, actor state, position,
  lifecycle, entrance, parent, and territory.

## Final gates

The first ordinary Expanded playtest reopened the following work. Detailed
reports and acceptance criteria are in `docs/PLAYTEST_DEFECTS.md`; repair them
in order so one presentation correction cannot conceal another.

- [x] PT-001 keep transient effects in world coordinates and render them through
  exactly one active-camera transform.
- [x] PT-002 render power-ups and actors from their live scripted sprite IDs.
- [x] PT-003 replace frozen dormant previews with real per-family expanded
  activation and persistence behavior.
- [x] PT-004 fix the midair fall acceleration reset after a long descent.
- [x] PT-005 vertically center the stage in Expanded follow/full-level views.
- [x] PT-006 distribute the widescreen HUD and anchor pause responsively.
- [x] PT-007 reproduce and fix the remaining natural-play block coin animation.
- [x] PT-008 make clean defaults windowed and set the local profile to 1280x720.
- [x] PT-009 categorize settings and debug UI; remove infinite lives from the
  enhancement preset.
- [x] PT-010 add level/pipe selection and the missing public playtest inspectors
  and overlays.

- [x] Strict Debug build and all tests.
- [x] Strict Release build and all tests.
- [x] ASan/UBSan build and all tests.
- [x] ROM accountability, actor catalog, and music catalog audits.
- [x] Original/reference semantic comparison suite.
- [x] Render and audio acceptance passes.
- [x] SDL virtual-controller application smoke.
- [x] Public-only isolated clean-checkout build/test.
- [ ] Normal and expert Original controller playthroughs.
- [ ] Normal and expert Expanded controller playthroughs at several zooms.
- [x] Triage and close WPT-001 through WPT-033 from the 2026-07-20 Expanded
  widescreen/Wide-view campaign report.
- [x] Complete the dedicated post-functionality architecture, naming,
  readability, and comment-style pass in
  `docs/POST_FUNCTIONALITY_FINISHING_PASS.md`, preserving the public release as
  an exact behavioral baseline.
  - [x] Simplify the desktop entry point into explicit load/initialize,
    begin-frame, fixed-step, render, persistence, and cleanup paragraphs without
    introducing an aggregate application owner.
  - [x] Replace the generic flow and actor buckets with concrete phase,
    lifecycle, policy, interpreter, movement, contact, and spawning domains.
  - [x] Decode actor commands, movement/collision traits, score/audio events,
    player/power-up frames, and bonus prizes into semantic game values.
  - [x] Split oversized content, presentation, debug, controls, audio, settings,
    scenario, and host files only at concrete responsibility boundaries.
  - [x] Validate 68/68 scenario traces and 546/546 presentation captures exactly
    against `47d3b08`; document newer sibling-reference drift separately.
  - [x] Pass strict Debug/Release/ASan, controller, audio, render, distribution,
    working-tree clean snapshot, Emscripten, and browser smoke gates.
- [x] Documentation and legal-boundary audit.

## Distribution and website release

- [x] Define the SML Modern public content boundary and keep both reference
  repositories outside the website build and runtime graph.
- [x] Decode title/bonus presentation recipes, pause/game-over/time-up layouts,
  credits, ending messages, bonus animation selections, prize rotations, and
  final-ending tiles from the user ROM with provenance.
- [x] Remove the packed star actor program from gameplay source and consume the
  shared semantic actor catalog in the dedicated power-up slot.
- [x] Add source, history, executable-marker, and ROM-byte distribution audits.
- [x] Add a browser-callable direct-domain lifecycle without introducing an
  aggregate `Application`/`App` owner.
- [x] Add the SML Modern Emscripten target and browser-owned RAF scheduling.
- [x] Add local ROM verification, memory handoff, audio resume, and ROM-hash
  namespaced IndexedDB persistence.
- [x] Add the generic SML Modern catalog card and playable route without
  cartridge-derived screenshots.
- [ ] Publish and pin the audited SML Modern commit as the GPL corresponding
  source before reproducible public deployment.
- [x] Add SML Modern bundle audit and Chromium GPU/CPU, interpolation,
  visibility, controls, persistence, resize, and fullscreen smoke coverage.
- [x] Pass native, sanitizer, clean-checkout, WASM, and browser release gates.
- [ ] Obtain qualified IP review before marking the public catalog entry
  playable.
