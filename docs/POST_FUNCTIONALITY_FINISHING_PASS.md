# Post-functionality finishing pass

## Status

The public release at `47d3b0898d549c624e8b28104e729b328c9a798b`
is the functional and distribution baseline. The dedicated architecture,
readability, and naming pass was completed against that baseline on 2026-07-21.
This document records both the standard used and the evidence required to keep
the resulting shape intact.

This pass must not be treated as a new translation or an opportunity to change
the game casually. Preserve the validated Original and Expanded behavior while
making the implementation read like deliberate native Super Mario Land code.
Every semantic change requires an explicit reason and focused coverage.

## Source of the standard

The durable standard comes from:

- the Native GB C+- guidance in the organization `AGENTS.md`;
- `native-gb-tetris-modern/AGENTS.md`;
- the **Instructions and code quality**, **Clean architecture boundary**, and
  **Definition of done** sections of `native-gb-tetris-modern/PLAN.md`;
- the **Code layout** section of `native-gb-tetris-modern/README.md`;
- this repository's `AGENTS.md`, `PLAN.md`, and `docs/ARCHITECTURE.md`.

The preserved pre-squash Tetris history also identifies the concrete cleanup
sequence that established the desired shape:

```text
68420fa  Simplify domain state into transparent C+- structs
4b7db4c  Make the Tetris architecture boring
87fbe15  Make the main loop explicit
4754174  Make startup and frame flow explicit
d2dd073  Simplify the host loop
```

Those changes are the architectural reference, not a request to copy the
current Tetris tree literally. A later browser-host change reintroduced an
aggregate `Application` owner there. Mario already supports desktop and browser
lifecycle entry points without such an aggregate and must retain that property.

## Foundations to preserve

Several important parts of the intended result are already present:

- `main.cpp` directly owns the independent content, game, settings, replay,
  video, audio, input, debug, window, and clock domains.
- The host loop visibly samples input, advances fixed simulation steps, and
  renders once per presentation frame.
- `GameState` is a transparent deterministic root rather than a private engine
  object.
- Immutable ROM-derived content is separate from mutable runtime state.
- The headless game does not depend on SDL, Gubsy, ImGui, or filesystem state.
- Gameplay publishes semantic events for rendering and audio.
- Original and Expanded policies have focused regression and playtest coverage.
- Desktop, WASM, and distribution boundaries are independently testable.

The finishing pass should strengthen these boundaries. It should not replace
them with a new framework.

## Baseline findings addressed

At the release baseline, several files carried implementation-history
weight rather than one obvious native responsibility. Examples include
`game/actors.cpp` at more than 1,100 lines, `video/frame.cpp` at more than 700,
and `content/levels.cpp`, `game/state.cpp`, `debug_menu.cpp`, and
`game/powerups.cpp` at more than 500 lines each. They have now been split by
concrete actor, phase, content, presentation, debug, and host responsibility.
The largest implementation unit after the pass is 328 lines; file size was not
used as a substitute for reviewing cohesion.

Ordinary gameplay also contained raw actor numbers, animation numbers,
packed speed/dimension/health masks, command-byte tests, and unexplained timing
or coordinate literals. Some numeric values are legitimate decoded content
identities or exact compatibility constants. The problem is allowing their
encoded representation to become the vocabulary of native rules. Content
boundaries may retain exact bytes and provenance; game code should normally
consume named actors, decoded commands, semantic flags, and constants named for
the behavior they express. Gameplay now uses those semantic values; raw actor
catalog identities and terrain tile mappings remain at the explicit boundaries
documented in `ARCHITECTURE.md`.

The former `game/flow.cpp` was also a broad historical bucket spanning death,
level completion, game over, terrain-driven transitions, and presentation-era
state. It has been replaced by concrete level-start, death, completion,
game-over, pipe/room, title, session, bonus, and ending domains, with phase
dispatch remaining direct and visible.

Large state structs and important update functions now use the Tetris rhythm
consistently: fields are grouped into named categories, and cohesive paragraphs
are introduced by short comments that explain intent or ordering.

## Target code shape

### Program ownership

Keep desktop `main.cpp` as explicit initialization, the three-phase host loop,
and explicit cleanup. Keep the browser entry point as lifecycle functions over
the same independent domains. Do not introduce `Application`, `App`, `Engine`,
`Context`, a service registry, or another aggregate merely to shorten argument
lists.

Resource-owning values may remain classes when private lifetime management is
useful. Ordinary game, camera, actor, replay, settings, and presentation state
remain transparent structs operated on by direct functions.

### Game domains

Organize code around named Super Mario Land concepts rather than the order of
the original routines or the order in which the port was implemented. The
expected top-level domains remain:

```text
player and player contacts
terrain, blocks, items, and pipe routes
authored spawns, activation, entities, and actor families
projectiles, power-ups, and transient effects
camera, encounter policy, and vehicle stages
title/demo, level start, death, completion, bonus, game over, and endings
semantic events and deterministic replay
original and expanded rendering
audio direction and output
controls, settings, debug UI, and host lifecycle
```

Keep the source layout mostly flat. Split a large file only when the resulting
files have concrete names and one clear responsibility. Do not replace one
large file with a deep directory or a web of forwarding helpers.

