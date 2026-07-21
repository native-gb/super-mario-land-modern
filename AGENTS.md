## Mission

Build a complete, clean, domain-oriented C++20 implementation of Super Mario
Land. Preserve the original game as a tested mode, carry forward every shipped
enhancement from the native reference port, and add the expanded persistent
world described in `PLAN.md` and `docs/EXPANDED_WORLD.md`.

The reference repositories are evidence and executable specifications. Do not
copy their assembly-shaped ownership into this repository.

## File size

- Target roughly 300-500 lines per file.
- Split by cohesive responsibility when a file clearly grows beyond that.
- Keep the module layout mostly flat.
- Small exceptions are fine when splitting would make navigation worse.

## C+- style

- Prefer direct, explicit, readable code with short call chains.
- Prefer transparent structs and free functions.
- Use a method only when an operation naturally belongs to one value.
- Use classes only for real resource ownership boundaries such as an SDL audio
  stream whose lifetime must be protected.
- Keep ordinary domain fields public. Do not build getter/setter walls.
- Do not add `edit_*` escape hatches around otherwise hidden state.
- Prefer enums, fixed-size arrays, spans, and concrete value types.
- Prefer integer or fixed-point simulation coordinates. Floating point belongs
  at interpolation, zoom, and final host-rendering boundaries.
- Avoid inheritance, generic ECS machinery, service locators, dependency
  injection, event-bus frameworks, managers of managers, and speculative
  abstractions.
- Avoid vague `utils` modules. Put behavior beside its owning domain.

## Comment style

- Put one useful comment above a cohesive paragraph of code when it explains
  intent, ordering, a non-obvious rule, or the boundary being crossed.
- Let the following code paragraph implement that comment directly.
- Prefer this rhythm throughout important functions:

```cpp
// Consume authored triggers before actors move so a newly activated actor may
// execute its first behavior tick immediately.
activate_world_entities(game, content, policy);
tick_active_entities(game, content, events);
```

- Do not narrate individual obvious statements.
- Do not leave dense multi-paragraph essays inside functions.
- Put durable design reasoning in `docs/`; keep code comments local and useful.
- Preserve focused `GBRE:` semantic anchors when they materially help audits.

## Domain ownership

- `GameState` is a transparent struct and the root of deterministic gameplay.
- The game domain must not include SDL, Gubsy, ImGui, filesystem settings,
  audio devices, ROM parsing, or renderer resources.
- Keep decoded content immutable after startup.
- Keep authored spawn records separate from runtime entity state.
- Keep entity existence, activation, simulation, camera visibility, and
  rendering/clipping separate.
- Keep original and expanded behavior behind explicit policy values. Do not
  scatter camera-mode checks through actor-family behavior.
- Emit semantic events for audio and presentation. Do not infer gameplay by
  scraping rendered pixels.

## Main loop

- Do not create an `Application`, `App`, `Engine`, or context struct that merely
  bundles every independent domain.
- `main.cpp` directly owns content, `GameState`, settings, replay, video, audio,
  controls, debug UI, window/runtime, frame input, and frame clock.
- Keep the loop visibly divided into three commented phases:
  1. update time, pump events, and sample input;
  2. advance zero or more fixed deterministic game steps;
  3. render once and pace/present the host frame.
- Cleanup and persistence remain explicit at the bottom of `main`.
- Small configuration or command-line structs are fine. The prohibition is on
  an aggregate application owner that hides the domain graph and loop.

## World policies

- Decode one immutable set of authored level and spawn content. Do not maintain
  separate Original and Expanded spawn databases.
- World policy is an optional enhancement axis, independent from the gameplay
  behavior preset and display layout.
- Original policy retains the 160x144 camera, original triggers, nine ordinary
  actor slots, dedicated item slot, despawn/respawn, camera locks, room resets,
  bosses, and autoscroll where observable.
- Expanded policy uses world coordinates and persistent entity identity.
- A larger or zoomed-out camera must never accidentally activate gameplay.
- Expanded activation is based on authored world triggers and explicit policy.
- Once an authored entity activates in expanded mode, camera clipping alone
  must not delete or reset it.
- Every actor ID and every direct level spawn receives a recorded expanded-mode
  policy before the feature is complete.
- Territory-constrained roaming is an explicit tool for preserving encounter
  character. It must be based on the original encounter region, terrain, and
  activation point, not a universal invisible box.
- Visible activation must be legible: an actor may already inhabit its
  territory, fall in, emerge, rise, launch, or otherwise enter using an
  actor-appropriate presentation. Avoid unexplained pop-in.

## Content and evidence boundaries

- Validate only the supported 65,536-byte World Rev A ROM.
- Extract immutable, named content at runtime with exact source provenance.
- No ROM offsets outside content/provenance modules.
- Do not commit ROMs, extracted assets, reference assembly, save states,
  captures, traces, or private scenario material.
- The public executable must not link GBRE, mGBA, the reference port, or the
  private RE repository.
- Development may consult:
  - `../native-gb-super-mario-land` as the executable native reference;
  - `../native-gb-super-mario-land-re` for private evidence;
  - `../GBRE` for comparison tooling;
  - `../native-gb-tetris-modern` for application and clean-code shape.

## Change discipline

- Preserve established behavior unless the task deliberately changes it.
- Original compatibility and expanded gameplay are independently testable.
- Do not mark plausible approximations as complete.
- Temporary behavior must use `TODO(original):`, `TODO(expanded):`, or an
  explicitly named development fallback.
- Remove temporary paths once authoritative behavior replaces them.
- Do not perform broad style rewrites unrelated to the active semantic unit.
- Keep `PLAN.md`, `TASKS.md`, and the actor-policy workbook current as evidence
  changes.

## Completion discipline

- A decoded sprite is not an implemented actor.
- A visible level is not a working campaign.
- A widened renderer is not persistent-world gameplay.
- A policy applied to several representative enemies is not an all-actor audit.
- Run focused tests during implementation and the full Debug, Release, and
  ASan/UBSan gates before completion.
- Finish with clean-checkout validation and ordinary controller playthroughs in
  both Original and Expanded modes.
