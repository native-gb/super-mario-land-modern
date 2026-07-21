# Expanded actor-policy workbook

## Purpose

Every decoded actor definition and every direct level-spawn context must receive
an explicit expanded-world policy. This prevents representative enemies from
silently becoming the policy for unrelated bosses, fixtures, projectiles,
platforms, transformations, and support actors.

Detailed ROM addresses and private evidence stay in the `-re` repository. This
public workbook records clean semantic decisions and stable tests.

## Required record

For each actor ID, record:

- semantic name and family;
- every level/room/direct/scripted spawn context;
- persistent identity owner: authored spawn, parent, encounter, or transient;
- dormant visibility and activation trigger;
- entrance presentation when activation may be visible;
- simulation policy before and after activation;
- natural territory and boundary response;
- off-camera behavior;
- child/projectile ownership and budget;
- defeat, consumption, transformation, and reset behavior;
- Original-mode semantic test;
- Expanded-mode policy test and playtest note.

## Policy vocabulary

Use concrete terms in the table:

- `Authored`: stable identity originates in a level spawn record.
- `Fixture`: visibly exists before behavior activation.
- `Triggered`: dormant until a world/player/event trigger.
- `Parented`: identity/lifetime belongs to a source actor or encounter.
- `Transient`: an effect/projectile with explicit bounded lifetime.
- `Patrol`: constrained to reviewed encounter territory.
- `Terrain`: ordinary terrain/path behavior already constrains it.
- `Arena`: constrained by a boss or room encounter.
- `Global`: may legitimately persist and move without a local territory.
- `Original-only`: compatibility-only support with a different expanded form.

Do not mark a row reviewed until direct spawn contexts and transformations are
accounted for. Actor IDs that are support or terminal forms still need policy.

## Implemented runtime matrix

`src/game/entities.cpp` contains an explicit 99-entry table; no actor falls
through to a representative-family guess. The entries use these exhaustive
groups:

- `Authored persistent`: `00,04,0C,0D,0E,10,16,1D,20,24,31,35,3C,3F,42,52,53,56`.
- `Fixture`: `02,06,07,09,0A,0B,13,14,25,2F,36,38,39,3A,3B,49,54,55,59`.
- `Encounter`: `08,1A,32,48,60,61`.
- `Transient`: `01,05,0F,1C,21,27,3D,40,43,57`.
- `Parented`: every remaining support, transformation, projectile, composite
  part, and item ID. Dynamic instances inherit the parent's encounter
  territory and receive their own stable runtime identity and bounded budget.

Entrance presentation is likewise explicit:

- Fall from above: `0C,0D,25,35,37`.
- Rise from terrain: `02,07,28,2A,2C,2D,55,5B`.
- Emerge from a pipe: `06,49`.
- Launch from a perch/source: `09,1E,30,45,4B,51,58,5A,5C`.
- Already-present authored residents and fixtures begin active simulation at
  level start. Fixture launchers do likewise. Concealed, parented, transient,
  and encounter actors remain hidden until their explicit activation.

Concealed entrances use the explicit `entering` lifecycle before ordinary
actor commands begin. Falling actors descend from above the world, terrain and
pipe actors rise sixteen pixels into their authored anchor, and territory-edge
approaches walk to that anchor. Entering actors render and retain identity but
do not collide or execute their actor program until the entrance completes.

Territory responses preserve the authored encounter shape:

- Reverse/patrol: `00,04,0A,0B,13,14,16,1D,20,24,29,2B,31,34,38,39,3A,3B,3C,3F,47,56`.
- Return to encounter center: `08,0E,10,1A,32,42,52,53,5B,60,61,62`.
- Perch: `02,06,07,09,25,2E,2F,36,49,55`.
- Orbit: `48,54,59`.
- Relaunch after leaving vertical world bounds: `0C,0D,35`.
- All remaining support and transient actors use their parent/script lifetime
  rather than an invented patrol response.

