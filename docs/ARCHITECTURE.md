# Architecture notes

## Shape to preserve

This project follows the clean, direct shape of Tetris Modern while retaining
Super Mario Land's larger world domains. It does not copy the reference port's
single private simulation class or introduce an application aggregate.

This document describes the implemented shape and the boundary future work must
preserve. The evidence and acceptance criteria for the finishing pass are
recorded in
[`POST_FUNCTIONALITY_FINISHING_PASS.md`](POST_FUNCTIONALITY_FINISHING_PASS.md).

```text
main.cpp
  owns immutable Content
  owns transparent GameState
  owns Settings and Replay
  owns Video and Audio resource boundaries
  owns Controls, Debug UI, Window, FrameInput, FrameClock

host frame
  collect time/events/input
  step deterministic game zero or more times
  render current state once
  present and pace
```

Presentation composition emits one `RenderFrame` tile-command stream. The
default SDL backend uploads decoded cartridge tiles to opaque and transparent
atlases once per graphics world and executes that stream as nearest-neighbor
texture blits. The CPU fallback consumes the same commands into a shade-indexed
host framebuffer and uploads one completed texture. Backend selection never
enters `GameState`.

Motion interpolation blends compatible previous/current snapshots only at
composition. When disabled, composition uses current state (`alpha = 1`) and
host rendering is capped at 60 Hz. When enabled, the persisted cap may be 60,
120, 144, 165, or 240 Hz. Simulation remains fixed at 59.7275 Hz. Vsync is a
best-effort display option; the software ceiling is always enforced.

The visible ownership graph is a feature. Do not replace it with `Application`,
`App`, `Engine`, `Context`, or a generic registry.

## Module boundary

```text
src/content/
  rom.*                 supported cartridge validation
  catalog.*             one immutable content root
  graphics.*            tiles, maps, metasprites, animations
  levels.*              top-level campaign extraction
  level_metadata.*      rooms, blocks, pipes, goals, checkpoints
  level_terrain.*       decoded terrain columns and mutations
  actors.*              definitions, scripts, hit tables, spawn records
  game_*_resources.*    semantic game-facing resource catalogs
  presentation_*.*      ROM-authored layouts, bonus, and ending recipes
  audio_*.*             music and effect programs
  audit.*               exact source ranges and decoder identity

src/game/
  state.*               transparent deterministic root and reset/start
  session.*             score, lives, timer, and campaign progression
  play.*                visible ordinary-play update order
  input.*               semantic actions and rising-edge commands
  player*.*             Mario movement, form, damage, and collision
  world.*               probes, blocks, hazards, mutable level cells
  entities.*            persistent identity, lifecycle, ordering
  actor_kind.*          semantic actor catalog identities
  actor_policy.*        decoded family behavior and world policy
  actor_runtime.*       stable active-actor update traversal
  actor_interpreter.*   decoded actor-command execution
  actor_movement.*      shared movement and collision response
  actor_contacts.*      player contact collection
  actor_hits.*          projectile/actor hit resolution
  actor_rewards.*       score and result publication
  actor_spawning.*      child/dynamic actor creation
  actor_lifecycle.*     retirement and persistent identity
  actor_*.*             remaining cohesive actor responsibilities
  entity_activation.*  Original and Expanded activation policies
  camera.*              original, expanded, free, and scripted follow
  encounter.*           boss, gate, vehicle, and ending stream/view policy
  projectiles.*         Superballs, vehicle shots, actor children
  vehicle*.*            Marine Pop and Sky Pop movement/projectiles
  title.*               title and cartridge demo
  level_start.*         ready screen and level entry
  death.*               player death and respawn
  completion.*          goal, boss gate, and level result
  game_over.*           continue and title return
  pipe.*                pipe and auxiliary-room transition
  bonus.*               bonus room state and prizes
  ending*.*             Fake Daisy, final ending, and credits
  items*.*              blocks, awards, and transient block effects
  powerup*.*            dedicated mushroom/flower/star slot
  events.*              semantic facts for presentation and audio
  replay.*              deterministic input/policy identity

src/video/
  frame.*               top-level semantic composition dispatch
  frame_layout.*        Original and native layout geometry
  raster.*              low-level indexed tile/sprite command emission
  actors.*              actor and player composition
  hud.*                 original and responsive native layouts
  bonus.*               bonus-game composition
  ending.*              goal and ending composition
  interpolation*.*      previous-step positions and render-only blending
  presentation.*        host-side presentation resource ownership
  output*.*             shared command stream, GPU atlas, and CPU fallback

src/audio/
  driver.*              clean SML ROM-program interpreter
  director.*            semantic event routing and mode policy
  director_music.*      music transition policy
  output.*              SDL stream ownership and final mix
  output_mix.*          final voice mixing

src/storage/
  atomic_file.*         recoverable file replacement
  campaign.*            monotonic campaign persistence
  autosave.*            host-side settings/campaign autosave state

src/tools/
  scenario_*.*          explicit setup/observation adapters
  presentation_*.*      deterministic render capture adapters

src/*.cpp
  controls*.*           semantic input, device discovery, and binding UI
  debug_*.*             tester commands, panels, layouts, and overlays
  frame.*               host clock, input buffer, and pacing
  settings*.*           saved host/gameplay choices
  window.*              SDL/Gubsy window and event boundary
  main.cpp              explicit load/init/step/render/persist/cleanup
```

