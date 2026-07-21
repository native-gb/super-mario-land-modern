# Architecture notes

## Shape to preserve

This project follows the clean, direct shape of Tetris Modern while retaining
Super Mario Land's larger world domains. It does not copy the reference port's
single private simulation class or introduce an application aggregate.

This document describes the shape to preserve and finish; it is not a claim
that every current domain has completed its readability audit. The remaining
work and acceptance criteria are recorded in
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
  levels.*              terrain, rooms, blocks, pipes, checkpoints
  actors.*              definitions, scripts, hit tables, spawn records
  audio.*               music and effect programs
  provenance.*          exact source ranges and decoder identity

src/game/
  state.*               transparent deterministic root and reset/start
  input.*               semantic actions and rising-edge commands
  player.*              Mario movement, form, damage, collision
  terrain.*             probes, blocks, hazards, mutable level cells
  entities.*            persistent identity, lifecycle, ordering
  actors.*              shared actor script behavior
  actor_*.cpp           cohesive family behavior where needed
  activation.*          Original and Expanded activation policies
  camera.*              original, expanded, free, and scripted follow
  encounter.*           boss, gate, vehicle, and ending stream/view policy
  projectiles.*         Superballs, vehicle shots, actor children
  vehicle.*             Marine Pop and Sky Pop
  flow.*                title, level transitions, death, game over
  bonus.*               bonus room state and prizes
  endings.*             boss gates, Fake Daisy, final ending, credits
  events.*              semantic facts for presentation and audio
  replay.*              deterministic input/policy identity

src/video/
  video.*               resources and top-level render dispatch
  drawing.*             low-level indexed tile/sprite drawing
  original.*            exact 160x144 compositions
  world.*               expanded terrain/entity composition
  hud.*                 original and responsive native layouts
  interpolation.*       previous-step positions and render-only blending
  effects.*             semantic presentation effects

src/audio/
  driver.*              clean SML ROM-program interpreter
  director.*            semantic event routing and mode policy
  output.*              SDL stream ownership and final mix

src/storage/
  settings and campaign persistence
```

Names may change when implementation evidence makes a better boundary obvious.
Keep the resulting structure flat and concrete.

## Game state

`GameState` is a transparent struct composed from ordinary domain values. Plain
state is read directly by tests, rendering, audio direction, and developer UI.
Do not add accessors merely to hide fields.

State-changing operations should look like one of these:

```cpp
void start_level(GameState& game, const GameContent& content,
                 LevelSelection selection);

void step_game(GameState& game, const GameContent& content,
               const Rules& rules, GameInput input);

void tick_entities(GameState& game, const GameContent& content,
                   const WorldPolicy& policy);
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

Actor mechanics should not repeatedly ask `if (expanded)` in the middle of
movement scripts. Resolve policy inputs before the shared behavior paragraph
or call a small policy-specific helper at the boundary.

## Ordering

The update order is part of behavior and must be obvious in code. A normal
world tick should read approximately as:

```cpp
// Consume player input and update Mario before resolving authored world
// triggers that depend on his new position.
tick_player(game, content, input);
activate_entities(game, content, policy);

// Update persistent actors in stable identity/order, then resolve contacts and
// publish the semantic events used by audio and presentation.
tick_entities(game, content, policy);
resolve_contacts(game, content, policy);
finish_world_tick(game, content);
```

Exact SML ordering comes from reference evidence. Keep comments at this
paragraph level rather than narrating each assignment.

## Resource ownership

SDL textures, audio streams, windows, and other host handles may use classes
when private ownership prevents leaks or invalid handles. Domain state does not
gain private fields merely because resource owners have them.

## Tests

Tests read transparent state directly and identify stable semantic behavior.
Avoid test-only getter surfaces. Use small builders for focused level/entity
fixtures and ROM-backed integration tests for content-provenance claims.
