# Expanded world and zoomless mode

Expanded world behavior is an optional enhancement. It is selected separately
from Original/Enhanced movement and bug-behavior presets and separately from
window/fullscreen layout. Original streaming remains available with enhanced
controls; expanded persistence can also be tested with original player rules.

Both world policies consume the same decoded spawn records. They differ only in
how runtime entities are materialized, activated, retained, and reset.

## Product promise

Expanded mode is a true world-space version of Super Mario Land. A player may
use widescreen, ultrawide, fullscreen, or an arbitrary resolution and zoom out
far enough to see much more than the original Game Boy viewport. The renderer
fills the available view with actual level terrain and actors rather than a
stretched 160x144 scene or decorative side frame.

This changes what the player can observe, so activation and persistence must
be designed explicitly. The camera is not a gameplay trigger.

## Separate questions

For every authored actor or interactive object, answer independently:

1. Does a persistent identity exist before activation?
2. What world-space event activates it?
3. Is it visible while dormant?
4. Does it need an entering presentation?
5. What region may it inhabit after activation?
6. Does it simulate when far from Mario?
7. What happens if it reaches its territory boundary?
8. What permanently defeats or consumes it?
9. Which death, checkpoint, room, or level reset recreates it?
10. How do its children/projectiles inherit ownership and lifetime?

Do not use one boolean called `active` to answer all ten.

## Default expanded policy

The starting rule for an ordinary authored enemy is:

- Create a stable dormant entity from the spawn record at level start.
- Activate from the original encounter's world-space progress trigger, not the
  expanded camera edge.
- If the entity is already visible at activation time, use a natural entrance
  or make the dormant form visibly present before it begins moving.
- Preserve its state after activation even when it leaves the camera.
- Simulate it normally unless its reviewed family policy permits suspension.
- Constrain destructive roamers to an encounter territory derived from the
  original spawn, nearby terrain, and original activation/despawn window.
- Keep it defeated/consumed until an explicit reset policy says otherwise.

This is a default for review, not a rule to stamp onto all 99 actor IDs.

## Territory policies

Territories preserve the original location and pacing of encounters when the
original screen boundary no longer deletes actors.

Possible boundaries:

- authored terrain walls, ledges, pipes, and platform paths;
- a span derived from the original activation and retirement edges;
- a screen-template or encounter-region span;
- a boss arena or gate;
- a parent-relative orbit or support region;
- a room boundary;
- no territory for actors whose authored behavior already contains one.

Possible responses:

- reverse direction;
- wait, turn, then resume patrol;
- return toward a home point;
- sleep at the edge until Mario approaches;
- perch, orbit, bounce, or relaunch according to family behavior;
- retire a transient child while keeping its persistent source alive.

### Chibibo/Goombo example

An ordinary walking Chibibo should not walk through the entire level merely
because no 160x144 camera edge deletes it. Its expanded policy should derive a
small patrol territory comparable to the original encounter area. Terrain
walls and ledges still own normal movement. At an artificial territory edge it
can reverse using the same visible turn behavior as a terrain response.

The final bounds require playtesting per spawn context. A universal fixed
radius would ignore pipes, pits, neighboring encounters, and narrow platforms.

## Activation without pop-in

Choose the least surprising presentation supported by the actor:

- **Present but dormant:** plants, cannons, spikes, platforms, bosses, or other
  fixtures can exist visibly before their trigger enables behavior.
- **Fall or descend:** airborne hazards may enter from above the world view.
- **Rise or emerge:** plants, fists, bosses, and underground actors may use an
  authored surface or pipe.
- **Launch from a source:** fish, cannonballs, spores, fire, and support actors
  originate from a visible persistent source.
- **Approach from a territory boundary:** flyers may enter from a believable
  off-level or encounter edge.
- **Pre-activate outside the maximum intended player view:** acceptable only
  when the supported zoom range makes the entrance consistently invisible.

If arbitrary full-level debug view can reveal an inactive record, developer
overlays should show its trigger and lifecycle. Player-facing expanded mode
must never expose raw debug markers as a substitute for presentation.

## Persistent does not mean moving from tick zero

All authored entities may exist persistently without all of them simulating at
level start. Running every enemy from tick zero would allow walkers to leave
their encounters, shooters to fill the world with projectiles, scripted actors
to complete before Mario arrives, and bosses to enter invalid states.

Use the terms precisely:

- **exists:** has stable identity and retained state;
- **activated:** its encounter has begun;
- **simulating:** receives behavior ticks;
- **visible:** intersects the current camera;
- **rendered:** presentation chooses to draw it.

## Interest and suspension

The preferred first implementation keeps every activated ordinary actor
simulating because SML levels are small. Add suspension only when profiling or
gameplay shows a concrete need.

If suspension is used:

- it may never be based solely on the current camera rectangle;
- state is frozen, not destroyed;
- timers, parent/child ownership, music, and global commands need an explicit
  decision;
- reactivation cannot visibly teleport or restart the actor;
- multiplayer/network-style nondeterminism is out of scope;
- deterministic replay records the same policy identity.

## Original screen-relative commands

Several original behaviors assume a 160-pixel screen or assign positions from
the camera. Expanded mode must translate their semantic intent.

Examples requiring review:

- screen-position actor commands;
- right-edge projectile or child spawns;
- camera-close halt/reset commands;
- boss locks and arena gates;
- Marine Pop/Sky Pop autoscroll and final viewport stops;
- pipe entry/exit redraw state;
- ending actors and credits compositions.

For expanded mode, bind these to a spawn anchor, encounter origin, arena, room,
player-relative trigger, or authored world coordinate. Do not substitute the
current expanded camera edge unless that remains the intended behavior.

## One content model, selectable runtime policy

