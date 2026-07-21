# Expanded widescreen playtest — 2026-07-20

These reports came from an ordinary controller playthrough using **Expanded
world**, **Widescreen layout**, and **Wide view**. They are observations and
triage hypotheses, not established diagnoses. Do not change Original behavior
to conceal an Expanded composition or lifecycle defect.

This report deliberately records the complete session before repairs begin.
Fix one item at a time, add a focused regression, and keep identity/lifecycle,
simulation, camera, and presentation responsibilities separate.

## Entity identity, lifecycle, and activation

### WPT-001 — Defeated actors reappear as unrelated repeating sprites

Kumo deaths in 1-1 and Bunbun deaths in 1-2 can leave spinning or repeatedly
dying Goomba-like sprites. A Goomba was also observed repeatedly emerging from
a block after another enemy died. Audit entity/child replacement, stale render
state, slot reuse, `EntityId` generation/versioning, parent links, and spawn-ID
lookup. The working hypothesis is stale identity or recycled runtime state; it
is not yet confirmed.

Closed 2026-07-20. Dynamic IDs were already fresh, but Enhanced/Expanded block
actors could reuse a completed record while preserving its old speed,
orientation, and sprite. Independent block contents now start with clean actor
state; only the cartridge-compatible Original shared-content slot preserves
the existing script state. A regression reuses an explicitly poisoned record
and verifies both a fresh ID and clean presentation/motion state.

### WPT-002 — Switching Enhanced to Original corrupts live enemies

Changing the behavior preset during a live level can leave enemies in broken
states. Decide whether a policy/preset change can migrate every live actor
safely or must perform an explicit deterministic encounter/level reset. A
mid-level switch must never reinterpret existing family state under a different
policy accidentally.

Closed 2026-07-20. A live behavior/world-population change now performs an
explicit encounter reload: authored actors are re-seeded, dynamic children and
defeat replacements are discarded, transient items/projectiles are cleared,
and activation is reconstructed for the selected policy. Mario, counters,
terrain mutations, and the current camera are preserved. Pure display, audio,
and unrelated granular-setting changes do not reload encounters.

### WPT-003 — Expanded falling platforms may restart forever

The falling block/platform actors in 1-3 appear to fall repeatedly. Establish
the authored Original lifecycle, then define whether Expanded persistence
retains the fallen result, resets only on death/checkpoint, or deliberately
cycles.

Closed 2026-07-20. The reported 1-3 objects are falling slabs (`0C`), not the
contact-triggered drop-block pair (`36`/`37`). Original naturally retires each
slab below its 160x144 screen. Expanded now treats it as a one-shot triggered
hazard for the current encounter and retires it at the stage boundary instead
of relaunching it forever. A player respawn re-arms it with the rest of the
authored encounter population.

### WPT-004 — Enemy reset behavior after player respawn is uncertain

Every death/checkpoint respawn should restore the intended encounter population
and clear stale child/transient state. Verify all active, dormant, dead,
entering, and parented entities rather than only actors currently visible.

Closed 2026-07-20. Checkpoint restart now re-seeds the complete authored
population in Expanded just as it does for Original, rather than restoring the
pre-death Expanded entity world. Defeated/completed actors, active actors,
children, block actors, power-ups, and Superballs cannot leak across a player
respawn. Ordinary intra-life Expanded persistence and pipe-room restoration
remain separate contracts.

### WPT-005 — Checkpoints can respawn Mario on an enemy

Mario entered a repeated-death loop after respawning at an occupied position.
Reset encounter state before placing Mario and verify that checkpoint/player
spawn volumes cannot overlap an active harmful actor on the first playable
tick.

Closed 2026-07-20. After an Expanded checkpoint reload, any authored harmful
actor whose body overlaps Mario's restored spawn volume is guarded in the
waiting state. It becomes eligible for normal activation after Mario leaves
its horizontal body span, preventing an immediate repeated-death loop without
deleting the encounter or granting combat invincibility.

### WPT-006 — Falling 3-1 enemies activate too early for their entrance

Falling fast runners can finish their fall before the player sees them, so they
first appear already charging. Bouncing head/flapper actors can likewise wander
away before their encounter is reached. Review these as entrance-triggered
actors: retain persistent identity while dormant, then use the authored
progress trigger so the visible falling/bouncing entrance remains legible.