### Semantic state

Decode packed cartridge representations at the content boundary. Prefer:

- `ActorKind` or another named catalog identity over actor literals in rules;
- decoded actor dimensions and collision traits over repeated bit masks;
- explicit movement and contact responses over packed speed/status nibbles;
- enums for lifecycle, phase, command, pose, damage, and transition state;
- named timing, coordinate, and score constants where the value has rule
  meaning;
- raw tile/sprite IDs only at the terrain, content, or rendering boundary that
  actually owns them.

Do not invent abstractions merely to eliminate every number. A local named
constant is often enough. Exact wraparound, byte packing, or cartridge cadence
may remain explicit when compatibility depends on it, with a short comment or
focused test explaining why.

### Struct layout

Group substantial structs by responsibility and introduce each group with a
short category comment. For example, `GameState` should make rules/cadence,
campaign state, active world state, flow state, transient effects, and input
history visually distinct. Apply the same treatment to entities, renderer
state, debug state, and other broad transparent values.

Do not add private fields, getters, or edit proxies as part of this cleanup.
The goal is visible ownership, not encapsulation ceremony.

### Function and comment rhythm

Important functions should read as a small number of coherent operations. Use
early exits and focused helpers to flatten branching, then put one useful
comment above a paragraph when it explains intent, ordering, or a domain
boundary:

```cpp
// Activate authored encounters after Mario moves so a trigger crossed this
// tick may start immediately.
tick_player(game, input);
activate_entities(game, policy);

// Simulate active actors in stable identity order, then resolve the contacts
// produced by their final positions.
tick_entities(game, policy);
resolve_contacts(game);
```

Do not narrate obvious assignments. Do not leave essays inside functions.
Durable reasoning belongs in documentation and focused tests.

## Execution strategy

Work in behavior-preserving domain slices rather than one repository-wide
rewrite:

1. Record the public release commit as the behavioral baseline and add focused
   tests before changing an insufficiently covered domain.
2. Inventory encoded actor IDs, masks, statuses, commands, animations, and
   timing constants. Classify each as content-boundary data, an exact native
   rule, or accidental translation residue.
3. Clean the actor/entity vocabulary and lifecycle first because items,
   projectiles, bosses, debug tools, and Expanded policy all consume it.
4. Clean blocks/items/power-ups/projectiles and their transient state.
5. Split the generic flow bucket into named phase and campaign domains while
   keeping top-level dispatch explicit.
6. Review `GameState` and the remaining broad structs for categorized ownership
   and accidental state.
7. Split oversized rendering, content, and debug files only along proven
   responsibilities.
8. Perform a final whole-tree naming, control-flow, and paragraph-comment pass.

After every slice, run the focused unit/integration tests and the relevant
Original/Expanded semantic comparisons. Before declaring the pass complete,
run strict Debug, Release, and ASan/UBSan suites; clean-checkout and ROM/content
audits; native controller acceptance; WASM/browser smoke; and ordinary campaign
playtests in both world policies.

## Completion criteria

The finishing pass is complete only when:

- a reader can trace input through Mario, world, entity, flow, and event state
  without reconstructing packed Game Boy conventions from the C++;
- ordinary gameplay uses semantic actor, command, movement, collision, and
  transition concepts rather than unexplained numeric encodings;
- no broad `flow`, actor, renderer, or debug file remains a catch-all merely
  because it grew that way during implementation;
- the main loop and browser lifecycle retain explicit independent ownership and
  no aggregate application object exists;
- substantial structs are grouped into obvious commented categories;
- important functions use flat control flow and paragraph-level intent
  comments consistently;
- Original, Expanded, native, browser, and distribution behavior remains
  validated against the release baseline.

Functional completeness made the game releasable. This pass makes the source
worthy of the word **Modern**.

## Completion evidence

The 2026-07-21 finishing run established:

- strict Debug, Release, and ASan/UBSan builds with all 15 CTest targets passing
  in each configuration;
- 68/68 scenario traces exactly equal to the `47d3b08` executable, including
  Original, Enhanced, and Expanded state observed by the corpus;
- all 546 presentation captures exactly equal to the `47d3b08` executable;
- all 18 Expanded direct-input/virtual-controller combinations equal at three
  resolutions and zoom extremes;
- all 19 music programs equal to the cartridge driver samples;
- CPU-raster/GPU-atlas equality tests, ROM decode smoke, three-frame SDL render
  smoke, the 99-entry actor audit, and source/artifact distribution audits;
- an Emscripten 6.0.3 build from the working tree and the complete SML browser
  smoke against a throwaway website snapshot; the website repository itself
  was neither changed nor deployed;
- no SDL, Gubsy, ImGui, or filesystem dependency in `src/game/`, no aggregate
  application owner, and no raw hexadecimal gameplay vocabulary outside the
  actor-catalog and terrain boundaries.

The current optional sibling reference repositories have moved since the
public baseline: their comparators report four semantic scenario deviations and
24 presentation-capture deviations that reproduce unchanged with `47d3b08`.
They are therefore recorded as external baseline drift, not cleanup
regressions. Controller comparison reaches the same four semantic deviations
without an additional host-input mismatch. See `REFERENCE_VALIDATION.md`.
