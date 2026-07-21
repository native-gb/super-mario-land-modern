# Native GB Super Mario Land Modern

Clean, domain-oriented C++20 reimplementation of the 1989 Game Boy release of
Super Mario Land. The player supplies a verified World Rev A cartridge. The
application extracts required graphics, levels, actors, presentation text,
music, and sound at runtime; it does not emulate the Game Boy CPU or reproduce
its memory layout.

This repository is the clean implementation. The existing
`native-gb-super-mario-land` project remains the fidelity-oriented executable
reference while this project is developed, and the private `-re` sibling holds
reverse-engineering evidence and emulator scenarios.

## Product configuration

Original compatibility and native enhancements are independent settings axes,
not mutually exclusive versions of the content:

- **Behavior preset:** Original, Enhanced, or Custom movement, pacing, bug-fix,
  projectile, accessibility, and audio choices.
- **World policy:** Original streaming or optional Expanded persistent-world
  gameplay. Original streaming is the compatibility baseline.
- **View layout:** Original 160x144, native widescreen/fullscreen, or free debug
  view. Arbitrary gameplay zoom is enabled with Expanded world policy; a wider
  visual-only view may retain Original activation for comparison.
- **Camera follow:** centered by default, fixed 40% forward-biased, or SMW-style
  directional look-ahead, independent from world population and zoom.
- **Backtracking:** allowed by default for the global world, with an optional
  independent forward-stream lock.
- **Presentation:** GPU atlas or CPU raster backend, optional motion
  interpolation, vsync, and a bounded presentation rate. Simulation remains
  fixed at the cartridge-derived cadence in every combination.

All configurations consume the same immutable decoded level and spawn records.
The world policy decides how those records become runtime entities.

A clean launch uses the Expanded widescreen layout at 5x in a centered,
resizable 1280x720 floating window. Original 160x144 composition remains an
explicit Display setting and `--original-view` command-line option.

Expanded world policy is gameplay work, not just a wider renderer. Camera visibility
does not activate or delete actors. Each actor family receives a deliberate
world policy so expanded views preserve recognizable encounters without
unexplained pop-in or allowing every roaming enemy to abandon its original
part of the level.

## Development status

Active implementation. Exact ROM validation and the immutable campaign,
graphics, actor, demo, and audio catalogs are in place. The deterministic game
currently covers the common player, terrain, item, projectile, actor, room,
death, and goal paths; the native SDL/Gubsy host renders Original and Expanded
views. Exceptional campaign flow, exact presentation/audio, persistence, and
the final acceptance passes remain in progress. The completion contract lives
in [PLAN.md](PLAN.md), with evidence tracked in [TASKS.md](TASKS.md).

The primary design and release-boundary records are:

- [Architecture](docs/ARCHITECTURE.md)
- [Post-functionality finishing pass](docs/POST_FUNCTIONALITY_FINISHING_PASS.md)
- [Expanded world](docs/EXPANDED_WORLD.md)
- [Actor policy workbook](docs/ACTOR_POLICY_WORKBOOK.md)
- [Distribution boundary](docs/DISTRIBUTION_BOUNDARY.md)

## Supported ROM

```text
Title    SUPER MARIOLAND
Size     65,536 bytes
Revision 1 (World Rev A)
SHA-1    418203621b887caa090215d97e3f509b79affd3e
SHA-256  49fbd2f61f953d5ef28cab73e357e524c3009ad19fcf30f6a9ee0ae273be41dc
```

Place it at:

```text
roms/Super Mario Land (World) (Rev A).gb
```

ROMs and extracted assets are ignored and must never be committed.

Run the source and artifact boundary audit before distributing a build:

```text
./scripts/audit-distribution.py
./scripts/audit-distribution.py \
  --rom "roms/Super Mario Land (World) (Rev A).gb" \
  --artifact build-release/native-gb-super-mario-land-modern
```

## Build and run

The normal build uses sibling Gubsy and `gb-audio` trees when present. A public
checkout fetches their pinned revisions instead. To build and test:

```text
./scripts/build.sh dev
./scripts/test.sh dev
./scripts/compare-reference-semantics.sh
./scripts/compare-reference-controller.sh
./scripts/compare-expanded-controller.py
./scripts/compare-reference-presentation.sh
./scripts/compare-reference-audio.py
./build-debug/native-gb-super-mario-land-modern
```

The optional reference gates compare semantic traces, 546 presentation
captures, and all 19 music programs against the sibling evidence repositories.
See [`docs/REFERENCE_VALIDATION.md`](docs/REFERENCE_VALIDATION.md). Generated
traces, images, and ROM-derived data are temporary and never tracked.

Useful launch choices are deliberately orthogonal:

