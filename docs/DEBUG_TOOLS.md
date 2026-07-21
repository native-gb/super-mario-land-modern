# F1 settings and F2 developer tools

F1 opens the deployed settings workspace used by ordinary players. F2, or
launching with `--tools`, opens the packed tester workspace. The developer tools
are a host-side observer over the same transparent `GameState`, immutable
content, audio output, settings, and replay values owned directly by `main.cpp`.
They do not create a second simulation or activate entities merely because they
are visible in a window.

Two workspace presets provide deliberate first-open placement at every host
size. **Deployed** uses the Tetris Modern three-column shape: launcher and
display controls at left, enhancements in the middle, and controls at right.
**Tester** tiles the launcher, display controls, debug-draw toggles, live game
state, level/pipe setup, and actor/collision table across a 1280x720 window. F2
and `--tools` select Tester directly. The launcher and Debug menu can also
switch presets or re-arrange the current preset after windows have been moved
manually.

World overlays can independently show the tile grid and collision roles, live
block contents, authored spawn points, activation thresholds, territory bounds,
lifecycle labels, active actor bounds, Mario contact bounds, terrain probes,
pipe and room identity, the current view, and the faithful 160-pixel Original
stream observation. Launching with `--tools` enables the trigger, territory,
and lifecycle set initially. Selected overlays remain above gameplay when F1 or
F2 hides every tool window, while ImGui windows remain above the overlays. F3
toggles the selected set without changing any individual selection. Every
overlay remains an observer and free-camera motion cannot affect it.

The game inspector exposes campaign flow, complete player movement and
jump/smooth-fall state, frame and timer cadence, vehicle state, camera values,
and semantic events from the latest fixed step. The level/actor/collision pane
exposes stable identity, lifecycle, entrance and lifetime policies, trigger
distance, territory response, visibility, parent identity, mutable blocks, and
every authored pipe route. The content pane reports the supported ROM hashes,
decoded catalog counts, per-level source byte totals, and actor provenance. The
audio pane reports channel meters and permits direct audition of all decoded
music and effect families.

Authored overlay labels use `W<world>-<stage>:R<record> E<entity>`. The spawn
record and entity ID are deterministic across level reloads, and an authored
actor keeps them through replacement and defeat scripts. Runtime children use
the visibly separate `dyn E...` range.

## Future linked actor inspection

The entity table and world overlays currently expose the same stable identity,
but they are not interactively linked. A future inspector pass should allow a
row to be selected or filtered, highlight both that live actor and its authored
spawn/territory in-world, and provide a copy button for one compact diagnostic
record. That record should include the human level/record label, stable entity
ID, current and authored actor IDs, position and home, lifecycle, entrance,
parent, visibility, trigger, and territory. This is tooling only; it must not
change simulation or become a prerequisite for per-spawn policy data.

## Deterministic replay

Recording captures a typed `GameState` snapshot followed by fixed-step semantic
inputs. Playback restores that snapshot; it never serializes object bytes or
host resources. A replay identity includes the schema, supported ROM SHA-1,
behavior preset, granular enhancements, world policy, view layout, and zoom.
Playback is rejected if any of those values differ.

Pause and single-step operate at the fixed simulation boundary. Recording and
playback are currently session-local developer facilities.

The semantic state-setup pane starts any of the twelve levels in normal or
expert mode at one of its six authored checkpoint slots. It can also launch
every pipe route belonging to the selected level through the ordinary pipe
entry transition. Player form, lives, coins, score, and timer are explicit
typed fields. Applying a setup calls the ordinary level/start and entity-reset
contracts before those fields are set; it does not patch opaque memory,
construct alternate content, or bypass the selected Original/Expanded policy.
Starting a selected level or pipe route resumes simulation immediately. The
setup clears stale input and the prior session replay, and resets audio so a
new recording begins from one unambiguous state; pause remains available as a
separate runtime control.

On-disk replay persistence remains a future tooling task; it is not required
for deterministic session capture and playback.

## Settings

Behavior, population policy, view layout, and zoom remain independent controls.
Changing a granular enhancement selects the custom behavior preset. Tool edits
update the live game and audio volumes immediately and use the normal settings
save path when the host exits.

The Display pane includes common 4:3, 16:9, and 1080p window presets plus an
explicit fullscreen/windowed toggle. These controls change only the host window;
the selected Original or expanded view policy remains independent.