Closed 2026-07-20. The affected decoded families are Tokotoko (`31`) and
Batadon (`3C`). Expanded now keeps both dormant until the cartridge-compatible
184-pixel progress edge, then gives each a visible fall-from-above entrance
before its fast run or bouncing patrol begins. They no longer simulate and
wander away from home from level start.

### WPT-007 — Goomba death-loop may originate at the defeated spawn

The repeating Goomba-like sprite appears to follow another actor's death
animation from that actor's authored spawn point. Treat this as additional
reproduction evidence for WPT-001 and inspect terminal transformation and
render identity separately from ordinary Goomba behavior.

Closed 2026-07-20. Kumo and Bunbun use multi-actor defeat scripts which
eventually transform into shared falling actor `0D`. Expanded policy was
reclassifying that last replacement as an authored persistent actor, so the
corpse reversed at the world boundary forever. Defeat sequences now remain
transient through every replacement and retire at the boundary. Genuine
recovering actors explicitly regain authored persistence when their script
returns to their own authored actor ID.

### WPT-008 — Shooter projectiles should have an explicit Expanded lifetime

Bullets fired by stationary shooters disappear after a fixed travel distance.
For Expanded mode, prefer continued world-space flight unless they collide;
if an eventual lifetime is required, make its end visible with an intentional
effect rather than silently deleting it at an Original-screen distance.

Closed 2026-07-20. Horizontal rounds from the stationary shooter families now
use the complete decoded stage as their Expanded envelope. They pass beyond
the source territory and every Original-screen edge, then retire only after
leaving the finite level bounds. Distant sources still wait to fire until Mario
approaches, and completed projectile records remain recyclable.

### WPT-009 — Boulders need a bounded but long lifetime

Persistent boulders should not accumulate forever. A provisional Expanded
lifetime near 20 seconds is acceptable, followed by the normal block-break
animation if that presentation fits the actor. Confirm collision and parent
semantics before selecting the final lifetime.

Closed 2026-07-20. Expanded Ganchan/boulders (`47`), whether spawned directly
or through the Hiyoihoi support chain, receive a 1,200-fixed-tick (20 second)
lifetime and may traverse the complete stage. Expiry retires the actor with the
world-space block-fragment break effect. Leaving the finite stage still retires
it immediately.

## Presentation, interpolation, and priority

### WPT-010 — Mario draws over pipes during pipe travel

Mario appears in front of pipe tiles while descending into and rising from a
pipe. Restore the masking/priority relationship throughout both pipe travel
directions in wide composition.

Closed 2026-07-20. Every entering, room-loading, room-leaving, and emerging
pipe state forces Mario's metasprite through the background-priority mask.
The rule is applied after the active wide-view camera transform and is shared
by CPU raster and GPU atlas output.

### WPT-011 — Pipe plants draw over the pipe mouth

Flower/plant enemies emerging from pipes are rendered in front of pipe tiles
that should occlude their lower portion. Review the same priority/mask path as
WPT-010 without conflating player and actor simulation.

Closed 2026-07-20. Normal/reverse pipe plants and pipe fists use a dedicated
solid-terrain mask. The entire occupied pipe tile covers the embedded portion,
including shade-zero holes in its decoded graphic, while the metasprite above
the mouth remains visible. Ordinary Game Boy shade priority remains a separate
path, and CPU/GPU regression coverage checks both behaviors.

### WPT-012 — Stationary shooters draw over pipes

Bullet-shooter actors positioned on pipes also render in front of pipe tiles.
Audit metasprite background priority and wide-view terrain replay for every
pipe-embedded actor family.

Closed 2026-07-20. Gao/Nyololin and Pipe Cannon families use the same
terrain-priority path as pipe plants and travelling Mario. Presentation tests
assert the priority command by stable entity identity.

### WPT-013 — Moving platforms may not be interpolated

Moving platforms look less smooth than Mario at high refresh. Verify that
platform entity snapshots are paired by stable identity, interpolated when
semantically compatible, and that carried Mario and the supporting platform
use the same presentation alpha without changing collision state.

Closed 2026-07-20. Moving platforms are ordinary stable-ID entity snapshots
and already pass through the entity interpolator. A focused carried-platform
regression now verifies that Mario and platform use the same alpha and retain
their relative vertical offset; lifecycle discontinuities still snap.

### WPT-014 — Interpolation should default on for Enhanced

High-refresh interpolation is judged to be the preferred modern presentation.
Make it enabled by default when the default Enhanced profile is selected while
retaining an independent explicit toggle and Original-compatible rendering.

