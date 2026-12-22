# Objective beacon and the Accessibility options page

Asked for by the user on 2026-12-19: an "Accessibility" tab in the game's options with the volume sliders, later the controls; and as the main feature a beacon that always leads to the current objective, from the story flags.
State: **test 11 run once by the user; test 12 built**. This widens the parity rule on purpose: the beacon leads to places the player has not seen. It can be switched off.

## Objective beacon

1. `tools/make_goals.py` reads the story rules: which flag ends each part of an objective, which object sets it, where it stands; for item parts the places of the item. Result `private/maps/goals.txt` (game data, spoilers, never published).
2. `src/nav/objective.*` picks the parts still open and plans across areas that touch and through locked doors: goal, passage to the next area, item for a locked door, or the locked door itself.
3. `src/auto_nav.cpp` asks the game every 2 s for the objective shown, the flags, items held and locks of loaded doors. Planning runs on its own thread (up to 222 ms in the trial). A new objective or a set flag changes the goal by itself.

| Check | Result |
|---|---|
| parts of the 30 objectives with a place | 47 of 47 |
| `objective_trial`: all objectives of each character in a row, locked doors included (2026-12-19, after the check below) | see the last part of this page |
| `replay_trial`: the real walk of test 9 | leads to the first objective and says "Arrived" |

Known limits: joins between areas that nobody found yet give "no way on foot known"; doors without a flag count as open until they are loaded; the three `sm73_115/116/156` items have many listed places, the nearest is taken, which can be an empty holder; names of needed items are not said; objectives of the extra modes are left out.

## Options page

`src/option_page.cpp` adds an entry to the game's own list (`OptionBehavior.MainCommandList`) after `initCommand`. It borrows the audio page: while the cursor is on our entry, `AudioCommandList` points to our rows. Rows are copies of the game's own rows with other ids. Values use numbers the game leaves free (`PC_3` to `PC_5`); reading and writing them is answered by the mod, so nothing goes into the game's save. They are kept in `re2_access/settings.ini`.
Rows: Objective Beacon (on/off), Beacon Volume, Arrival Volume (0 to 10, heard when changed).
To be proved in the game: whether the hooked methods are really called (the compiler may have built them into others), whether our words are drawn, whether ten entries scroll. If a hook for the values is missing, the page is not added.

Next: control bindings as rows on this page, once the controls are settled.

## Test 11, 2026-12-19, and the fixes in test 12

Worked in the game: the first objective, "Objective, 12 metres, ahead", beacon, "Arrived" in the same 10 ms as the game's own trigger; the next objective was taken up 2 s later. The user: "looks good", but guidance stopped inside the building.

- **Silent at the second objective.** The thing lies on a shelf; the nearest floor was a strip behind it that hangs together with nothing (39 cells against 450). `WalkMap::beside` now takes the nearest place on a much larger part of the floor. Three places changed in all maps; the replay now finds 37 m. The trial reaches 31 places for each character (30 before).
- **Nothing was said about it.** When no way is known it now says so once, with distance and direction in a straight line.
- **No Accessibility entry.** All hooks were found and called, the pattern rows too, but the framework could not make a new list. Now the game's `GetRange` makes it, with two other ways behind it.

The list showed 8 entries from the pause menu (no Credits there), so ours should be 9 of 9 there.

## Test 15, 2026-12-19, and the fixes in test 16

- **On and off were the wrong way round.** The game's on/off row counts the place in its list, and "On" comes first. So "Off" switched the beacon on. This also explains test 14 (switched off, yet it went on); nothing wrote it back.
- **Test 33 log, 2026-12-20: "next area" towards a locked door.** The item part ended at the pick-up, so the hint lasted two seconds (the fix of test 33 worked as meant). The other part of the objective lies upstairs, and from below no way was open. Planning with locked doors allowed then chose a crossing between the two meshes that overlap below the station, half a metre from a locked door that only one of them knows; the lock lay beyond the crossing, so the answer was a plain "Objective, next area", and the player stood at the locked door. Fixes for test 34: a crossing between meshes beside a closed door is shut with it, and when the lock lies beyond a crossing the answer is "no way on foot known from here" with the straight line. Replayed offline from the play log's flags and items (`private`): both places now give no way; the walker trial is unchanged (silent 2, no way 0). Then looked up in the game's files: the way up for Leon is door 3_1_007, unlocked by SceFlag_3_1_024, which the switch puzzle of the power panel in the east basement sets (Transformer01A, gimmick at 23.5, -3.3, -9.0); behind the stairs the shutter at the fuse box (SceGimmickFlag_2_1_524, fuse 241 in the same room). Both are now tasks of the objective part, so the guide leads to the panel, the fuse and the fuse box in turn. Replayed from the play log: panel, then fuse, then fuse box, then on to the part upstairs with no locked door. Planning takes about 0.4 s every 2 s on its own thread while there is no way.
- **Test 32 log, 2026-12-20: led away while the objective said to look at the items.** One part of the objective waited on something in the items; another open part was 256 m away, so the guide started that way at once, straight after the hint. On it the player was stopped six times by a floor that had given way in an earlier scene, which the map still had. Fixes for test 33: a task without a place (items, a fight, a scene) now stops every place of the objective until it is done (`Story::open_targets`, checked in `story_test`); the broken floor is a barrier "Hole", shut once the cabinet before it was pushed (`tools/story/station.py`; the floor gives way in the scene that follows). Offline: no way through the hole any more; the walker trial plays the whole story for both characters as before (silent 2, no way 0). Not checked in play.
- **"Escape from the store" had no place.** It ends in the next area, where a scene puts the player. `make_goals.py` now takes what starts that scene in this area. Offline: with the key it leads to the locked door, then on to the place; without the key, to the key. All 47 parts have a place now; the trial reaches 32 places per character (31 before).

