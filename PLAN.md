# Clean Native Super Mario Land implementation plan

## Mission

Build a complete clean C++20 reimplementation of Super Mario Land World Rev A.
It must reproduce every meaningful reachable original feature, carry forward
every enhancement shipped by the fidelity-oriented native reference port, and
add a true native expanded-world mode with arbitrary zoom and persistent actor
state.

This is a clean implementation, not a cleanup branch of the reference port.
Use the reference as an executable specification and reuse evidence through
focused semantic tests. Do not copy its large private simulation class, encoded
state ownership, original slot array, or assembly-shaped update structure.

## Repository roles

```text
native-gb-super-mario-land-modern  clean implementation under this plan
native-gb-super-mario-land         fidelity-oriented executable reference
native-gb-super-mario-land-re      private evidence and scenario corpus
GBRE                               mapping and comparison workbench
native-gb-tetris-modern            clean application/style reference
```

The modern repository must not link the other projects at runtime. The player
supplies only the validated ROM.

## Non-negotiable code shape

Follow `AGENTS.md` and the committed direct-domain shape of Tetris Modern.

- Transparent structs, concrete enums, plain arrays/vectors, and free functions.
- `GameState` is the explicit deterministic gameplay root.
- No aggregate `Application` or `App` struct that hides all program domains.
- `main.cpp` owns independent domains directly and shows the three host-frame
  phases in the loop.
- Comments introduce cohesive paragraphs of code and explain meaningful intent
  or ordering.
- No generic ECS, inheritance hierarchy, service locator, event-bus framework,
  dependency injection, getter walls, or manager-of-managers architecture.
- Mostly flat modules with cohesive files around 300-500 lines where practical.
- No Game Boy addresses, memory aliases, packed dispatcher values, or raw ROM
  offsets in ordinary gameplay ownership.

The result should read like a small native game written from first principles,
not like a framework built to contain a port.

## Immutable ROM content

Support only the 65,536-byte World Rev A ROM identified in `README.md`. Reject
wrong size, metadata, checksum, revision, or hash with a precise error.

Extract one immutable typed content catalog containing:

- four world tile sets, fonts, palettes, player graphics, actor metasprites,
  title/menu/HUD/bonus/ending layouts, and animation descriptors;
- all twelve level streams, source-screen provenance, collision roles, block
  items, pipe records, all 18 auxiliary-room routes, checkpoints, goals,
  vehicle-stage metadata, and presentation animation records;
- all normal/expert spawn streams and the complete 99-entry actor catalog;
- decoded actor configuration, hit replacement, script, and command data;
- title attract recordings and demo inputs;
- all 19 music programs, instruments, wave/noise data, and sound effects.

Every catalog object records source provenance and validates bounds. Gameplay
and rendering consume named objects, never cartridge offsets.

Cartridge-authored presentation includes text and the selection and arrangement
of visual tiles, not only decoded 2bpp pixels. Title and bonus write recipes,
pause/game-over/time-up layouts, credits, ending messages, bonus animation
selections, prize rotations, and final-ending objects therefore belong in the
runtime-decoded catalog. Packed actor bytecode must be decoded once into
semantic commands and shared by every runtime slot that consumes it.

## Deterministic game domains

The headless game consumes immutable content, a rules/policy value, explicit
step input, and deterministic random samples. It publishes semantic events.

Recommended concrete domains:

- `GameState`: title, campaign session, current location, flow, and tick state;
- `Player`: Mario form, movement, collision, damage, invulnerability, and pose;
- `Vehicle`: Marine Pop/Sky Pop movement, shots, damage, and autoscroll state;
- `World`: current level/room, mutable terrain, blocks, pipes, checkpoints, and
  coordinate transforms;
- `Entity`: persistent identity, actor kind, lifecycle, transform/script state,
  position, movement, health, and actor-family state;
- `EntityWorld`: authored spawn identities, live entities, children, items,
  projectiles, floaties, fragments, and deterministic update ordering;
- `ActivationPolicy`: Original or Expanded trigger and simulation decisions;
- `Camera`: original follow/locks, expanded follow, and independent debug view;
- `Flow`: title/demos, starts, death, completion, bonus, bosses, ending, credits,
  game over, continue, expert unlock, and level select;
- `GameEvents`: semantic audio, animation, effect, transition, and persistence
  facts produced by gameplay.

Do not force each bullet into a class. Prefer a transparent struct plus focused
free functions when it is easier to trace.

## Complete original mode

Implement every reachable original feature:

- title, selections, all attract demos, interruption, expert unlock, and level
  select after two wins;
- all twelve levels, normal/expert spawns, all rooms and pipe routes;
- exact Mario movement, variable jump, run/reversal rules, crouch, terrain
  probes, blocks, items, power-ups, Superball, star, damage, death, and pause;
- original camera/streaming, checkpoints, timers, score, coins, lives, continues,
  goals, bonus game, transitions, game over, and time up;
- all 99 actor definitions, reachable commands, transformations, platforms,
  support actors, projectiles, contacts, scoring, and original nine-slot behavior;