```text
--enhanced              select the Enhanced behavior preset
--expanded              select Expanded persistence and Expanded follow view
--widescreen            widen the view while retaining Original spawning
--fullscreen            start borderless fullscreen with a native-sized view
--zoom 0.5              choose logical-to-host pixel scale (0.125 through 8)
--width 1920 --height 1080
--smoke                 validate and decode the ROM without opening SDL
--render-smoke          render three level frames and exit
--tools                 open the arranged tester workspace
```

`--expanded` is only a command-line convenience: behavior, world population,
view layout, and zoom remain separate values in `GameRules`.
The default Expanded zoom is 5x: it fills a 720-pixel-tall window with the
original stage height while widening horizontal visibility from 160 to 256
source pixels at 1280x720. Zoom 1 remains the deliberate native-pixel/full-level
inspection mode.

Keyboard and controller bindings live in two persistent, switchable profiles.
Press Start+Select for the controller-navigable editor; F2 opens the packed
developer workspace and F3 toggles the selected world overlays without opening
or closing ImGui. See
[`docs/CONTROLS.md`](docs/CONTROLS.md) for defaults and persistence behavior.
The final human acceptance routes are specified in
[`docs/PLAYTEST.md`](docs/PLAYTEST.md).

Keyboard controls are arrows or WASD, Z/Space for jump, X/L/Shift for run,
Enter for Start, Backspace for Select, Escape to quit, F1/F2 for settings/tester
tools, F3 for debug overlays, F11 for fullscreen, and `+`/`-` for Expanded-view
zoom. Standard gamepads use the D-pad, south/east
face buttons, left trigger for run, right trigger for powerballs, Start, and
Back. The Controls window also lists detected devices and can rescan controllers
that a browser exposes only after their first button press. Gubsy stores the
binding profile under `data/runtime/`, which remains ignored.

In Free Debug view, drag with the middle mouse button to pan through world
coordinates and use the mouse wheel or `+`/`-` to change zoom. Camera motion is
presentation-only and cannot activate or retire actors.

Settings autosave atomically when changed. Top score and completed-campaign
count also persist there, retaining expert unlock after one completion and
twelve-level selection after two. Concurrent game processes merge those
monotonic values so a later exit cannot erase newer progress.

The Display window selects the GPU atlas backend (default) or CPU fallback,
vsync, and the presentation-rate ceiling. Interpolation is an optional
Enhancements setting. Disabling it renders current integer state directly and
forces a 60 Hz ceiling; enabling it exposes 60, 120, 144, 165, and 240 Hz.
Inactive suspension is independently configurable and defaults on; disabling
it continues background simulation under the same bounded presentation rate.
The Enhanced preset also replaces the bonus game's cartridge-authentic
horizontal ladder walk with a climbing pose and converts an already-fire flower
result from an empty prize to a 1-UP. Both choices remain independent toggles;
Original behavior is unchanged.
Marine Pop/Sky Pop can likewise use a sixteen-record projectile pool instead
of the cartridge's three records, and Dragonzamasu can use a single
rise/fire/return patrol rather than the original continuous rebound. These are
default Enhanced choices with separate toggles and deterministic fixed storage.

## Code layout

```text
src/content/       ROM validation and immutable typed extraction
src/game/          deterministic game, world, player, actor, and flow domains
src/video/         original and expanded composition, cameras, and effects
src/audio/         SML music/effect driver and SDL output
src/storage/       persistent player data
src/settings.*     presets and saved choices
src/frame.*        timing, buffered input, rendering, and frame helpers
src/window.*       SDL/Gubsy window, events, and display requests
src/main.cpp       direct domain ownership and explicit three-phase loop
tests/             domain, content, render, audio, controller, and policy tests
src/tools/         capture and world-policy audit adapters
```

## Legal boundary

This repository distributes independently written source, documentation, and
content decoders. It does not distribute Nintendo graphics, audio, maps,
presentation text, a ROM, assembly, emulator states, captures, or private
research material. Cartridge-authored expression is decoded only after the
user supplies and locally validates the supported ROM. The exact engineering
rules and automated checks are documented in
[`docs/DISTRIBUTION_BOUNDARY.md`](docs/DISTRIBUTION_BOUNDARY.md).

The only planned playable website runtime is this Modern implementation. The
fidelity reference and private evidence repositories are not build, fetch,
link, or runtime dependencies; assessing either repository for its own public
release is separate work.

Game names identify compatibility and do not imply affiliation or endorsement.
Original source and documentation are licensed under GPL-3.0-only; that license
grants no rights to third-party game content or trademarks. Hosted object code
must provide equivalent access to the exact corresponding source and build
scripts. Passing the repository audits is an engineering gate, not a legal
opinion, and public deployment remains subject to qualified IP review.