Names may change when implementation evidence makes a better boundary obvious.
Keep the resulting structure flat and concrete.

## Game state

`GameState` is a transparent struct composed from ordinary domain values. Plain
state is read directly by tests, rendering, audio direction, and developer UI.
Do not add accessors merely to hide fields.

State-changing operations use direct domain values:

```cpp
bool start_level(GameState& game, std::uint8_t level,
                 bool expert_mode = false);

void step_game(GameState& game, const StepInput& input);

void step_actors_after_contacts(GameState& game);
```

Small methods remain acceptable when the verb unambiguously belongs to one
value. The preference is clarity, not artificial C syntax.

## Immutable and mutable world data

Keep immutable authored content separate from the current playthrough:

```text
LevelContent
  terrain templates and expanded columns
  authored block/item/pipe/checkpoint records
  authored SpawnRecord values with stable SpawnId

WorldState
  mutable terrain/block state
  current room/location state
  EntityState values keyed by stable EntityId
  activation and completion records
```

An authored spawn record never becomes mutable actor storage. It may create or
seed a persistent entity whose state then evolves independently.

There is exactly one decoded spawn-content model. Original policy walks its
ordered records through the original progress cursor and finite slot budget.
Expanded policy seeds persistent identities from the same records. Do not fork
content extraction, actor definitions, or level data by mode.

## Entity lifecycle

A minimal lifecycle should remain readable without a framework:

```text
Dormant
  persistent identity exists; trigger has not fired

Entering
  visible actor-specific entrance is playing, if required

Active
  behavior and collision update normally

Suspended
  optional expanded interest optimization; complete state is retained

Defeated / Consumed
  terminal gameplay result; cannot respawn accidentally

Resettable
  explicit room/death/checkpoint policy may recreate it
```

Do not encode the lifecycle in sprite IDs, script offsets, sign bits, or
container membership. A small enum and explicit fields are preferable.

## Policy boundary

Original and Expanded world policies share content and actor-family mechanics.
World policy is optional and independent from the Original/Enhanced behavior
preset and the selected view layout. The policies differ at a
small policy boundary:

- when authored entities become active;
- how many may exist or simulate;
- what camera departure does;
- whether and how a defeated entity can respawn;
- which territory or interest limits apply;
- how screen-relative original commands acquire a world-space anchor.

Actor mechanics do not repeatedly ask `if (expanded)` in the middle of movement
scripts. `actor_policy` and `entity_activation` resolve policy differences
before the shared runtime and interpreter paragraphs.

## Ordering

The update order is part of behavior and must be obvious in code. A normal
world tick should read approximately as:

```cpp
// Consume player input and update Mario before resolving authored world
// triggers that depend on his new position.
advance_player_vertical(game.player, game.rules.enhancements);
update_player_actions(game.player, input, game.rules.enhancements);
activate_entities(game.entities, game.rules.world, game.session.expert_mode,
                  game.player.position.x, camera_x, game.resources.actors,
                  game.events);

// Update persistent actors in stable identity/order, then resolve contacts and
// publish the semantic events used by audio and presentation.
step_actors_after_contacts(game);
resolve_player_head(game.player, game.world, block_active, contacts);
finish_playing_frame(game, input, frame);
```

Exact SML ordering comes from reference evidence. Keep comments at this
paragraph level rather than narrating each assignment.

## Resource ownership

SDL textures, audio streams, windows, and other host handles may use classes
when private ownership prevents leaks or invalid handles. Domain state does not
gain private fields merely because resource owners have them.

## Encoded content boundary

Cartridge identities and packing remain at the boundaries that own them:

- `content/` validates offsets and decodes raw programs into immutable values;
- `game/actor_kind.hpp` is the explicit actor catalog identity table;
- `game/world.cpp` maps raw terrain tiles to semantic roles and mutations;
- `video/` maps semantic poses, power-up frames, and bonus prizes back to the
  ROM-derived presentation catalog;
- scenario/capture adapters serialize semantic state in the compatibility
  vocabulary required by the external comparison tools.

Ordinary gameplay uses `ActorKind`, `TerrainRole`, `PlayerPose`, `PowerUpFrame`,
`BonusPrize`, semantic score kinds, audio cue enums, and explicit actor-command
fields. `GameEvent` carries those values directly instead of asking downstream
domains to reinterpret raw bytes.

## Tests

Tests read transparent state directly and identify stable semantic behavior.
Avoid test-only getter surfaces. Use small builders for focused level/entity
fixtures and ROM-backed integration tests for content-provenance claims.
