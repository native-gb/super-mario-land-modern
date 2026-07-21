# Reference validation

Original mode has three independent development gates. They consume the
ignored World Rev A ROM and optional private sibling repositories, but none of
that evidence is linked into or required by the public executable.

## Semantic traces

`scripts/compare-reference-semantics.sh` builds the clean scenario adapter and
runs the curated cartridge scenario corpus from
`../native-gb-super-mario-land-re`. The adapter translates named setup values
into `GameState` and emits named observations after each deterministic step. It
does not emulate cartridge RAM or add encoded memory ownership to the game.

The corpus currently contains 68 scenarios. It covers title and demo flow,
movement and camera behavior, actors and contacts, blocks and power-ups, pipe
rooms, platforms, vehicles, goals, bonus play, death/game over, and long
campaign routes. Exact scenarios compare every synchronized observation; the
few title/reset scenarios with deliberately sparse observations compare their
named landmarks.

`scripts/compare-reference-controller.sh` repeats the same corpus through an
SDL virtual gamepad, Gubsy's persisted binding profile, and the public
`read_buttons` path. The adapter rejects a tick immediately if the requested
Game Boy buttons do not survive that host-input boundary exactly. Thus the
longest 11,447-step campaign route and every focused scenario exercise the same
controller mapping used by the application rather than injecting `StepInput`.

`scripts/compare-expanded-controller.py` then compares direct and virtual-pad
traces under Expanded policy at 1920x1080, zoomless 3440x1440, and maximum-zoom
3840x2160 views. Its representative set includes expert spawns, death/continue,
pipe transitions, both vehicle controllers, and the long campaign route. This
is a controller-path and camera-independence gate; it does not replace the
human encounter-readability matrix in `PLAYTEST.md`.

## Presentation captures

`scripts/compare-reference-presentation.sh` builds both public capture tools,
generates their outputs in a temporary directory, and byte-compares 546 PPM
frames. The set covers the 160x144 title, gameplay, HUD, rooms, pause, bonus,
death, bosses, Fake Daisy route, final ending, and credits. Nothing generated is
retained in the repository.

## Audio driver

`scripts/compare-reference-audio.py` drives all 19 clean decoded music programs
and compares their channel timers, durations, section/stream positions,
instruments, periods, vibrato, stereo masks, and register programs against
samples from the cartridge driver. The cartridge hook can land between channel
updates, so the existing comparator aligns each video-frame sample to an exact
64 Hz driver boundary and rejects unmatched state.

PCM output uses the shared `gb-audio` synthesizer. ROM-backed audio tests prove
that every program executes and produces audible 48 kHz stereo output, while
the driver comparison proves the register state supplied to that synthesizer.

Run the gates from the repository root:

```text
./scripts/compare-reference-semantics.sh
./scripts/compare-reference-controller.sh
./scripts/compare-expanded-controller.py
./scripts/compare-reference-presentation.sh
./scripts/compare-reference-audio.py
```

## 2026-07-21 finishing-pass result

The cleanup executable is exactly equal to the public `47d3b08` baseline in all
68 scenario traces and all 546 presentation captures. The current private
siblings are newer than that baseline and the optional direct/controller
comparators now report the same four pre-existing semantic deviations:
`bonus-3up`, `breakable-block`, `world-1-2-completion-route`, and
`world-1-2-lift-crossing-route`. The current presentation reference differs in
24 captures covering the Fake Daisy, bonus, and pipe paths. Running the
untouched `47d3b08` adapters against the same siblings reproduces those results,
while cleanup-vs-`47d3b08` remains exact.

The Expanded direct/virtual-controller matrix passes all 18 combinations, all
19 audio programs match the cartridge driver samples, and the controller
reference run adds no host-input-specific deviation. Until the sibling evidence
and public baseline are deliberately reconciled in a separate behavior task,
the finishing pass uses exact `47d3b08` equivalence as its non-regression gate.