Kumo (`0E`) treat their authored spawn as the right edge of a 104-pixel patrol:
three complete jumps left, then three right. Mario within 80 horizontal pixels
redirects the next complete jump without advancing that patrol; the patrol
resumes when he leaves range. Pionpi (`56`) select an inward direction at
territory bounds. Both change direction only between arcs, never between ascent
and descent.
Bunbun (`42`) keeps the direction selected by its Expanded patrol through
script restarts, pauses on its authored firing cadence, and drops arrows while
travelling both ways.
Batadon (`3C`) likewise commit to a complete jump: nearby Mario selects the
next arc, while a distant Batadon alternates around home and biases an escaped
arc back toward its authored center.

The vehicle-stage adaptations retain the decoded movement paragraphs but give
them persistent world-space homes. Yurarin (`1D`) preserve their current swim
heading across the cartridge's forced-left restart and track Mario vertically
only within their local airspace. Yurarin Boo (`24`) and Gunion (`20`) remain in
authored vertical lanes; Yurarin Boo face and fire at Mario only within a
160-pixel encounter range. Honen (`10`) sleep at their authored water line until
Mario approaches, complete one rise/fall cycle, then reset below the surface
for a fixed cooldown.

Roketon (`52`) fly a visible two-way circuit. Their leftward pass may track and
fire at nearby Mario; their rightward return aims back toward its authored
height and suppresses the attack. Authored Chicken (`53`) mirror their decoded
cruise and full swoop at territory edges, use a world-space close-range test,
and turn only between complete cycles. Boss-spawned Chicken retain the one-way
attack script and retire beyond their parent's arena instead of adopting the
authored patrol.

Expanded child actors inherit a source-relative encounter envelope with no
patrol response. They retire after leaving it by 64 pixels and recycle their
dynamic record. This covers horizontal King Totomesu fire breath (`1E`), Gunion
fireballs (`22`), and Pipe Cannon/Gira shots (`4A`/`4B`) as well as vertical
Bunbun arrows, so persistent sources cannot exhaust their child budget. Distant
Yurarin Boo, Gao/Nyololin, Pipe Cannons, and Roketon remain animated without
firing projectiles across the global stage.

The block-content audit covers all 75 cartridge records. Seventy-two use the
power-up, life, star, multi-coin, or empty paths; the remaining three create
the special `07` actor which rises and transforms into lift `13`. Those lifts
occur twice in World 1-3 and once in World 3-2. Faithful Original behavior
retains the shared reserved content slot. The independent block-content actor
enhancement removes that hardware constraint, while Expanded mode inherently
gives each released lift a stable dynamic identity. The campaign platform pass
also covers `0A`, `0B`, `13`,
`14`, `36`-`3B`, and `47`; transformed platform states now adopt their own
Expanded lifetime instead of retaining the source fixture lifetime.

Triggered activation thresholds are world-coordinate player-progress
thresholds: 256 pixels for ordinary actors and 320 for arena encounters.
Camera position, viewport dimensions, and zoom are never inputs. Waiting actors
never render as frozen previews; terrain/pipe entrances stay concealed until
their semantic entrance begins, and Original mode continues to use the
nine-slot stream.

World 1-3 falling slabs (`0C`) are one-shot hazards per encounter. Original
retires a slab below the 160x144 screen; Expanded retires it at the stage
boundary instead of repeatedly relaunching it into a globally visible view.

World 3-1 Tokotoko (`31`) and Batadon (`3C`) retain the cartridge's
progress-edge encounter timing. Expanded keeps their identity dormant until
Mario reaches that edge, then visibly drops them from above before their fast
run or bouncing patrol begins. They no longer finish the entrance or roam away
from home while Mario is elsewhere in the globally simulated stage.