- Marine Pop, Sky Pop, all five bosses, boss gates, Fake Daisy, final rescue,
  spaceship, credits, THE END, and return to title;
- original 160x144 composition, animation cadence, sprite priority, and palettes;
- all music and sound effects through the shared native Game Boy audio library.

Original mode preserves actor activation, slot exhaustion, offscreen retirement,
respawn, room reset, camera locks, autoscroll, and screen-relative actor commands
when observable. It remains a regression target independent from expanded mode.

## Required reference enhancements

Carry forward each current reference enhancement as an explicit setting:

- responsive airborne direction reversal;
- begin running while airborne;
- remain crouched while steering in air;
- three-tick coyote-time jump grace;
- smooth ledge-fall gravity using the original post-apex curve;
- fixed reversal-jump input lock;
- fixed vehicle damage recovery;
- deterministic star-defeat score feedback;
- fast level-end score conversion;
- polyphonic native sound effects while original channel stealing remains
  available;
- two active press-fired Superballs;
- axis-separated Superball reflection;
- infinite lives as an independent accessibility setting.

Preserve original behavior as a selectable preset. Native fidelity fixes apply
to every preset and are not mislabeled as enhancements.

## Orthogonal settings axes

Do not build separate Original and Expanded content catalogs or spawn decoders.
There is one immutable authored level model and one ordered set of spawn records.
Runtime configuration has independent axes:

- `BehaviorPreset`: Original, Enhanced, or Custom rules and enhancements;
- `WorldPolicy`: Original streaming or optional Expanded persistence;
- `ViewLayout`: original frame, native widescreen/fullscreen, or free debug;
- zoom and camera settings permitted by the selected world/view policies.

This allows Enhanced movement with Original spawning, Original movement with
Expanded persistence, or fully customized combinations. Non-original behavior
remains optional and saved explicitly. Replay metadata records behavior and
world-policy identity whenever either affects deterministic outcomes.

Original streaming consumes the shared spawn records through the faithful
progress cursor, slot budget, and retirement rules. Expanded persistence seeds
stable entity identities from those same records and applies world-space
activation, territory, lifetime, and reset policies. These are two runtime
materialization policies over one source of content, not two content models.

## Expanded persistent-world mode

Expanded mode fills native widescreen, ultrawide, fullscreen, and arbitrary
resolution targets. Zoom can be adjusted continuously or by sensible steps;
zoomless means the viewport is not forced to preserve the original 160x144
extent or integer scale. More world is genuinely visible.

Expanded gameplay has explicit semantics:

- Camera visibility never activates or retires entities.
- Every authored spawn record receives a stable identity and lifecycle.
- Activation uses world-space player progress, regions, events, or actor-family
  triggers rather than the visible right edge.
- Once activated, an entity persists until gameplay defeats, consumes,
  transforms, completes, or explicitly resets it.
- Actors do not vanish merely because the camera no longer sees them.
- Actors that would distort the level by roaming indefinitely may receive a
  territory comparable to their original encounter area.
- Territory response is chosen per actor: reverse, idle, patrol, return, perch,
  orbit, relaunch, sleep, or an authored terrain boundary.
- Visible activation uses an actor-appropriate entrance or pre-existing pose;
  avoid unexplained pop-in.
- Children and projectiles retain parent/owner identity and explicit lifetime.
- Boss arenas, autoscroll stages, pipe rooms, gates, and ending scenes use
  specialized but explicit policies.

The per-actor audit is mandatory. `docs/ACTOR_POLICY_WORKBOOK.md` tracks all
actor IDs and the direct spawn contexts that must be classified and tested.

Expanded mode should preserve recognizable local encounter timing and danger,
not blindly run every level actor from tick zero. An inactive entity can exist
persistently without simulating. Once triggered it normally remains simulated;
exceptional interest suspension must preserve exact state and be documented.

## Cameras and coordinate spaces

Keep these spaces explicit:

- authored tile/level coordinates;
- deterministic world pixels;
- room-local pixels where a room genuinely owns a separate space;
- camera/view coordinates;
- native logical rendering coordinates;
- final host pixels.

Original camera behavior is one policy. Expanded follow and free debug cameras
are separate policies over the same world state. Arbitrary debug pan/zoom must
never mutate activation unless the user explicitly requests a policy preview.

## Rendering

Provide:

- exact original 160x144 rendering with lossless integer scaling;
- aspect-correct resizable windowing and borderless fullscreen;
- expanded native-resolution terrain and entity rendering at 1080p, 1440p, 4K,
  ultrawide, and unusual window sizes;
- arbitrary zoom with crisp nearest-neighbor cartridge art;
- optional high-refresh interpolation that never changes fixed-tick outcomes;
- a shared command stream with selectable GPU-atlas and CPU-raster backends;
- a hard presentation-rate ceiling independent from best-effort vsync, with
  non-interpolated rendering fixed to a 60 Hz maximum;
- responsive HUD layouts that do not cover expanded gameplay;
- original, expanded, and free/debug camera inspection;
- reduced-motion and reduced-flash settings where effects are added.

