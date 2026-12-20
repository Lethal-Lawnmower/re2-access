# What opens what: the game's story rules

2026-12-19, asked for by the user: decode the scene files and the state machine files, so that the pathfinder knows the whole game and not only the loaded rooms.
State: **decoded and checked against one short real play (the first area)**. Not used by the mod yet.

    python3 tools/unpack.py GAME private/RE2_RT_STM_Release.list private/unpacked .scn.20 .pfb.17 .user.2 .fsmv2.40 .motfsm2.42 .uvar.2
    python3 tools/story_rules.py private/unpacked private/reference/re-rsz/rszre2rt.json private/story/rules.json --log PLAYLOG
    python3 tools/re_files.py private/reference/re-rsz/rszre2rt.json FILE      # one file as text

The output is game data and full of spoilers: it stays in `private/`. A released mod must make it on the player's PC.

## The files

| File | What | Read |
|---|---|---|
| `.scn.20` | scenes: objects, places, settings | 2,876 of 2,876 unpacked, to the last byte (22 listed names are not in the game) |
| `.fsmv2.40` | state machines of doors, levers, story steps | 609 of 609; all 6,362 links lead to an existing state |
| `.motfsm2.42` | motion state machines | 358 |
| `.user.2` | data tables, among them the objectives | 1,610 |
| `.uvar.2` | the flag list: 142 lists, 4,080 names | all |
| `.pfb.17` | object templates | 2,015; some characters' templates are not read, not needed |
| `.bhvt.40` | enemies' decision trees | not decoded (270), not needed for the way |

How classes are saved comes from `rszre2rt.json` of alphazolam/RE_RSZ (MIT, commit 871a1d5c). Five classes have another check number in this game version (settings and managers, none of the way).

## How it fits together

A control object (`Door_..._control`) names the thing it moves (`bodies`: the place where the player meets it). Its trigger starts a state of its state machine. The machine's actions look up settings by a key name: which flags to ask for (`CheckFlagSettings`), which to change (`SetFlagSettings`), which scene, which item.
Locks: `setting` 0 none, 1 the same from both sides, 2 each side its own. `key` 0 cannot be unlocked from here, 1 needs an item, 2 by hand from this side.
`steps`: what a machine does, `needs` = questions that had to be answered yes on every way there, `not_before` = answered no earlier, mostly "was it done already when the room was loaded?". Not to be read as "must be false at that moment": that mistake was made and found by the check below.
Flags are also set by areas one walks into (`AreaAccessSensor`), by enemies, at the end of scenes and by `SetBool` actions (`marks`, `steps`); by the game's code for scenes (`CF..`, `EV..`), items taken (`hasSm..`) and scenario steps.

## Checked against the play of test 9

| Check | Result |
|---|---|
| triggers that went off | 11 of 11 decoded with the same name and place |
| flags that changed | 19 of 24 with a decoded cause; the other 5 are scenario step flags and one mode flag, set by the game's code |
| conditions before flags were set | 8 of 8 true (scene flags rebuilt from the scenes seen playing, as test 9 did not read them) |
| doors near the player that a decoded control moves | 3 of 3 at the same place |

## Open

- 90 flags of the main game are asked for, but nothing found sets them. Some will be set by code, some are leftovers.
- 30 of 250 locks without the door's own place. 250 counts the extra modes' scenes too (`level_210`, `level_220`); it counts every version of a scene (characters, first and second run), not different doors.
- Seven or so items asked for have no known source yet.
- ~~Which scene version is loaded for which character and run~~ Found the same day: all four main runs use `level_100`, see [walk-map.md](walk-map.md).
- Only the first area is proved by play.
