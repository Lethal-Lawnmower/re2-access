# The play log

Asked for by the user on 2026-12-19: all data for a super detailed play log, walls, NPCs, enemies, and above all the body of enemies: where each part is, what is hit and what comes of it.
State: **works in the game** (test 9, 2026-12-19, 224 s): all 20 hooks set, no late picture, 4 of 4 hits on the scanned body part (1 cm off in the middle, 6 cm at most), none of 424 checked steps through a measured wall. Test 10 corrects two faults: only 64 of 142 flag lists were read, and an enemy's sight was written every picture. Not seen yet: map lines (there was no map), limbs lost, grabs, deaths.

It only reads. Files: `<game>/re2_access/playlogs/playlog-<date>-<time>.txt`, the newest 20, 512 MB each at most. They hold game data and spoilers: never publish.
Off: `settings.ini`, `[log]`, `play=0`.

Every line: `<ms> <TYPE> <fields>`, free text last after `|`. Numbers of the game (body part, weapon, item ...) are explained by the `#enum` lines at the top, read from the game itself.

## Where things are

| Type | How often | What |
|---|---|---|
| `S` | 20 a second | player place and facing, camera place and direction, both sticks, 40 states as bits (names in `#flags`: walking, aiming, reloading, grabbed, in a scene ...) |
| `PAD`, `STATE` | on change | buttons; room, map part, floor, health, weapon and loaded rounds, ground kind, body size, wall contact, camera kind |
| `WALL` | 5 a second while moving, otherwise every 5 s | distance in 48 fixed directions up to 12 m at 0.25, 0.95 and 1.6 m height, with the names of what stands there |
| `FLOOR` | the same | height of the floor under and around the player (0, 0.5, 1, 2 m away): steps, drops |
| `STUCK` | on change | stick pushed, no movement for 0.7 s |
| `N` | 5 a second on change | other people up to 40 m |
| `DOOR`, `ITEM`, `THING` | every 1, 2, 3 s on change | doors (locked, opened, side), items, everything else that can be used; up to 25 m, with "in view" or not |
| `PROMPT` | on change | what the player could use right now |
| `MAPDOOR`, `MAPPLACE` | on change | what the player's own map knows |

## Enemies and hits

| Type | How often | What |
|---|---|---|
| `E` | 10 a second, up to 30 m | kind, place, facing, distance, angle from the middle of the picture, wall between or not, health, stagger, whether it has noticed the player, action, burning and so on |
| `BODY` | up to 10 a second, up to 18 m | every volume that can be hit: part, side, place, size, switched on or off; also its attack volumes |
| `SKELETON` | every 10 s | all joints with names and places |
| `AIM` | 20 a second | everything on the line from the camera through the middle of the picture: enemy, part, side, distance, and the wall behind |
| `SIGHT` | on change | what the game itself says is under the sights |
| `FIRE`, `RELOAD` | each | weapon, rounds, muzzle |
| `HIT` | each | who, part, side, damage, stagger, limb damage, killing, armoured, weapon, exact place. One hit comes from several sources (`any`, `enemy`, `player`, `attack`): count only one of them |
| `REACT` | each | what the enemy does about it (stun, knockback, down ...), critical or not |
| `LOSS`, `BREAK`, `LIMB`, `PARTS`, `DEAD` | each | health lost, limb broken or lost, its level, death |
| `GRAB`, `SENSE` | each | player grabbed; enemy saw, heard or touched something |

The game's parts: head, chest, stomach, shoulder, upper arm, forearm, hand, thigh, shin, foot, and two special ones for some enemies; each left, right or middle.

## Story: what opens what

User, 2026-12-19: event flags and story triggers are crucial for the pathfinder. The game keeps one list of named variables (`ropewayglobalvariables.uvar`, about 4,200 entries: doors, scenes, objectives, items taken, files read ...). Its names are in clear text.

| Type | How often | What |
|---|---|---|
| `FLAG` | on change, seen within a second or two | any of those flags, old and new value; `at first` is the state when the log began |
| `SETFLAG` | each | the moment the game's own function sets one (flags set by state machines only show up as `FLAG`) |
| `RULE` | once for each loaded object, again on change | which flags and items a lock, lever, item or story trigger asks for, which flags it sets, which scene it starts, its place; for triggers and gimmicks also the box it works in |
| `TRIGGER` | each | a trigger went off: where, which kind |
| `STORY`, `EVENT` | on change | scenario step, difficulty, scenes ordered and playing |
| `OBJECTIVE`, `OBJECTIVERULE` | on change | the objective shown, the state of all of them, and the flags that start and end each |
| `INVENTORY` | on change | what the player carries |

Conditions (`Logic`) are explained by the `#enum` lines. `RULE` only knows the loaded part of the building, and rules inside state machines (`.fsmv2`) are not in it.
For the whole game at once: [story-rules.md](story-rules.md).

**Use in the mod:** a way is closed while its flag or key is missing. What the player has not found out yet must not be spoken ("opens with ..." only when the game has shown it): no spoilers.

`SAY` is every spoken line, `PERF` the log's cost, `LATE` a picture over 0.1 s.

## Reading it

    python3 tools/play_log.py LOG          # content, what is missing, whether hits fit the scanned bodies and steps fit the walls
    python3 tools/play_log.py LOG --hits   # every hit on an enemy
    python3 tools/play_log.py LOG --story  # flags, triggers, scenes and items in order (spoilers)
    python3 tools/play_log.py LOG --type DOOR

Not recorded: the game's sounds, and walls nobody came near. The whole building's walls: [walk-map.md](walk-map.md).
Code: `src/play_log.cpp` (sampling), `src/play_hits.cpp` (fight hooks), `src/play_story.cpp` (flags and rules), `src/rays.cpp`, `src/play_file.cpp`. Slow work is spread over pictures.