Run `sml-modern-actor-audit <Rev A ROM>` to enumerate every direct normal or
expert record, `SpawnActor` parent, hit-table replacement, script transform,
and decoded command sequence from the immutable catalog. This is the repeatable
context audit behind the
status column; it deliberately reports semantic IDs rather than private ROM
addresses.

## Actor catalog audit

`Implemented` means the ID has an explicit runtime policy and its direct,
parented, and transformed contexts are covered by the audit tool. `Verified`
is reserved for the focused Original/Expanded traces and named controller
playtests required by the completion evidence below.

`tests/expanded_policy_tests.cpp` exhaustively asserts lifetime, entrance,
territory response, activation distance, camera-independent materialization,
entrance completion, and stable reset behavior for all 99 IDs.

| ID | Reference identity | Likely role to investigate | Status |
| --- | --- | --- | --- |
| 00 | Chibibo | authored patrol enemy | Implemented |
| 01 | Chibibo stomped | transformed terminal form | Implemented |
| 02 | Pakkun Flower | fixture/triggered plant | Implemented |
| 03 | Ganchan spawn/support | parented support | Implemented |
| 04 | Nokobon | authored patrol enemy | Implemented |
| 05 | Nokobon Bomb | transformed hazard | Implemented |
| 06 | Genkotsu | fixture/pipe hazard | Implemented |
| 07 | special platform source | triggered platform source | Implemented |
| 08 | King Totomesu | boss arena | Implemented |
| 09 | Pompon Flower | fixture/shooter | Implemented |
| 0A | Horizontal Platform | authored path platform | Implemented |
| 0B | Vertical Platform | authored path platform | Implemented |
| 0C | Falling Slab | triggered terrain hazard | Implemented |
| 0D | actor 0D | determine from evidence | Implemented |
| 0E | Fly/Kumo | authored roaming enemy | Implemented |
| 0F | Fly stomped | transformed terminal form | Implemented |
| 10 | Honen | vehicle/airborne enemy | Implemented |
| 11 | actor 11 | determine from evidence | Implemented |
| 12 | actor 12 | determine from evidence | Implemented |
| 13 | Lift | platform state | Implemented |
| 14 | Lift Ascending | platform state | Implemented |
| 15 | actor 15 | determine from evidence | Implemented |
| 16 | Mekabon | authored composite enemy | Implemented |
| 17 | Mekabon Head | parented/transformed part | Implemented |
| 18 | Mekabon Body | parented/transformed part | Implemented |
| 19 | actor 19 | determine from evidence | Implemented |
| 1A | Dragonzamasu | boss arena | Implemented |
| 1B | actor 1B | determine from evidence | Implemented |
| 1C | Mekabon/Suu stomped | transformed terminal form | Implemented |
| 1D | Yurarin | authored aquatic enemy | Implemented |
| 1E | Fire Breath | parented projectile | Implemented |
| 1F | actor 1F | determine from evidence | Implemented |
| 20 | Gunion | authored enemy/source | Implemented |
| 21 | Gunion Explosion | transformed effect/hazard | Implemented |
| 22 | Gunion Fireball | parented projectile | Implemented |
| 23 | Fireball | parented projectile | Implemented |
| 24 | Yurarin Boo | authored aquatic shooter | Implemented |
| 25 | Suu | triggered ceiling enemy | Implemented |
| 26 | actor 26 | determine from evidence | Implemented |
| 27 | Explosion | transient effect/hazard | Implemented |
| 28 | Mushroom in Flight | item emergence state | Implemented |
| 29 | Mushroom | persistent walking item | Implemented |
| 2A | Heart in Flight | item emergence state | Implemented |
| 2B | Heart | persistent walking item | Implemented |
| 2C | actor 2C | item/source role | Implemented |
| 2D | Flower Growing | item emergence state | Implemented |
| 2E | Flower | collectible fixture | Implemented |
| 2F | Torion Launcher | persistent source | Implemented |
| 30 | Torion | parented flying enemy | Implemented |
| 31 | Tokotoko | authored patrol enemy | Implemented |
| 32 | Hiyoihoi | boss arena | Implemented |
| 33 | actor 33 | determine from evidence | Implemented |
| 34 | Star | persistent moving item | Implemented |
| 35 | Falling Spike | triggered terrain hazard | Implemented |
| 36 | Drop Block | fixture/platform | Implemented |
| 37 | Drop Block Falling | transformed platform | Implemented |
| 38 | Diagonal Platform NE | authored path platform | Implemented |
| 39 | Diagonal Platform NW | authored path platform | Implemented |
| 3A | Small Vertical Platform | authored path platform | Implemented |
| 3B | Small Horizontal Platform | authored path platform | Implemented |
| 3C | Batadon | authored roaming enemy | Implemented |
| 3D | Batadon Stomped | transformed terminal form | Implemented |
| 3E | actor 3E | determine from evidence | Implemented |
| 3F | Gao/Nyololin | shooter family by context | Implemented |
| 40 | Gao/Tokotoko Stomped | transformed terminal form | Implemented |
| 41 | actor 41 | determine from evidence | Implemented |
| 42 | Bunbun | authored flying shooter | Implemented |
| 43 | Bunbun Stomped | transformed terminal form | Implemented |
| 44 | actor 44 | determine from evidence | Implemented |
| 45 | Arrow | transient/triggered hazard | Implemented |
| 46 | actor 46 | determine from evidence | Implemented |
| 47 | Ganchan | boss support projectile/platform | Implemented |
| 48 | Tamao | boss/arena enemy | Implemented |
| 49 | Pipe Cannon | fixture/source | Implemented |
| 4A | actor 4A | determine from evidence | Implemented |
| 4B | Gira | parented projectile | Implemented |
| 4C | actor 4C | determine from evidence | Implemented |
| 4D | actor 4D | determine from evidence | Implemented |
| 4E | actor 4E | determine from evidence | Implemented |
| 4F | actor 4F | determine from evidence | Implemented |
| 50 | actor 50 | determine from evidence | Implemented |
| 51 | Pompon Spore | parented projectile | Implemented |
| 52 | Roketon | authored flying enemy | Implemented |
| 53 | Chicken | authored flying enemy | Implemented |
| 54 | Roto Disc | fixture/orbit hazard | Implemented |
| 55 | Reverse Pakkun Flower | fixture/triggered plant | Implemented |
| 56 | Pionpi | authored jumping enemy | Implemented |
| 57 | Pionpi Stomped | transformed terminal form | Implemented |
| 58 | Dragonzamasu fire/support | boss-parented actor | Implemented |
| 59 | Chikako | fixture/electrical hazard | Implemented |
| 5A | Diagonal Gira | parented projectile | Implemented |
| 5B | Tatanga rising/support | boss encounter support | Implemented |
| 5C | Cannonball | parented projectile | Implemented |
| 5D | Small Cannonball part A | parented composite part | Implemented |
| 5E | Small Cannonball part B | parented composite part | Implemented |
| 5F | Small Cannonball part C | parented composite part | Implemented |
| 60 | Tatanga | final boss arena | Implemented |
| 61 | Biokinton | boss arena | Implemented |
| 62 | Tatanga positioning/support | boss encounter support | Implemented |

## Cross-cutting audits

In addition to the table, audit:

- every direct normal/expert spawn in all twelve levels;
- all actor-script `SpawnActor` commands;
- all hit-replacement transformations;
- block-content and dedicated item entities;
- score floaties, block fragments, player shots, and vehicle shots;
- boss support chains and global explode behavior;
- pipe/room entry and checkpoint reset behavior;
- vehicle-stage and ending-only actor placement;
- every original screen-relative or player-distance script command.

## Completion evidence

Each verified row links or names:

- focused Original semantic test;
- focused Expanded policy test;
- representative ROM-backed spawn test;
- presentation/entrance check when visible activation is possible;
- controller playtest location and result.
