# Post-playtest defect queue

This queue records defects found during the first ordinary Expanded playtest.
Fix and verify one numbered item at a time. A focused regression must accompany
each gameplay or presentation correction; completing one item must not hide the
remaining reports.

The second Expanded widescreen/Wide-view campaign report is tracked separately
in `docs/WIDESCREEN_PLAYTEST_2026-07-20.md`. Its WPT-001 through WPT-033 items
remain open and must not be inferred closed from the first queue below.

## Repair order

### PT-001: Expanded transient effects mix world and stream coordinates

Breaking a block in one part of the full-level view can draw its destruction
fragments far to the left. Block fragments are born in stream-relative X but
presentation treats that X as independent of the selected view. Audit every
transient actor and effect so simulation stores an explicit coordinate domain
and presentation performs exactly one camera transform.

Acceptance:

- fragments originate at the broken block in Original, Expanded follow, and
  full-level/free-camera views;
- moving the expanded camera changes only the presentation transform, not the
  simulated fragment position;
- block bounces, score and coin floaties, power-ups, projectiles, vehicle
  shots, death sprites, and other transients pass the same coordinate audit;
- interpolation never blends values expressed in different coordinate spaces.

Closed (2026-07-20): block fragments now remain in world coordinates and the
active camera is applied once in presentation. Expanded score and coin
floaties also retain their world anchor, while Original floaties deliberately
remain attached to the cartridge stream. Vehicle shots retain their reviewed
vehicle-encounter screen coordinate and are converted to world position using
the interpolated scripted stream. Block bounces, power-ups, superballs, death,
entities, and player state are world-backed. Regressions cover a camera move,
an independently advancing stream, and Original stream-relative behavior.

### PT-002: Power-ups and other sprites use the wrong identities

The first World 1-1 mushroom question block releases a bug-like enemy image,
and the expanded view exposes other suspicious or incorrect sprites. The
dedicated power-up simulation tracks its live scripted `sprite`, but
presentation currently indexes the metasprite catalog using its actor ID.
Waiting-actor preview art must also not be mistaken for live actor state.

Acceptance:

- small Mario's first World 1-1 power-up visibly emerges as a mushroom;
- Super/Fire Mario receives the flower emergence and animation;
- mushroom, heart, flower, and star use every scripted sprite change;
- active enemies and other transient actors use their live scripted sprite;
- the one-tick retained slot state, motion, collision, and collection timing
  continue to match the reference.

Closed (2026-07-20): presentation now indexes the metasprite catalog with the
dedicated item's live `sprite` field. ROM-backed mushroom and star regressions
hold the actor ID independently and verify the selected metasprite parts.
Ordinary active entities already render their live scripted sprite; misleading
waiting previews are removed under PT-003.

### PT-003: Expanded view shows frozen, non-interactable enemies

The full-level view renders waiting actors through a generic dormant-preview
policy. They look like enemies but are neither active nor interactable, and
some previews use misleading art. Expanded mode needs real lifecycle policy,
not visible frozen spawn slots.

Acceptance:

- waiting actors are never rendered as generic frozen previews;
- inhabitants that should already occupy a territory are active, simulated,
  interactable, and constrained by an actor-specific persistence policy;
- entrance-dependent actors stay hidden until their meaningful entrance
  (falling from above, emerging from terrain, launching from a perch, etc.);
- each enemy family is reviewed for activation, persistence, roaming bounds,
  despawn/reset behavior, and fidelity impact in both content-spawn modes.

Closed (2026-07-20): waiting entities no longer participate in ordinary
presentation. Already-present persistent inhabitants and fixtures, including
fixture launchers, activate and simulate from level start under Expanded
policy; their reviewed territories keep patrol actors near their authored
encounters. Falling, rising, pipe, parented, transient, and arena actors remain
hidden until their explicit player-progress or parent entrance. Exhaustive
policy tests cover all 99 actor IDs and verify that waiting is never visible.

### PT-004: Falling acceleration resets after a long descent

