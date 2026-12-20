# Navigation: what earlier projects teach

Written 2026-12-19 from the user's GTA San Andreas project (notes and six play sessions, 2026-12-11 to 13) and the Krypt of MK11 Access (the `game-3d-navigation` skill).
Nothing here is built in this mod yet. Full San Andreas notes: `private/reference/gta-san-andreas/` (copies, not public).

## How much data a navigation system needs

| Data | San Andreas | Here |
|---|---|---|
| World shape | 43 797 objects, 2.5 million triangles, about 190 MB in memory | Smaller, but floors above each other and narrow rooms, so finer. About 2000 `.mcol` files in the file list |
| Ready paths | 68 237 path points; knew no walls | Navigation meshes in the game's files; whether they cover the player's ways is **not proved** |
| Body limits | step, climb, jump, slope, falls, swimming: each measured with a probe in the running game | width, height, step, stairs, ladders, places where the game moves the player. Measure, do not guess |
| Live state | targets, vehicles, people | doors, locks, items, objective, enemies |
| Links between places | 376 entrances; interiors have coordinates of their own | which rooms a door joins, floor, state on the player's map |
| Play log | 10 samples a second, about 10 to 15 MB an hour, 5 microseconds a picture | position and camera once a second: far too little |

## Rules, each paid for with a fault

| What happened | Rule |
|---|---|
| The straight beacon led up a steep storm drain; two minutes lost | Guide along a walkable way, never in a straight line |
| The path network ended at a wall 50 m short; the first leg to it was a straight line | Check every leg against walls, the first and last too |
| The user circled 75 s below a target that was 3 to 4 m higher | Say height from 2.5 m on, and the floor. The same spot on another floor is not near |
| The target was an interior position, so the way led out of the city | Aim at the door that leads there |
| Near the goal it switched between "direct" and a new route, over and over | Different limits for switching on (30 m) and off (45 m); scale down for rooms |
| A moving target was announced as a new one every 1.5 s | Same goal, same announcement. Only a new goal speaks |
| A new route said its first bend at once | Say nothing about the first steps; do not repeat a turn after a new route |
| The climb sound chirped at every low wall, and came and went | Few kinds of cues, hold each for a moment (0.4 s there), separate volume |
| The beacon fell silent when its rule did not know the target | Log why there is no target. Silence must be explainable |
| A test placed by teleport gave false results | Let the character walk in tests, and check that it stands where it should |
| A fix made from a guess failed twice; a live read found the cause at once | Record what the reader saw before changing it |
| Test menus worked, the real one did not (other memory area) | Only the real screen counts |

From the Krypt, still valid: doors have three states (open, closed, unseen), say what opens a door, test against a real walk, simulate before asking the user, close gaps narrower than the body.

## What does not carry over

Vehicles, roads, traffic, compass headings and "in 20 metres turn left". Rooms, doors and keys are closer to the Krypt.
The beacon there rose in pitch with height (the user asked for it); in MK11 the user wanted no pitch change. **Ask here.**

## Play log this mod needs

Built on 2026-12-19, more than listed here: [play-log.md](play-log.md).

Before navigation is designed further, per session, text file, kept on the player's PC, never uploaded:

- 10 times a second: position, floor, heading, speed, camera, stick, on foot or moved by the game.
- On change: room, objective, health, weapon, ammunition, every prompt that appears and whether it was used.
- Doors near by with the state on the player's map; items and enemies only as ids (this file is private and full of spoilers).
- Bumps: stick pushed, no movement, where and how long. This finds wrong walls and missing guidance.
- Everything spoken and every cue with its reason, including "no target because ...".
- Its own cost; the game's slow pictures.

## Order of work

1. The play log above.
2. Compare navigation mesh and collision with a real walk: floor under every position, no wall crossed. The route from test 6 (321 samples) is a first check, the finer log the real one.
3. Doors, rooms and floors from `UIMapManager`.
4. Routes and beacon, simulated from many places and with invented door states.
5. Touch cues ([haptics.md](haptics.md)), then enemies, each designed with the user.

Sighted parity stays above all: the mod may know the building, but it tells only what the game has shown.
