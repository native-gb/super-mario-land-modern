# Distribution boundary

This document defines the public boundary for **SML Modern**. It does not clear
the fidelity reference or private reverse-engineering repositories for release,
and neither reference implementation is a website runtime dependency.

## Release model

The distributed source, desktop executable, JavaScript adapter, and WebAssembly
module contain an independently written engine and content decoders. A user
supplies the one supported cartridge image locally. The validated cartridge is
decoded in memory and is never uploaded, bundled, or persisted by default.

The browser and desktop builds must not contain a ROM, extracted graphics,
music, sound, level maps, screenshots, save states, assembly, reference-runtime
code, or private observation material. Website catalog art must be original and
generic rather than a cartridge-derived screenshot or Nintendo mark.

## Classification rule

| Class | Examples | Public implementation rule |
|---|---|---|
| Runtime-decoded expression | Graphics, metasprites, music data, level maps, title/bonus layouts, dialogue, credits | Decode from the validated user ROM into an immutable catalog with exact provenance |
| Functional behavior | Collision, movement, scoring, state transitions, actor timing, file formats | Independently written semantic code is permitted; do not retain packed ROM programs merely for convenience |
| Modern-authored behavior | Expanded world policy, cameras, interpolation, GPU atlas, debug tools | Keep in ordinary source and identify it as an enhancement where user-visible |
| Host integration | SDL/Gubsy ownership, browser lifecycle, persistence, controls | Must remain independent of cartridge content and reference runtimes |
| Development evidence | Disassembly, emulator traces, private scenarios, reference captures | Development-only; never linked, copied, fetched by a release build, or placed in a public bundle |

Literal cartridge tables receive the stricter treatment when they primarily
select audiovisual presentation or contain authored text. Small independently
expressed numeric rules may remain as semantic behavior when they are needed to
implement function, but their purpose must be clear and they must not preserve
an interpreter-shaped ownership model.

## Implemented content firewall

The immutable content layer currently decodes:

- the exact supported cartridge identity and header;
- campaign terrain, rooms, items, warps, goals, and authored spawns;
- actor definitions and semantic command streams;
- background, sprite, title, player, and ending-object graphics;
- demonstrations, music programs, instruments, effects, and wave data;
- HUD, title-header writes, bonus-board writes, pause/game-over/time-up layouts;
- credits, ending messages, bonus sprite selections, ladders, prizes, and final
  ending letter tiles.

The dedicated power-up slot consumes the decoded actor command catalog. It does
not retain a second packed copy of an actor's cartridge script.

## Automated gates

`scripts/audit-distribution.py` rejects cartridge and extracted-media files in
the publication tree or reachable Git history, cartridge-authored ending/credit
strings in the current tree, historical source blobs, or artifacts, private
runtime markers in artifacts, and nontrivial 32-byte ROM runs in a supplied
executable or WebAssembly module.

The source audit runs without a ROM:

```sh
./scripts/audit-distribution.py
```

During a deliberate history rewrite, the candidate snapshot can be checked
before the old commits are removed:

```sh
./scripts/audit-distribution.py --current-only
```

That exception is preparation-only. A publishable repository must pass the
ordinary history-aware command after the rewrite.

Release artifact auditing adds the developer-owned validation ROM locally:

```sh
./scripts/audit-distribution.py \
  --rom "roms/Super Mario Land (World) (Rev A).gb" \
  --artifact build-release/native-gb-super-mario-land-modern
```

The web repository performs the same artifact audit on the generated JavaScript
and WebAssembly before deployment. Generated bundles remain ignored build
artifacts rather than source-controlled files.

The playable adapter lives in `native-gb-web/runtime/sml`. It owns the Modern
domains directly, uses browser RAF time without native sleeping, and has passed
an Emscripten build plus Chromium coverage for both renderers, interpolation
ceilings, tools, persistence, visibility, audio, and fullscreen. Its catalog
entry is enabled. Public deployment still requires the exact Modern commit to
be published and pinned; an empty source pin deliberately makes an unpinned
remote build fail.

## Website and licensing gate

The playable website target is SML Modern only. The browser must verify the ROM
locally before loading the runtime, pass bytes directly into WebAssembly memory,
store settings and campaign progress under a game-ID and ROM-hash namespace,
and discard the supplied bytes when the runtime stops.

SML Modern, Gubsy, and `gb-audio` are GPL-3.0-covered components. Any hosted
object code must provide equivalent access to the exact corresponding source,
dependency revisions, adapter source, and build scripts. The surrounding static
site may retain its own license, but the linked SML Modern runtime and adapter
are distributed as a GPL-compatible unit.

Passing these engineering gates is not a legal opinion. Public deployment
remains contingent on a qualified IP review and carries non-zero takedown or
enforcement risk even when no copyrighted cartridge content is distributed.