Closed 2026-07-20. Motion interpolation is enabled in clean settings and
schema migration, including the default Enhanced profile. It remains an
independent setting; disabling it fixes presentation to 60 Hz without changing
simulation or behavior policy.

### WPT-015 — Inactive-window suspension needs a setting

Completely stopping simulation when the window loses focus or becomes hidden
should be configurable. Decide the default after measuring expected desktop
behavior. The non-suspending option must remain bounded by the presentation
limit and must not reintroduce an uncapped CPU loop.

Closed 2026-07-20. `Suspend when inactive` is now a persisted Display setting
and defaults on. Enabled mode blocks on SDL events without polling, simulation,
or rendering. Disabled mode continues simulation while unfocused but remains
bounded by the selected effective presentation rate, including the forced
60 Hz ceiling when interpolation is off.

### WPT-016 — Superball can reverse twice on one flat-surface contact

A Superball still changes both axes or reverses the same direction twice while
visually contacting one flat surface. Trace all collision probes and sequential
resolution in one fixed tick. One axis should reverse per contacted face;
corner/two-face contact may reverse both exactly once.

Closed 2026-07-20. Enhanced axis-separated reflection deduplicates the two
probes which touch one continuous tile face, reverses only that face's axis,
and preserves sequential two-axis reversal for a genuine corner. Regressions
cover adjacent ceiling tiles, adjacent wall tiles, and a two-face corner.

### WPT-017 — Vehicle-stage projectile layering/placement is questionable

In 2-3, enemy bullets may be appearing behind the Marine Pop when their world
position suggests otherwise. Compare source position, sprite priority, and
wide-view camera transform independently before changing either behavior.

Closed 2026-07-20. Hostile detached rounds now form an explicit foreground
actor group rendered after Mario/Marine Pop, while their positions continue to
come from stable world-space entity interpolation. Player vehicle shots retain
their separate stream-relative model and ordinary priority. A presentation
regression verifies hostile ordering by entity identity.

### WPT-018 — Coin placement needs a campaign-wide audit

Recheck world-space positions for loose coins, block coins, bonus coins, and
vehicle-stage coins at wide view. Distinguish decoded authored placement from
camera-transform and room-origin errors.

Closed 2026-07-20. A campaign-wide content regression compares every loose
`F4` coin in overworld and auxiliary-room runtime columns with its exact
ROM-decoded column/row, including the three-screen preparation crop. Existing
tests cover block and multi-coin world effects, room-local collection, and
Marine Pop coin probes; a new wide presentation check verifies one authored
coin remains at world X 800 and composes at X 100 under camera X 700. No
remaining placement conversion was incorrect.

## Cameras, bounds, and traversal

### WPT-019 — Offer centered and SMW-style follow cameras

The current centered Expanded camera is useful, but a Super Mario World-style
follow camera may be a better gameplay default. Keep both selectable. Define
dead zones/look-ahead/vertical behavior explicitly and keep camera selection
independent from actor activation.

Closed 2026-07-20. Expanded Follow/Fullscreen expose three independent modes:
default `Centered`, `Forward biased (40%)`, and `SMW directional`. Forward bias
uses centered-follow mechanics but holds Mario at 40% of every viewport so 60%
remains visible ahead. SMW directional uses fixed right/left focus offsets, a
twelve-native-pixel follow band, a sixteen-pixel reversal corridor, and a
one-pixel-per-tick focus shift. Its native offsets remain relative to viewport
center rather than scaling with its width. Vertical origin remains
stage-centered, transitions snap coherently, and no camera mode contributes to
actor activation.

Respawn initializes the selected presentation camera before gameplay resumes,
including clearing stale SMW focus state. Follow motion samples Mario before
actor updates, so boulders, lifts, and other moving supports advance all three
camera modes on the same tick that they carry him.

### WPT-020 — Backtracking policy needs a deliberate decision

Expanded mode currently permits backtracking. Decide whether the default
should retain it, restrict it with original-style left locks, or expose a
separate option. Camera bounds, actor persistence, and encounter reset policy
must follow the chosen rule consistently.

Closed 2026-07-20. Expanded retains global-world backtracking by default and
offers an independent `Forward stream lock` option. The lock clamps Mario to
the monotonic faithful stream edge and clears leftward momentum there; it does
not change camera follow, actor persistence, or activation. Original behavior
is unchanged.

### WPT-021 — Marine Pop left-edge death uses the Original viewport boundary