Mario can fall for roughly five blocks, abruptly stop in midair as vertical
velocity reaches zero, and then begin falling again. This is not the ordinary
smooth ledge-walk-off case. Capture the vertical state on every tick around the
stall and compare the recent reference correction; the fall curve or its
acceleration state appears to be reset at a state handoff.

Acceptance:

- a long uninterrupted fall never returns to zero vertical displacement in
  midair;
- the curve/accumulator hands off without restarting at its apex;
- fresh ledge walk-offs retain their intended initial acceleration;
- Original behavior without the optional smooth-fall enhancement is unchanged.

Closed (2026-07-20): the final ordinary falling-curve step now marks enhanced
gravity as already terminal before floor settlement. It therefore continues
at three pixels per tick instead of constructing a new smooth-fall curve at
its zero-displacement apex. A focused regression begins at the last authored
fall step and verifies both the enhanced handoff and unchanged Original fall.

### PT-005: Expanded follow is not vertically stage-centered

Expanded/full-side views center Mario horizontally but leave the fixed-height
stage anchored at the top of a tall viewport. Follow layouts should center the
stage vertically. This is stage composition, not vertical player tracking, and
must remain independent from actor activation.

Acceptance:

- Expanded follow and full-level views place the center of the stage at the
  vertical center of the available world view, including views taller than
  144 pixels;
- the vertical position is stable while Mario jumps or falls;
- Original 160x144 and freely panned debug layouts retain explicit behavior;
- rooms, vehicle stages, bosses, endings, and HUD placement are reviewed.

Closed (2026-07-20): non-debug Expanded layouts derive a stable vertical
origin from the difference between the logical viewport and the 144-pixel
stage. The world strip is centered without tracking Mario. Original resets to
Y zero and free debug retains its independently panned Y. Camera and
presentation regressions cover a 1920x1080 zoomless view and an ultrawide
zoomed-out view.

### PT-006: Wide HUD and pause layout remain fixed to the left

In widescreen, score, lives, coins, world, time, and the pause label retain the
original 160-pixel coordinates at the left edge. Original mode remains
cartridge-exact, while expanded layouts need a responsive screen-space HUD that
uses the available width and anchors pause intentionally.

Acceptance:

- expanded HUD groups are legible and distributed across the viewport;
- pause is centered or otherwise intentionally anchored in the expanded
  composition rather than left at original coordinate 89;
- HUD elements remain in screen space while the world camera pans or zooms;
- Original 160x144 coordinates and tiles remain unchanged.

Closed (2026-07-20): Expanded layouts use a two-row cartridge-font HUD split
into five equal-width groups for Mario/score, lives, coins, world, and time.
The pause layout is centered horizontally and follows the bottom of the
vertically centered native stage. Both remain screen-space. Original continues
to consume the decoded 20-column HUD and the exact pause coordinate `(89,133)`.

### PT-007: Block-released coins do not all animate

Some coins knocked out of question or multi-coin blocks appear static instead
of cycling through the original four-frame coin sequence during their upward
float. Reproduce ordinary one-coin and multi-coin blocks independently. Verify
the semantic movement phase, selected sprite tile, and rendered frames rather
than assuming this is only a timing issue.

Acceptance:

- every block-released coin cycles `F7, F8, F7, F6` throughout its visible arc;
- ordinary question blocks and repeated multi-coin hits use the same cadence;
- the award, sound, upward movement, lifetime, and loose world-coin behavior do
  not change.

Initial audit (2026-07-20): ordinary and multi-coin blocks both call the same
`0xC0` floaty path. A focused presentation regression confirms phases zero
through three select `F7, F8, F7, F6`, and that the three distinct tiles raster
to distinct cartridge pixels. This left the natural block-release path and its
Expanded coordinate transform to verify before changing the shared cadence.

Closed (2026-07-20): natural one-coin and multi-coin head-hit simulations now
verify the live phase counter from creation through all four phases. Combined
with the ROM-backed tile/pixel regression and PT-001's Expanded world anchor,
the released coin remains animated at the block rather than leaving a static
or displaced image behind.

### PT-008: Window defaults and the current local display profile are wrong

