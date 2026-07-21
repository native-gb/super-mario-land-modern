# Controller playtest matrix

Automated tests establish deterministic mechanics, content reachability,
camera independence, exact Original traces, and exact Original pixels. The
three remaining `TASKS.md` gates are intentionally human acceptance checks for
controller feel, encounter readability, audio feel, and compositions that are
awkward to reduce to assertions.

The SDL virtual-controller gate has already exercised all 68 Original
cartridge scenarios through the public controller bindings. The Expanded
controller gate has also compared representative normal, expert, pipe, game
over, vehicle, and long-route scenarios against direct input at every view
configuration below. Those gates cover binding correctness and deterministic
behavior; they do not replace a person judging a physical controller, audio,
or full-campaign composition.

Use the Release executable and a gamepad. Keep the behavior preset on Original
unless a row explicitly asks for Enhanced behavior; world policy and view
layout are independent choices.

```text
./scripts/test.sh release
./build-release/native-gb-super-mario-land-modern --tools
```

The F1 state setup may be used to repeat a level or encounter, but a campaign
row only passes after its title-to-ending route is completed without state
skips. Record the date, controller, host resolution, failed level/encounter,
and replay position for every defect.

## Original policy

Complete both campaign populations at the original 160x144 layout:

- normal title start through all twelve levels, all entered pipe rooms, each
  bonus route used by the run, all four world bosses, final rescue, hangar,
  credits, and THE END;
- expert title selection through all twelve levels and the final ending;
- one death/checkpoint restart, one game over/continue, pause/unpause, and one
  controller-only settings edit during the combined runs;
- listen for stuck voices, incorrect music restoration, missed effects, or
  controller edges that fire twice or disappear.

The run fails for a collision snag, impossible authored route, wrong restart,
missing actor or projectile, visible slot-order error, broken bonus/ending
transition, input failure, or presentation/audio defect.

## Expanded policy

Complete normal and expert populations with `--expanded` at each of these
representative view configurations:

| Window | Zoom | Purpose |
| --- | ---: | --- |
| 1920x1080 | 1.0 | native-sized widescreen follow |
| 3440x1440 | 0.125 | minimum zoom, ultrawide full-world pressure |
| 3840x2160 | 8.0 | maximum zoom and edge composition |

At minimum, one normal and one expert run must be a complete title-to-ending
campaign. The other four rows may use F1 level setup, but together must cover
all twelve levels in both populations.

For every row, deliberately pan or widen the view across dormant encounters,
leave and return to several activated encounters, enter a pipe room, die after
a checkpoint, and revisit roaming enemies. Fail the row if camera movement or
zoom activates gameplay, an actor pops in without its reviewed entrance,
camera clipping deletes persistent state, a territory lets an enemy wander
into unrelated gameplay, dormant actors reveal concealed pipe/terrain content,
or a scripted boss/vehicle/ending camera changes behavior.

## Sign-off

When the matrix passes, update the three remaining `TASKS.md` boxes and add a
short dated result below. Do not mark a row complete solely from automated
tests or a debug-camera inspection.

### Results

- Pending human controller runs.