In 2-3, pushing the player left can kill them at what appears to be the
160-pixel Original screen boundary rather than the active widescreen world
boundary. Replace presentation-width assumptions with the reviewed scripted
vehicle arena bounds.

Closed 2026-07-20. Expanded vehicle death bounds now derive from the
intersection of the decoded stage and the active wide camera, converted back
into the scripted stream coordinate domain. Original retains its exact
hardware-biased kill thresholds.

### WPT-022 — Marine Pop cannot traverse the full visible width

In 2-3, the submarine cannot reach the visible left and right edges. Audit
movement clamps, encounter stream coordinates, and camera/world conversion;
the player bounds should match the intended wide vehicle arena.

Closed 2026-07-20. Expanded steering and autoscroll-follow clamps use the
visible decoded stage edges. Marine Pop can reach both sides of the final
256-native-pixel view without entering empty gutters or being pushed beyond
the level; Original keeps `0x10`/`0xA0` controller clamps.

### WPT-023 — Enemy bullets retire at the Original right edge

In 2-3, enemy bullets disappear at the non-widescreen right boundary instead
of continuing through the visible wide area. Base collision/retirement on
world or scripted arena bounds, not the 160-pixel presentation edge.

Closed 2026-07-20. Expanded hostile actor rounds use the full stage envelope,
and Marine Pop's player rounds use the active visible-stage right edge rather
than fixed `0xA9`. Regressions verify a player round remains active beyond the
old edge and hostile rounds cross their source/Original viewport.

## Scripted flows, rooms, and bonus game

### WPT-024 — The 1-3 ending/Daisy sequence breaks in widescreen

Mario walks off the visible area and ending tiles glitch while loading from the
center toward the right. Keep the cartridge's virtual scripted camera as the
sequence coordinate space, then compose that script coherently inside the
widescreen view. Audit fake-Daisy animation and all transition tile writes.

Closed 2026-07-20. Boss endings use one 160-pixel virtual script for player,
gate, Daisy, morph, message, and scroll coordinates while retaining the final
gameplay frame's horizontal alignment on entry. The compositor advances the
terrain exactly once, clears the gate at its scrolling world position, and
streams the decoded ending-hangar columns behind Mario instead of repeating
the old boss arena. This removes the entry snap, gate sliver/reappearance,
double-speed blank strip, and unsupported sliding pose. Original view retains
the same coordinate contract; wide regressions cover entry alignment, the
moving gate clear, and the old-arena-to-hangar boundary.

### WPT-025 — Bonus game is not centered

The bonus-game board retains an Original-frame anchor in widescreen. Center the
complete authored bonus composition inside the available view without changing
its logical coordinates or selection behavior.

Closed 2026-07-20. Bonus play keeps its authored 160x144 coordinates, then
centers the complete tile/sprite composition inside the active view. Selection
and award logic remain in the cartridge coordinate system. Original-size and
256-native-pixel widescreen regressions verify the board and flower slot move
together by the expected 48 pixels.

### WPT-026 — Bonus Mario uses walk animation while climbing

Mario displays ordinary walking frames on the bonus ladder. Verify climb state,
animation selection, facing, and cadence against the reference flow.

Closed 2026-07-20. Rev A intentionally advances the horizontal walk table
while changing OAM Y on a ladder. Original preserves that result. The Enhanced
preset now uses the existing straight jump pose and alternates its facing at a
slower climbing cadence, producing a readable climb without adding replacement
art. The behavior remains independently toggleable.

### WPT-027 — Bonus reward selection can award nothing incorrectly

Entering a flower result played the no-prize sound and granted no reward. Trace
the selected bonus slot through ladder destination, reward dispatch, audio
event, player power state/lives, and return transition. This is a gameplay logic
defect, not only incorrect art.

Closed 2026-07-20. Small and Super Mario's flower destination already followed
the selected floor and completes its growth sequence correctly; the observed
empty result was Rev A's intentional already-Superball branch. Original keeps
that no-prize result. Enhanced converts a duplicate flower into one life,
including the life animation and award audio, under an independent enhancement
toggle. Regressions cover upgrade, Original duplicate, and Enhanced duplicate
routes.

### WPT-028 — The 2-2 pipe route may incorrectly reuse a 2-1 room

A pipe in 2-2 appeared to lead to the same auxiliary room/route used in 2-1.
Compare decoded pipe records and return destinations before deciding whether
this is authentic reuse or an incorrect level/room key.