## Check of the whole story, 2026-12-19 (files only, not played)

Asked for by the user, with five agents. The first check that day only asked whether every place has a way. It walked through closed shutters and took places for goals that are none, so its "no way 0" proved too little. The second sweep found about 150 steps and barriers that were missing. Reports with spoilers: `private/sweep/`.

What came of it:

- **Tasks**: what has to be done before a part's own place counts, in order, each until a condition (flags, items carried). Only the first open task is led to. Tasks without a place (combine something in the inventory, wait, fight) say one line or nothing. Data: `tools/story/*.py`, format in `tools/story/__init__.py`.
- **Barriers and gates**: shutters, barricades, lifts without power, ladders that are not down yet and automatic doors are shut in the plan until their condition is met. `make_maps.py` checks that each really cuts the way between two test places.
- A door whose key is carried is led to first ("Locked door that can be opened"); items for doors may lie in another area.
- `S` places in doorways are left out, and locks with setting 0 count only if another object uses their flag (setting 0 = not locked is inferred).
- Beside the map the sound leads to the nearest floor (up to 15 m); on a passage without floor it stays at the far end.
- At lifts and scenes into another area the plan no longer drops the very lift one stands at (proved with a simulated walker: the beacon would have ended at the next entrance).

| Trial | Result |
|---|---|
| `objective_trial` (tasks and barriers respected) | Leon 113, Claire 106 places in order; no way 0, no place 0. Two notes: a door in the first area that opens by hand, and one puzzle room whose shutters the trial does not work |
| `walker_trial`: a walker that hears only the guide, whole story | both characters arrive everywhere; quiet only after "Arrived" at two scenes that the trial does not start |
| longest plan | 405 ms, on its own thread |

Most likely wrong in play: tasks whose order or end was inferred (marked in `tools/story`), where to stand at a few devices, the state of shutters at the start of one puzzle room, whether `hasSm..` flags stay on after an item is used. Shelves to push have no flag and are only mentioned in the words of the next task. Chases and fights: only the place to reach, no help with timing.

## Check of the whole story for gaps, 2026-12-21 (files, simulation and the user's saved state; not played)

Asked for by the user. Why the earlier trials missed gaps: `walker_trial` opened every locked door its walker stood before, and since the fix of test 33 it ticked off tasks unwalked while a part waited on the items (most of one objective, for both characters). Both are fixed; a goal behind a locked door is now reported. New private tools (`private/audit`): a random trial that does the open parts in any order and asks for the way from random places the player can get to, a check of the route against the collision, and a list of everything scenes add to or take from the floor.

Fixed for test 35:

| Gap | Now |
|---|---|
| Doors that open from one side only: the side was not known, so the way could lead to the shut side | Sides from the door objects (`H` lines in `goals.txt`). Such a door counts as openable when its opening side is reached first; the words say "by hand from this side" or "from the other side only" |
| Standing in the doorway of a locked door, both sides looked open | The way starts where the player stepped into the doorway |
| A key in another area for a door beyond a crossing gave "no way" (since test 34) | `Story::key_first` looks for the items in all areas and takes in chains of keys |
| Locks that work the other way round (locked while a flag is on) were ignored | Six doors found and gated; confirmed by two of them in the play logs |
| Parts of the mesh that the game itself switches off (`AIMapApplyer`): broken floor above the library, a wall, a cell block shutter | Barriers with the game's own flags |
| Plants in the laboratory that wither in a scene | Barrier |
| The terrace ladder breaks under Leon | Ladder shut and jump down open from then on |
| The way of objective 11 between the east stairs and the clock | Tasks: crank shutter, gear, water pipes, key, lever, handle, library shelves; for Claire the ones she needs |

Checked: every drop on the map belongs to a jump place of the game (one that did not was removed) and the ledges match the marks in the collision. The slits between mesh pieces that were looked at have walls between them or lead nowhere.

| Trial after the changes | Result |
|---|---|
| `walker_trial`, both characters | silent 2, no way 0 (the two are scenes the trial does not start), one goal behind a locked door in the first area, which the user has played |
| random trial, 14 runs per character | station: no dead end from any place. Later: only spots without a way for the player (walled basins), and the plug puzzle, which the trial does not solve |
| the user's saved state of test 33 | an open way at each step up to the clock |
| planning time | at worst 1.6 s, only when something is locked; on its own thread |

Not proved: that the inferred ends of tasks hold in play, where to stand at the new devices, and that the ladder scene leaves the player on the terrace. Two shelves are only led to; the puzzle itself stays the player's.

### Second pass the same day (seven agents, reports in `private/sweep2/`)

- **"Has item" flags mean "carried now".** They go off when an item is used, combined or stored (program code and play logs). The tables had taken them for "picked up once", so the guide would have led back to empty places, worst in the clock tower. The mod now remembers itself what was picked up (`src/taken_items.*`, file `re2_access/taken.txt`, tied to the game's play clock so that loading an earlier save takes it back). `make_goals.py` gives such conditions ids of their own.
- **`walker_trial` had skipped parts**; see above. The random trial and the strict one now also play what scenes do (ladder, fall, car).
- **Review of the new code**: a barrier the player stood in was offered as "can be opened"; the place before a doorway was looked at too seldom; doors known to one of two overlapping maps were walked round through the other (now both know them); a door seen open beat a lock that closed later; hints were not said again after loading. Fixed. Planning keeps its fields: about a third of the time.
- **Sewers and companion part**: two hacks were missing, one finished task opened again; the plug puzzle was called done too early. **Laboratory**: the east bridge when the objective begins by the west reader. **Orphanage**: a key that can only be taken at one moment.
- A needed item that was picked up but is not carried: the mod says that it is missing and may be in an item box. It does not know whether it is.