There are not separate Original and Expanded enemy lists. Each level owns one
immutable terrain, block, goal, room, and `SpawnRecord` set. Level start creates
one `EntityState` for every authored spawn, preserving its stable identity in
both modes.

The selected `WorldPolicy` changes how those same entities are observed:

- `OriginalStreaming` materializes authored spawns through the cartridge-shaped
  trigger cursor and nine ordinary slots, then retires them at original bounds.
- `ExpandedPersistent` retains every authored identity, activates it through a
  reviewed world-space encounter trigger, and applies its entrance, territory,
  dormancy, and lifetime policy without camera-driven destruction.

### Reset contract

- A new level or a new title selection creates a fresh entity world from the
  shared authored records.
- Original death/checkpoint restart recreates its ordered stream cursor and
  slot population from the checkpoint observation.
- Expanded death/checkpoint restart resets living and entering encounters to
  their authored dormant state but preserves defeated, consumed, and completed
  authored identities. Mutable terrain and transient children reset.
- Entering an auxiliary room suspends the expanded overworld entity world;
  leaving the room resumes the same retained state. Original performs its
  compatibility stream reset at the room transition.
- Level completion always discards the old level population when the next
  authored level is installed.

Exceptional player controllers do not create alternate content either. Marine
Pop and Sky Pop select `VehicleState` for movement, autoscroll, and shots while
continuing to use the current `WorldState`, `EntityWorld`, actor hit tables, and
block contents. Likewise, a boss arena or ending may temporarily constrain
simulation or view policy without replacing the underlying authored level.

### Special encounter policy

`encounter_policy()` names each exceptional controller without storing a
second level or actor population:

| Encounter | Simulation stream | Expanded composition |
|---|---|---|
| Ordinary traversal | Forward-only player follow | World coordinates |
| Active boss arena | Forward-only player follow; authored boss territory | World coordinates |
| Marine Pop / Sky Pop | One pixel every other tick, clamped to the final 160-pixel viewport | World coordinates |
| Completion gate and score conversion | Held at the winning observation | World coordinates |
| Boss gate / Fake Daisy | Held except for the decoded Fake Daisy script scroll | Script coordinates mapped onto global world coordinates |
| Tatanga disintegration | Held at the final arena | World coordinates |
| Hangar, Daisy, credits, `THE END` | Ending-local script | Centered 160x144 native scene |

The boss family is explicit (`08`, `1A`, `32`, `60`, `61`, and support form
`62`). Its members keep the reviewed encounter lifetime and territory policies
from the actor workbook. Expanded width does not widen an arena, accelerate
activation, or replace boss children with view-relative spawns.

The ending's `stream_x` is the cartridge's virtual 160-pixel script camera.
Original composition follows it exactly. Expanded follow places that virtual
scene inside the larger world view, while Free/debug never moves because of a
script. World-backed gate tiles, Mario, Fake Daisy, and the monster share the
same `stream_x - view_x` origin, so they cannot separate at wide resolutions.
Only the later self-contained hangar and credit pages are centered native
cinematics.

This keeps the independent axes honest: `BehaviorPreset` selects faithful or
enhanced mechanics, `WorldPolicy` selects streaming or persistence,
`ViewLayout` selects composition, and zoom changes presentation only.

## Camera policies

### Original

- Exact 160x144 composition.
- Original follow threshold, locks, stream observations, and autoscroll.
- Visibility and retirement reproduce the original rules.

### Expanded follow

- World-space target with configurable zoom.
- Soft follow/dead-zone behavior may use the extra view.
- Clamp or compose beyond level ends deliberately.
- Camera changes do not alter activation.
- Boss/vehicle policies constrain their simulation stream without reverting
  actor identity to screen-relative storage.

### Free/debug

- Arbitrary pan and zoom over the decoded world.
- Never changes gameplay by observation.
- Shows dormant spawns, active entities, triggers, territories, rooms, warps,
  collision, and camera bounds.

## High-refresh presentation

Simulation remains fixed at the cartridge cadence. Before each real game step,
the host records only the previous player, camera, entity, item, projectile,
score-floaty, and block-fragment positions. Rendering blends that small motion
snapshot toward the current positions by the remaining fixed-step accumulator
fraction. It never copies or steps `GameState`, and it cannot change activation,
timers, collision, audio, replay input, or world policy.

Interpolation is accepted only for adjacent ticks in the same level, Playing
phase, and room. New lifecycles, teleports, room changes, deaths, completion,
endings, replay rewinds, and semantic state setup snap to current state. Stable
entity IDs pair actor positions; projectile slots additionally require a
matching active/status value. Floaties require the same score control and block
fragments require the same active/status lifecycle. Paused developer rendering
uses the current state directly so draining the host accumulator cannot cause
visual oscillation.

## HUD and layout

Original mode retains the cartridge HUD. Expanded mode should keep gameplay
space continuous and place information in a responsive safe area or optional
overlay. Avoid repeating or stretching original background columns merely to
fill the host window.

At extreme aspect ratios or zoom levels, define:

- minimum and maximum supported gameplay zoom;
- how much world may appear beyond authored level ends;
- whether vertical space reveals only valid level rows or a composed sky/void;
- HUD docking and safe margins;
- transition behavior when entering separate pipe/bonus/ending spaces.

## Acceptance matrix

Expanded mode is not complete until tests cover:

- multiple view sizes and zooms producing identical simulation outcomes;
- camera movement over dormant entities without activation;
- player trigger activation while the entity is already visible;
- departure and return without state reset;
- territory behavior for every roaming family and representative spawn;
- source/child ownership for shooters and scripted spawn commands;
- defeat, checkpoint, death, room, and level reset policies;
- bosses, gates, vehicle autoscroll, and ending transitions;
- normal and expert spawn variants;
- full-world debug observation without mutation.