A clean first launch must be windowed. The requested normal modern presentation
is Expanded widescreen at 1280x720; Original 160x144 remains an explicit mode.
The prior local profile had persisted `fullscreen=true`. Display mode and
window size need an obvious UI and predictable persistence rather than an
invisible interaction between command defaults, SML settings, and Gubsy display
state.

Acceptance:

- a clean profile starts in Expanded widescreen layout;
- clean and local profiles start in a floating 1280x720 window;
- fullscreen is entered only by an explicit saved choice, F11, command option,
  or display-menu action;
- windowed size and mode survive restart, and reset-to-default does not inherit
  a stale fullscreen value.

Closed (revised 2026-07-20): clean application settings select Expanded
widescreen at playable 5x zoom and windowed mode, guarded by default and camera
regressions. The host requests SDL's utility-window hint, restores a centered
resizable 1280x720 desktop window after Gubsy profile loading, and only then
honors an explicit fullscreen setting. This checkout's ignored SML and Gubsy
profiles select the same widescreen, windowed 1280x720 result. Original frame
and zoomless/full-level views remain deliberate display choices.

### PT-009: The ImGui launcher and settings are not categorized

The current `SML Modern` menu and launcher flatten normal settings, cheats, and
developer inspection into one list. Match the proven Tetris Modern shape:

- **Settings**: Enhancements, Controls, Display;
- **Debug**: one Debug Tools index;
- the small F1 launcher exposes the same two groups;
- enhancement controls use named sections for Controls, Bugfixes, Pacing,
  Audio, and Gameplay.

Infinite lives is not an enhancement preset member. Move it to an independent
playtest/accessibility or cheat control so applying Original or Enhanced never
silently changes it.

Closed (2026-07-20): the main bar and F1 launcher now expose Settings
(Enhancements, Controls, Display) and Debug (one Debug Tools index), matching
the Tetris Modern shape. The index owns state, entities, content, audio,
replay, setup, and a separate overlay window. Enhancement controls are grouped
under Controls, Bugfixes, Pacing, Audio, and Gameplay/accessibility. Infinite
lives is a top-level game rule persisted under its existing key; applying
Original or Enhanced leaves it untouched, as covered by a settings regression.

### PT-010: Essential SML playtest tools are missing or too shallow

Port the public, game-relevant tool coverage from the reference implementation
without copying its application structure:

- a twelve-level selector with Normal/Expert starts;
- direct launch of every authored pipe/auxiliary-room route;
- an indexed game inspector with pause, single-step, player movement state,
  jump/smooth-fall state, flow, timing, and events;
- a level/actor/collision inspector;
- overlay controls for tile grid and roles, block contents, pipe warps, authored
  spawn points, active bounds, Mario contact bounds, and terrain probes;
- display presets including 1280x720 and fullscreen/windowed control;
- the existing entity, ROM-content, audio, replay, and semantic setup windows
  retained under the Debug Tools index.

Acceptance requires reaching every tool from the categorized F1 UI. Level and
pipe launches must use public semantic setup/start functions, clear stale input
and replay state, reset audio appropriately, and never depend on private GBRE
artifacts.

Closed (2026-07-20): the categorized F1 launcher now reaches the display pane,
one Debug Tools index, the twelve-level Normal/Expert selector, and all authored
pipe routes. Pipe launch uses the public semantic setup and ordinary pipe-entry
transition; the host clears replay/input and resets audio after a successful
launch. The game inspector exposes movement, jump/smooth-fall, flow, timing,
camera, vehicle, and event state. The level/actor/collision pane exposes actor,
block, terrain, and pipe state. Independent overlays cover tile IDs/roles,
blocks, authored spawns, activation/territory/lifecycle and active bounds,
Mario bounds, live terrain probes, rooms/pipes, and both cameras. Display tools
include 1280x720 and explicit window/fullscreen control. Content, audio, replay,
and semantic setup tools remain available. A content regression launches all
18 decoded routes through the public helper.

## Verification discipline

After each item, run its focused tests and a short controller reproduction.
After PT-001 through PT-007, rerun the Original semantic and presentation gates
because these reports touch cartridge-visible behavior. The full strict build,
sanitizer, controller, and clean-checkout gates remain required after the queue
is empty.
