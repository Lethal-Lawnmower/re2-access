# Pathfinder

State, 2026-12-19: built, simulated and wired into test 11 as the objective beacon, see [auto-nav.md](auto-nav.md). Never heard or used in the game yet.

## Parts

| File | Does |
|---|---|
| `tools/make_maps.py` | `private/navi/*.json` to one small file per area, `private/maps/*.map` (format 1) |
| `src/nav/walk_map.*` | reads a map; search from the goal; straight way; doors in the right order |
| `src/nav/guide.*` | where the beacon sounds and what is said on the way |
| `src/sound/` | output, `.wav` reader, Steam Audio; taken from MK11 Access and changed to metres with y up |
| `third_party/krypt-sounds/` | the seven Krypt sounds; `way` and `arrived` are used by the guide |

## Behaviour

- Start: "name, metres on foot, direction". With a closed door on the only way: ", way closed: " and the door's words.
- Beacon 2.5 m ahead on the way, nearer when a corner would hide it: the straight line to it is always free. 0.9 s apart from 30 m on, down to 0.2 s. No change of pitch (as in MK11; open decision).
- Within 5 m, once each: closed doors, "Ladder up/down", "Lift up/down", "Drop down", "Way on" (a scene or a bridge takes the player over).
- Pushing the stick for 1.5 s without moving: "Blocked, another way, ..." or "Blocked, direction". Not said at a closed door that was already told.
- Edges higher than 0.6 m lead only downwards, except links the game marks "Step", up to 1.4 m.
- `order_of_doors`: what to fetch and open, in which order; doors that are not needed are dropped. Up to 18 ms, so only on request and not in the game's thread.

## Directions

Heading 0 is +z and a quarter turn is +x, and **+x is to the left**. Measured in the play of test 9: 401 of 414 steps and 123 of 128 camera turns agree. The earlier assumption (+x right) was wrong and is corrected.

## Checked

| Check | Result |
|---|---|
| `walk_map_test`, `guide_test` (invented floors) | all passed |
| `walk_map_trial`, 8,693 ways on nine maps | none leaves the floor, none through a closed door; search at most 0.44 ms, way at most 0.7 ms |
| `guide_trial`, a walker that only follows the beacon | all 688 walks with an open way arrived |
| `order_trial`, invented keys and locks, plans carried out step by step | 105 plans with up to 9 doors, 144 times "no way"; 0 wrong |
| `sound_check` under Wine, all seven sounds | the right ear hears a sound on the right 0.66 to 0.75 ms earlier; walls muffle to 12 to 33 % |
| `check_ways.py`, straight level stretches against the collision files | no fixed wall crossed in the police station (2,003) and the first area (1,351) |

`door.wav` is so deep that loudness does not tell its side, only timing. `way.wav` is the clearest (12.5 dB louder on its side).

Faults found by the trials and removed: beacon behind corners, up a ladder only to climb down again, floor of the storey below taken for the player's, old beacon position after a ladder, a search of 2.3 s for the order of doors.

## Open

- `check_ways.py` still reports fixed walls in other areas: orphanasylum 217 (two states of the same rooms lie over each other, so probably not real), orphanapproach 32 (`st1_632_0_mesh` most), crocodiliaarea 16, wastewater 11 (`wall_01`), laboratoryundermost 5 (turntable), laboratory 1. Not judged.
- Also needed from the running game: which map, which doors are closed, locked and from which side, keys held, things seen.
- Doors, carts and barriers that move are only known by "Blocked" until their state is read live.
- List of goals and its buttons.

## Buttons, for the decision

From `keyassignuserdata.user.2`, default layout, key numbers read in the order of `InputDefine.Kind` (inferred, "Run, L3" agrees with it): L2 aim, R2 attack, L1 second weapon, **R1 change ammunition**, square reload, triangle inventory, L3 run, R3 reset camera, touchpad map. The directional buttons choose weapons. Nothing is free. Recommendation: hold R1 for the list, a short press keeps its job.

## Next

1. The user decides the buttons.
2. Live state of doors and keys, map files and sounds in the installer, list of seen things, then the first test in the first area.