Closed 2026-07-20 as authentic content reuse. World 2-1 and 2-2 both address
cartridge auxiliary terrain screen 1 (and likewise share screen 2 for their
second routes), so the room geometry is intentionally identical. Their
level-local block overlays and return records remain different: the first
routes return to cropped camera X 640 in 2-1 and X 320 in 2-2. A content
regression locks both the shared provenance and distinct overlays/exits.

### WPT-029 — The 2-3 post-boss sequence breaks in widescreen

The Marine Pop post-boss animation fails in the same general way as the 1-3
ending. Audit every vehicle/ending script against its virtual 160-pixel stream
and widescreen composition rather than applying a one-level patch.

Closed 2026-07-20 with WPT-024. World 1-3, 2-3, and 3-3 enter the same semantic
boss-ending compositor, so the centered virtual stream and full-width terrain
decode apply to Marine Pop's post-boss route as well. The simulation script is
camera-independent and unchanged; the correction is shared presentation
policy, not a level-specific coordinate offset.

## Marine Pop population and behavior

### WPT-030 — Most 2-3 enemies appear not to activate

During wide-view 2-3 play, Honen eventually appeared but much of the expected
population did not. Audit every authored vehicle-stage spawn, its activation
event, parent/source, world conversion, lifetime, and visible entrance. Do not
infer completeness from one working family.

Closed 2026-07-20. The runtime retains all 39 World 2-3 records: six Torion
launchers, five Honen, fifteen Yurarin, seven Gunion, three Yurarin Boo, two
Tamao, and Dragonzamasu, with expert flags preserved. The Expanded encounter
sweep now tests actor activation/scripts directly instead of invalidly
teleporting Marine Pop outside a view-dependent vehicle arena; it reaches every
eligible normal and expert trigger under unrelated camera sizes. Parent shots
use recyclable world-space records, so sources do not exhaust slots.

### WPT-031 — Large seahorse position and behavior look wrong

The larger seahorse enemies eventually spawn, but their position and movement
appear inconsistent. Side-scrolling stages should reuse shared actor behavior
where the original mechanics are the same; only coordinate policy, arena
bounds, and activation should differ.

Closed 2026-07-20. Yurarin Boo reuses its decoded actor paragraph in the
vehicle stage: it remains at its authored X, rises vertically from the water,
fires once, then begins returning toward home. An actual ROM-backed trajectory
regression verifies zero horizontal drift, a higher firing position, child
creation, and downward return. Expanded policy changes activation and child
lifetime only, not the movement paragraph.

### WPT-032 — Dragonzamasu movement is an excessive vertical zig-zag

The dragon/seahorse boss rises, zig-zags vertically, and shoots in a way that
makes it unusually difficult to hit. Establish whether the intended cycle is
rise, shoot, descend, then reproduce the reference timing and positions before
adding any modern interpretation.

Closed 2026-07-20. Rev A's decoded Dragonzamasu paragraph continuously rebounds
against arena terrain and fires at both vertical ends; Original preserves it.
Enhanced now commits one decoded-duration ascent, fires only at the top, makes
one silent descent, and resets to the authored home before repeating. The
choice is independently toggleable, and a ROM-backed trajectory regression
verifies no bottom shot and a completed return cycle.

### WPT-033 — Marine Pop's three-shot limit is awkward in wide view

Holding fire produces bursts capped at three shots, leaving long empty gaps
across a wide arena. Preserve the original limit in Original behavior and
expose an optional Expanded/Enhanced removal or larger limit. Any unlimited
mode still needs deterministic spawning and a safe world-space lifetime.

Closed 2026-07-20. Original still searches only the three cartridge projectile
slots. Enhanced enables a fixed deterministic pool of sixteen, retaining the
13-tick fire cadence and existing wide-view/world collision retirement. This
removes the visible burst-of-three gap without an unbounded allocation and is
an independent enhancement toggle. Regressions lock three versus four active
shots when the faithful slots are occupied.

## Required triage order

1. Reproduce WPT-001/WPT-007 first and prove entity identity/lifecycle
   correctness before tuning any enemy family.
2. Audit coordinate domains, priority, and scripted virtual cameras before
   repairing individual wide-view art symptoms.
3. Audit the complete Marine Pop spawn catalog and arena bounds together, then
   fix families one at a time.
4. Make settings/default decisions only after the behavior and performance
   consequences are measured.
5. Rerun Original semantic/pixel gates after every shared actor, projectile,
   pipe, bonus, or ending correction.