Do not render a stretched 160x144 texture and call it widescreen. Decode and
draw every visible world column and entity against the actual expanded view.

## Audio

Use `gb-audio` and port the SML-specific driver cleanly. Original mode retains
four-channel ownership, priority, interruption, pause, and music restoration.
Enhanced polyphony runs accepted effect programs as independent voices without
changing music-driver timing. Volumes are independent at the host mix boundary.

## Input, settings, and application

Use SDL 3 through Gubsy. Support keyboard/controller play, hot-plugging,
rebinding, persistent profiles, controller-only navigation, fullscreen, and
zoom controls. Keep ImGui controller navigation from stealing game input.
Buffer rising edges until a fixed simulation step consumes them.

`main.cpp` directly owns all domains. Its loop must visibly perform:

1. host clock/event/input collection;
2. zero or more deterministic game steps;
3. one render/present and host-frame pacing pass.

No `Application` aggregate may replace this explicit graph.

## F1 development interface

Expose the clean semantic domains:

- session, flow, player, vehicle, camera, timer, score, and events;
- entities by persistent ID, authored spawn, lifecycle, activation reason,
  territory, parent/children, and visibility;
- collision tiles, block items, pipe routes, checkpoints, triggers, camera
  bounds, activation regions, and territory overlays;
- Original/Expanded activation policy comparison;
- arbitrary world pan and zoom without simulation mutation;
- deterministic replay, pause, step, and explicit state setup;
- immutable catalogs and ROM provenance;
- audio channel/voice state and audition;
- settings, controls, display, timing, and accessibility.

Do not embed mGBA, private scenarios, WRAM editors, or assembly views.

## Verification

Convert reference evidence into focused domain tests and semantic vectors.
Required coverage includes:

- content identity, bounds, provenance, and campaign accountability;
- Mario, vehicle, terrain, item, projectile, scoring, timer, and flow rules;
- all levels, rooms, pipes, bosses, demos, endings, music, and effects;
- every actor definition, command, hit path, transformation, and support chain;
- original slot/activation/despawn behavior;
- every expanded actor-policy decision and direct spawn context;
- no camera-induced activation at multiple aspect ratios and zoom levels;
- persistent state through camera departure/re-entry, rooms, death, checkpoints,
  pause, and level restart;
- deterministic replay identity including rules and world-policy identity;
- render landmarks at original size and expanded resolutions;
- controller-only application smoke and clean-checkout builds.
- source and binary distribution audits which reject cartridge media, private
  runtime markers, authored presentation strings, and nontrivial ROM byte runs;
- browser-only lifecycle, visibility, persistence, audio-resume, GPU/CPU,
  interpolation, resize, fullscreen, and controller tests.

Run strict Debug, Release, and ASan/UBSan builds. ROM-independent tests must run
without private siblings. ROM-backed tests register when the ignored supported
ROM is present.

## Execution order

1. Establish build, content, game, video, audio, settings, frame, and test
   boundaries in the Tetris Modern shape.
2. Port ROM validation and immutable content extraction with accountability.
3. Implement original title-to-ending game domains and focused tests in
   dependency order, using the reference rather than copying it.
4. Finish original rendering, audio, input, persistence, controllers, and F1
   inspection.
5. Port and independently test every existing SML enhancement.
6. Introduce persistent entity identity and world-space activation without
   changing Original mode.
7. Audit and implement expanded policy for every actor and spawn context.
8. Implement expanded cameras, zoomless/native layouts, HUD, and full-world
   inspection.
9. Complete replay, differential, render, audio, controller, sanitizer, and
   clean-checkout gates.
10. Perform normal/expert Original and Expanded controller playthroughs and fix
    every concrete defect found.
11. Integrate SML Modern as the sole Mario website runtime: verify the ROM in
    the browser, load a pinned GPL-covered WASM build only afterward, use the
    browser compositor for scheduling, and publish matching source/build inputs.
12. Run the distribution-boundary and browser-bundle gates, publish the exact
    corresponding-source pin, and obtain qualified IP review before deployment.

## Definition of done

The goal is complete only when:

- every original level, room, actor, rule, flow, screen, song, and effect is
  implemented and reachable through ordinary play;
- every shipped reference enhancement is present and configurable;
- Original mode is a trustworthy semantic and presentation regression target;
- Expanded mode supports arbitrary native viewport sizes and zoom without
  camera-driven gameplay;
- every actor/spawn has a reviewed expanded policy and automated coverage;
- persistent entities never pop, vanish, reset, or roam destructively without
  an explicit documented rule;
- `GameState` and the main loop retain the required direct C+- shape;
- no placeholder, copied reference core, encoded memory model, or unexplained
  tolerance remains;
- strict builds, all tests, clean-checkout validation, and controller
  playthroughs pass;
- documentation accurately describes controls, modes, architecture, behavior
  differences, ROM requirements, and legal boundaries.
- no reference implementation is linked, fetched, or shipped by the website;
- the hosted SML Modern JavaScript/WASM has matching corresponding source and
  passes the cartridge-byte and authored-expression bundle audit.
