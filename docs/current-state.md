# Current state

## 2026-12-19: step 1 prepared, not run in the game

User's decisions: full game, **not the R.P.D. Demo**. The user answered the proposal to install REFramework with that correction.

Found:
- REFramework: MIT; its README lists RE2 and Proton. The current builds are one DLL for all games and do **not** support the old non-ray-tracing branch of RE2. Use Steam's default branch.
- A short web and GitHub search found no screen-reader mod for this game.

Made:
- `src/probe.cpp`: read-only test plugin. Speaks a greeting, writes all `app.` and `via.` types to `types.txt`, logs camera and player once a second, says "Test: player found".
- `src/speech.*`, `src/log.*`: copied from MK11 Access. `tools/install_linux.py` and the launch script follow the same pattern.

Verified: the plugin builds; the installer adds, repeats, removes and refuses a foreign `dinput8.dll` in an invented folder.
Not verified: loading in the game, speech, every reading. The class name `app.ropeway.PlayerManager` is a guess until `types.txt` confirms it.

Installed on 2026-12-19 into the full game (Steam build 11636119, default branch) with `tools/install_linux.py`; nothing was overwritten. Not started yet.

## 2026-12-19: step 1, first start works

Build 11636119, Proton Experimental. `probe.log`: REFramework loaded the plugin, Prism took the Orca backend and the greeting was submitted; the user reports that it loaded.
79479 types read, 22644 written to `types.txt` (kept in `private/`). `app.ropeway.PlayerManager` exists. The camera read as 0,0,0 on the first screens, no player there.
REFramework logs "Failed to find function start" lines at start; no harm seen.
Useful classes: `app.ropeway.gui.*Behavior` (one per screen), `app.ropeway.gimmick.action.InteractManager`, `GimmickDoorManager`, `gamemastering.UIMapManager`, `environment.navigation.NavigationMapManager`, `via.navigation.*`, `via.physics.System`.

## 2026-12-19: step 2, general menu reader, built, not run in the game

`src/screen_reader.cpp` looks at every drawn GUI tree 20 times a second, takes visible texts and the chosen row of each list, and writes the raw tree to `re2_access/screens.txt` when it changes (game text: never publish).
`src/announcer.cpp` (tested by `tests/announcer_test.cpp`) makes one line: title or question, row and value, description, position.
Known gaps: sliders without text (brightness), grid positions, button hints (left out on purpose), texts faded out but still "visible", pictures. Screens are told apart by object name; the filter for button hints ("guide" in the name) is a guess.

## 2026-12-19: test 2 and the study of the game's files

The user went through language, data sharing and the first main menu. Dialogs, values and positions were spoken in English; row names came out as Japanese samples or "MAIN MENU", titles were missing. Slowest look at a screen: 0.17 ms.
Cause and everything found: [engine-findings.md](engine-findings.md).

Changed for test 3: texts are read by their message type, brightness sliders are spoken, `screens.txt` names the layout and how each text was read. Built, logic test passes, installed, not run in the game.

## 2026-12-19: test 3 worked; test 4 built

Log of test 3: first screens, main menu and options (the user: "Looks good though"). Every text came as static or dynamic, so the engine's `MessageType` can be read. Names, titles, dialogs and brightness were right. Slowest look 0.42 ms.
Faults found in the log and changed for test 4:
- value before name ("On, Subtitles"): the tree lists the topmost part first, now read the other way round;
- descriptions of the options were missing: they are in the bottom line, which was left out whole;
- rows under a heading without the heading ("When Aiming"); option sliders without a value (volume, field of view, sensitivity);
- positions "1 of 6" in a list of about 25, and none from row 7 on;
- the panel beside the graphics options read all its captions: now only the memory figure;
- a new screen without a list did not interrupt.
Order rules: [speech.md](speech.md). Logic tests pass; the option part is not run in the game. Slider values are said as the game stores them, whether that is the step shown is open.
Still without a value: the display area screen. Not visited yet: controls, key bindings, load, story start.

## 2026-12-19: test 4 worked; test 5 built

The user: "Looks pretty good". Log: every option row visited was name, value, description, position in one call; sliders had values (volume 0 to 10, field of view 5 of 10, sensitivity up to 80); graphics said "n of 30". Slowest look 0.36 ms.
Fault: leaving a page said only the description ("Adjust camera settings."), because the row behind it had stayed selected all the time. Now a row is said again when the list over it closes.
New in test 5, **not run in the game**: chosen inventory slot (name, number, equipped, "Empty"), item box, the three tabs (the mod's own words, they are pictures). Health text, item caption and slot commands should come through the general reader. Each is written to `screens.txt` with raw values.
Not visited yet: control settings and key bindings, graphics rows past 5, load, story start.

Test 5 was installed but not tried: the user asked for all remaining menus and the start-up screens in one go, from the game files.

## 2026-12-19: test 6 built: all menus and the start-up screens

Read from the 160 layouts, the classes and the pictures; **nothing of it has run in the game**. Logic tests pass (with sanitizers).

| Screen | What was missing | Now |
|---|---|---|
| Start-up pictures | pictures without text | `via.gui.SystemImageSlide` shows them; the texture's path tells which. Texts written down from the pictures in `startup_pictures.cpp` (English only). They wait their turn, so the health warning is not cut off by the next logo |
| Title | the name is a picture | "Resident Evil 2", button, copyright last |
| Buttons in texts | every `<ICON ...>` was dropped | named after the pad in use (PlayStation for a PlayStation pad, otherwise Xbox, the only pictures the PC game has). `re2_access/settings.ini`, `[speech] buttons=auto, xbox or playstation` |
| Other tags (item, place, colour) | dropped | the game's `MessageManager.replaceIconTag` and `replaceMessageTag` fill them in; every answer is in `probe.log` ("tag:") because the form is a guess |
| Key bindings | table with two columns | action, column, key, "press a key" while waiting; left and right say only column and key |
| Control layout | button and action apart | "X: action" pairs |
| Display area | value only drawn | percent |
| Load and save | column captions read as title | dropped; "saves n" |
| Records, accessories, costumes | ticks, locks, "new" drawn | "checked", "locked", "new" from the part's `PlayState` |
| Results, rewards | lists without a cursor were skipped | all rows read |
| Documents | a new page waited for the old one | interrupts |
| Any greyed-out row | not told | "unavailable" (`PlayState` DISABLE...) |
| Positions | short lists and long lists had none | short lists counted by visible rows; long ones use `ItemMax`, right in the graphics options, elsewhere unproved |

General reader is expected to be enough for: pause, difficulty, camera choice, privacy, bonus, concept art, figures, extra modes, game over, loading tips, tutorials, credits.
Not done: map, puzzles and devices, prompts in the world (own work, with navigation). Concept art and figures have no description in the game.

## 2026-12-19: test 6 worked up to the first fight; test 7 built

Log of test 6 (real game): all five start-up pictures recognised, story, scenario, difficulty and pause menus right, tags filled in by the game (`<ICON DECIDE>` is "R_D" or "KEY_SPACE"), objectives and tutorials spoken, 321 seconds of player positions (about 80 m). Slowest look 0.46 ms.
Faults and what test 7 does (logic tested, **not run in the game**):

| Fault | Cause | Now |
|---|---|---|
| Whole conversation in one line | the game sets one text with `<TIME start, end>` per page and `<PAGE>` between | `subtitles.cpp`: each page when it comes up; clock runs only while the line is drawn, `Text.PageIndex` can push it forward. The log has the game's page beside each line to compare |
| A line again after a pause | not drawn meanwhile | resumes when a menu lay over it |
| "new" on every row | `c_new` is DEFAULT everywhere | only for state NEW; the true sign is **not known** |
| Logos cut off | first dialog interrupted | nothing interrupts before the first real screen |
| Pause in a scene: only "PAUSE" | buttons stand in the bottom line | said for dialogs without rows |
| Ammunition silent | bare numbers | "Ammo, 10, 0 in reserve", then each new number; does not interrupt. That the second number is the reserve is taken from the class (`TextMagazine`) |
| Xbox button names with a DualSense | Steam Input shows an Xbox pad; the game says kind 0 | `pad_kind.cpp` asks the system: PlayStation names if only a PlayStation pad is plugged in, Xbox names otherwise or with two kinds. `settings.ini` overrides |
| Tutorials cut off speech | counted as titles | wait their turn |

User decision 2026-12-19: button names follow the controller; smaller text faults before navigation.
Still not seen in a log: inventory, control settings, key bindings, world prompts.

Next: short look at test 7, then navigation.

## 2026-12-19: notes from San Andreas and Haptic Vision brought in

User request: look into Haptic Vision, to be used here, and put the San Andreas notes and their lessons into this project.
Done: [navigation-lessons.md](navigation-lessons.md), [haptics.md](haptics.md), five unchanged notes in `private/reference/gta-san-andreas/`. No code changed; both other projects only read.
Not checked: whether the motors work while this game and Steam run. That is the first haptics test.

## 2026-12-19: test 8, the detailed play log

User: no separate run for test 7; haptics ideas turned down except perhaps a beacon; build the play log with walls, people, enemies and full body and hit data.
Built: [play-log.md](play-log.md). All names checked against `private/types.txt`; writer run under Wine; `tests/play_log_test.py` passed. Test 8 also holds the unproved text fixes of test 7.
**Not run in the game.** First things to check in its log: the 16 `hook` lines in `probe.log`, `tools/play_log.py` "Missing", the cost, hit place against scanned body part.

## 2026-12-19: test 9, event flags and story triggers

User: the pathfinder needs event flags and story triggers. Added to the play log: [play-log.md](play-log.md), "Story". Replaces test 8, which was never run.
Established: the flag list exists in the game's files with readable names (unpacked to `private/`); the classes that check and set flags are named in `private/types.txt`. Compiled, analyser tested with an invented log. **Not run in the game.** First check: "flags of the game found" and the 20 `hook` lines in `probe.log`.

## 2026-12-19: first real play log read, scenes and state machines decoded

Test 9 was played for 224 s. The play log works ([play-log.md](play-log.md)). The text fixes of test 7 seen in its log: title, start-up texts, tutorials with button names, ammunition, subtitles, objective.
Scene and state machine files decoded, rules of the whole game extracted and checked against that play: [story-rules.md](story-rules.md).
Test 10 (two log fixes) is built and installed, **not run**.

## 2026-12-19: walkable map decoded

On the user's order ("decode everything needed to start building the Pathfinder"). Navigation meshes, collision, loading tables: [walk-map.md](walk-map.md). Tools: `tools/walk_files.py`, `collision.py`, `nav_map.py`; test `tests/nav_map_test.py`. Test 10 is still not run.

Next: the pathfinder core in C++ without the game (cells, barriers, search, straightened way), tried on the maps in `private/navi` with invented progress and the real walk. Then live state of doors and barriers, then list and beacon. Before list and beacon the user decides: buttons, beacon sound, height in the beacon.

## 2026-12-19: pathfinder built and simulated, not in the game yet

The user approved building it and using the Krypt sounds of MK11 Access. Route, guide, order of doors and 3D sound pass their trials on the real maps: [pathfinder.md](pathfinder.md). The plugin compiles with them but does not call them. Installed is still test 10, not run by the user.
Next: the user's choice of buttons, then live doors and keys, the list, and a first test in the first area.

## 2026-12-19: test 11 built and installed: objective beacon and options page

See [auto-nav.md](auto-nav.md). Not run in the game. To look at in `probe.log` afterwards: lines "options:" and "auto nav:".
Still open: the user's answer about holding R1 for the list of places.

## 2026-12-19: test 11 partly worked; test 12 built

Beacon led to the first objective; silent after it; no options entry. Causes and fixes: [auto-nav.md](auto-nav.md). Test 12 has not been run in the game.

## 2026-12-19: test 13: list of places on R1

Test 12 was installed but not run. Test 13 holds its fixes and the [list of places](place-list.md). Check in `probe.log`: "list:", "seen:", "options:", "auto nav:".

## 2026-12-19: test 13 in the game, test 14 built

Logs: `private/probe-test13.log`, `private/playlogs/playlog-20261219-134837.txt`.

- **Worked**: second objective spoken; list on R1 opened, groups and entries moved and were spoken in one call; Accessibility entry present (9 of 9, by the idle list).
- **Beacon led to a locked door.** Two doors share one place in the station: a locked one, not drawn, and the real one. Both were read, so the true way counted as closed. Now only a drawn door can be locked. With that state the map gives 46.5 m through the door the user took in the run of 12:57 (offline).
- **Accessibility page showed the audio page's six names** with our help texts; the game fills the rows once at opening. Now `initListSub` is called after the exchange. Not proved.
- List: an invisible trigger was offered as "Object", now left out and logged; a locked door the user walked against stayed "Door", now walking against it counts.
- Later in the same session: guidance by stick click led to a door ("Arrived, Door, ahead"). With the list open no ammunition, weapon or reload state was logged (`IsWheel` is turning on the spot).
- Our settings are saved: `objective_beacon=0` was written, most likely by accident, as the row was called "Voice Volume" and its value was not spoken.
- Not tried: short press of R1. Test 14 was installed at 2026-12-19 after the game was closed (DLL compared, same), not run yet.
- End of the session: from the back room the list led to the locked door again ("Arrived, Door, ahead") and the player walked against it eight times. The objective's place was in the same room, but the beacon was off. No cue for enemies exists yet; seven shots were fired.

## 2026-12-19: test 14 in the game, test 15 built

Logs: `private/probe-test14.log`, `private/playlogs/playlog-20261219-135438.txt`.

- **Proved**: Accessibility page with three own rows and spoken values; beacon led 42 m by the right way to the second objective; the invisible triggers are left out.
- Switching the beacon off in the pause menu was spoken but did not last; what wrote it back is not known. Test 15 logs each write and ignores those while Circle is down or the main list has the cursor.
- Test 15 adds objectives in the list, the pickup button, the sign for things within reach and item sounds: [place-list.md](place-list.md). **Not installed**: the game was running.
- Next, to be agreed with the user: cues for enemies and aiming. The play log already has place, state and the body part under the aim.
- Added to test 15: the [enemy sound](enemies.md), approved by the user on 2026-12-19 together with the installation.

## 2026-12-19: test 15 in the game, test 16 built

Logs: `private/probe-test15.log` (session still open when copied), `private/playlogs/playlog-20261219-140825.txt`.

- **Proved**: five rows in the tab, "Key, Cross" spoken within reach, guidance up to the key, objective in the list. Five of six shots hit. The pickup button (R1 + Cross) was not pressed.
- The body the enemy sound came from was not dead for the game: 362 of 880 left, lying still.
- The key took three tries: on the pickup screen Circle leaves the thing; the mod had only read "Matilda, 4, 1 of 8". Test 16 says "Cross to take it, Circle to leave it".
- Fixed besides: on and off swapped, missing place of the third objective ([auto-nav.md](auto-nav.md)); dead enemies silent, living ones on the floor not ([enemies.md](enemies.md)); a door opened by an invisible trigger was "Object, Cross", now "Door, Cross"; "48 metres, place not known" contradicted itself.
- Test 16 installed on 2026-12-19 after the game was closed (DLL and goals compared, same); not run yet.

## 2026-12-19: test 16 stopped the game, test 17 built

Logs: `private/probe-test16.log`, `private/reframework-test16.txt`, `private/playlogs/playlog-20261219-141550.txt`.

- **Proved in test 16**: key taken at the first try ("Cross to take it, Circle to leave it"), third objective led to the locked door and on to its place, door opened with the key, scene reached. R1 + Cross not used.
- **The game stood still for good** when the next area appeared after a skipped scene. The framework caught a fault in the mod's own picture function at that moment; all threads of the game were waiting. Cause, from source and log, not reproduced: the play log refreshed its list of enemies every 50 ms but used it in every picture; six enemies were removed at once, so it asked one that no longer existed. The fault most likely left the lock of `game.cpp` closed, so everything waited for it.
- **Test 17**: list of enemies made anew in every picture; the enemy sound no longer asks remembered enemies (same weakness while aiming); no lock held while the framework looks something up; after a fault the log names the part, and the play log stays off.
- **New**: `watch.cpp` and `wait_words.cpp`, on a thread of their own: "Still loading, 20 percent" every 45 s (the start is the game's own "NOW LOADING"), "No picture from the game for 20 seconds. It may have crashed.", then every 45 s. Longest picture in normal play: 0.2 s. Waits that show only the game's loading icon are not announced; only the loading screen is.
- New row "Sound for Enemies on the Floor" ([enemies.md](enemies.md)).
- Tests: `wait_words_test` passed. **Not installed, not run in the game**: the stopped game was still open.
- **Changed afterwards, by the user's decision (2026-12-19)**: the words about a stopped game are off. Not in the options page; `[watch]` `freeze=1` in `re2_access/settings.ini` turns them on. "Still loading" stays.

## 2026-12-19: second sweep, test 17 built again

The user wanted one good test instead of installing test 17 at once, and approved five agents for the sweep.

- **Story**: ordered tasks, barriers and corrected goals for both characters: [auto-nav.md](auto-nav.md), last part.
- **Puzzles**: locks, panels, dials, picture pages, timers, device names and grab prompts are spoken: [puzzles.md](puzzles.md). Before, nearly all were silent. Written from class and field names; none has been seen in a log.
- **Code review**, all applied: guidance kept at lifts and scenes; a chosen place is dropped when its way is lost; "no way" is repeated after 15 m; "Blocked" at most every 8 s; a part of the mod with a fault rests and the others go on, spoken after the fourth fault; sound output and screen reader connection are opened again when lost; option page keeps its object alive.
- Tests passed: guide, walk_map, story (new), pick_list, wait_words, puzzle_words (new), announcer, nav_map, re_files. Trials: see auto-nav.md.
- Unbuilt on purpose: sides of one-sided doors in the plan; a cue for a refused item; one late panel and one machine are silent.
- **Installed 2026-12-19 15:43, approved by the user**, with the game closed; DLL, maps and goals compared, same. Played the same day, see below. Read the log for `puzzle raw`, `puzzle:`, `auto nav`, `FAULT`. Map format 2: old and new files do not mix.

## 2026-12-19: test 17 played, test 18 built

Log `private/probe-test17.log`, game still open when read. From the store to the second floor of the station, about 800 m on foot; every step of the objective was led to and arrived at; no fault. The symbol lock was recognised and spoke its wheels (first puzzle seen in play; whether the wording is good is not known yet). Pictures in a file were read.

**User: the beacon should play when one backs away from the objective by accident.** Cause: after "Arrived" the guide stayed quiet until 6 m away. In the log the player was more than 2 m away after most arrivals, at the statue up to 6.7 m. Now:

- From 2.5 m away from the goal (checked every 2 s) the beacon comes back, sound only. Back there: the arrival sound, words only when the way back was longer than 6 m. Log: `auto nav: strayed`.
- "No way on foot" needs two plans in a row: it was said once just as a scene began.
- Shelf, Laptop and Shutter have their word instead of "Object".

Tests and build: see the report of the day; not run in the game. Places chosen from the list keep the old behaviour: after arrival the objective's beacon returns.

**2026-12-19, sounds**: at the user's request the sounds of Amethyst's mod for Digimon Story: Time Stranger (1.1) are in `third_party/time-stranger-sounds/`, unmodified. User: the developer allows them as test sounds until he has seen the work the next day. Not wired up and not installed; which sound goes where is the user's choice. No release or upload with them before Amethyst confirms. Test 18: approved by the user, installed after the game was closed; DLL and maps compared, same. Not run yet.

## 2026-12-19: test 19 built, not installed

User: the Time Stranger item sound for items, the sound items had before for doors and map interactables, the Time Stranger ladder sound for ladders. See [place-list.md](place-list.md). The Accessibility tab gets a seventh row, "Door and Object Volume" (game id `PC_9`); no page with seven rows has been drawn yet, so check the log for `rows drawn again`. Builds without warnings; not run in the game. To find out: whether doors are too much in places with many, and whether the sound hides enemies.
Also in test 19, by the user's wish: the Time Stranger enemy sound while not aiming ([enemies.md](enemies.md)) and a group "Collectibles" in the list.
Test 19 is built; the user said no to installing it for now (brainstorming, 2026-12-19). Haptics: see [haptics.md](haptics.md), last part.

## 2026-12-19: test 20 installed, not run yet

Installed with the game closed, approved by the user; files compared, same. Test 19 plus the Haptic Vision page: [haptics.md](haptics.md), last part. It also has the enemy down thud and the getting up scrape. The launch script changes too (pad volume), so install with `tools/install_linux.py` only while the game is closed. First things to ask: is a beat felt when a row is changed, and while aiming.


### First look at the log of test 20, 2026-12-19 (game still open, nothing changed)

- Officer's Notebook: both drawings spoken, four visits, same words. Lion lock: turns and refusals spoken; three tries, wheels 2 and 3 on "bow and arrow" each time, so the refusals were right.
- **Faults found, not fixed**: gyro gets no reading in the game ("movement of the pad cannot be read"), though `touch_check` could outside it; cause found the same day: Steam hides the real DualSense from the game (`SDL_GAMECONTROLLER_IGNORE_DEVICES` holds 054c:0ce6) and gives it a virtual Xbox pad; `touch_check` ran outside Steam. The motors are a sound device and stay visible. So `wake_motors` cannot work in the game either. Way out, not built: a helper outside Proton reads `/dev/input` (motion sensors, readable) and hands the movement over. Choices of Heartbeat Target could not be made, the slider shows numbers. Down and getting up can alternate within 0.1 to 0.5 s for one shot enemy: needs a minimum time.
- Heartbeat reached "on the point" in the log. Not yet confirmed as felt by the user.

## 2026-12-19: test 21 installed, not run yet

The user asked for the game to be closed and this installed. DLL, maps, library and scripts compared, same.

- **Reading by line** (user: "each statue is one line", "line by line with the right analog stick", as in MK11 Access): `src/line_reader.*`, `read_by_line` in `src/screen_reader.cpp`. In documents and in help pages that wait for a button: right stick down and up for the next and previous line with its place ("2 of 4"), right stick click for all of it. The whole page is still read when it opens; a hint is said once per start. `tests/line_reader_test.cpp`. The game still gets these inputs; whether it uses them there is not known.
- Thud and getting up: a rise counts only 1.8 s after the fall, a new fall only after 0.8 s off the floor.
- Heartbeat Target still shows numbers; the log now says at which step making the choices fails.
- **Health button: R1 held, then Triangle** (user asked for one and suggested Create, which is the game's map). Says "Health, Fine / Caution / Danger / Poison" from `SurvivorCondition.DisplayVital`, no number, as the inventory shows none. Triangle alone stays the inventory. Not while aiming, in a scene or grabbed. Not tried in the game. By itself when the state changes ("Announce Health Changes", on; approved by the user 2026-12-19), also while grabbed or aiming; does not cut other speech off.
- **Weapon button: R1 held, then Square** (user: "Weapon durability for square?"). `Inventory.MainSlot` and `SubSlot`, `MainSlotSurplusBulletNumber`, `Slot.RemainingRatio`. Only knives wear down. The inventory said "Combat Knife, 1000" until now; it says "100 percent left". In the item box the number is still said. Not tried in the game.
- **Fault of test 20, fixed**: `pad_volume.py` waited for the process of the launch script, which becomes Steam's `reaper`, which waits for all its children, the helper too. Steam showed the game as running for ever. Now the helper ends when that process has no other child. Tried with the real `reaper` and `sleep` in place of the game: volume 0, 100, 0, everything ended.

## 2026-12-19: test 22 installed, not run yet

Test 21 plus Lock-on Hum, see [haptics.md](haptics.md). The heartbeat itself is accepted as "mostly good".
- **Fault found in the log of test 21, fixed in test 22, not tried in the game**: after the lion statue opened, guidance, list, health and weapon buttons stayed off. The solved lock's window reports `IsExecuting` for good, so `puzzles::in_use` stayed true. Now a solved window no longer counts, one that cannot be read stops counting after 1.5 s, and walking 1.2 m away from any lock window ends it too. Newest game save then: 15:54, so the medallion is not saved.
- Seen working in test 21: lion lock solved with the notebook, "Opened".
- **Options, test 22**: Heartbeat Target says Chest, Head or Legs. This game has no `List.GetRange`, so its own selector cannot get our words; the row stays a slider and the word is spoken in place of the number (`option_page::value_text`). The screen shows only the bar.
- **Fault of tests 20 and 21, fixed**: both pages shared the game's one idle list, so "Accessibility" held the rows of Haptic Vision. Now the list is filled for the page the cursor is on. Not tried in the game.

## 2026-12-19: test 23 installed, not run yet

User: "Do typewriters show up in the nav list?" They did not, nor did any device since the list exists: `find_objects` asked `Trigger.IsActive`, which is true only while the player touches it, and took the place of "X_control", which is 0, 0, 0. Now the place is that of "X_gimmick" (`GimmickBody`), and a device counts when `Trigger.checkValid(true)` says the game would show its sign there (log: "offers itself", "offers nothing"; meaning taken from its argument name, **not proved in the game**). Typewriters and item boxes always count and are noticed up to 25 m in view, other devices 9 m. The device sound, never heard until now for the same reason, will start. `tests/reach_trial.cpp`: ways to the typewriters and item boxes of the logs.

### Log of test 23, 2026-12-19, 26 minutes

Worked in the game: guidance went on after the lion statue; two statues solved with the notebook read by line; cutting tool, round handle and new areas reached; health changes spoken six times and more, down and getting up without bouncing; R1 + Triangle used; lists and devices ("Crank Handle Slot", "Fuse Box", "Safe").
Not used yet: R1 + Square. Gyro still without a reading.

## 2026-12-19: test 24 installed, not run yet

- **The goal jumped to and fro** between two places (3:40 to 6:34 and 24:39 to 24:45): the game stops drawing distant doors, and an undrawn door counted as unlocked. Now an undrawn door stays as locked as it is, unless a drawn one stands in its place.
- **Typewriters and item boxes were never noticed**: they stand behind things, and the ray to them ended there. Now the air a metre above them counts too, and being drawn does not matter for these two.
- **Metres in the list** went through locked doors (65, then 161 once on the way). Now as the guide leads, through a locked door only without another way.
- Seen, not changed: inventory full five times; 25 shots, 10 hits logged.

## 2026-12-19: test 24 run (under two minutes), test 25 installed and run

Test 24 worked for the list: "Typewriter, 3 metres" and the item box noticed. **The guidance led in a circle** through the door at the stairs of the main hall and back, as it had at the end of test 23.

- Cause: `get_IsLocked` gives a false "no" for every door in a part of the building that is asleep. In all playlogs real unlocking happened within 1 metre, the false readings 5 to 25 metres away. On one side of that door a farther door read as locked, on the other as open, so the way changed each time.
- Change (`look_at_doors`): "locked" always counts; "not locked" only within 2.5 metres or once the door was opened. Without a reading the story flag of the door decides. The log now has "locked now:" with the doors.
- This corrects the cause given for test 23 (doors not drawn): that was only part of it.
- Check with the real map, the items carried in that play, and the locked doors: before, the way turned over at that door; now one and the same goal from six places, and a way to it on foot. The guide, map and story tests pass. Not yet tried in the game.

Run of test 25 (7 minutes, read in part): the circle is gone. The goal stayed on one locked door, which was reached and opened, and guidance went on to the next places.

## 2026-12-19: test 26 installed, not run yet

The user asked for more frequent sounds: ladder without a gap (every 1.3 s instead of 3.5); beacon from 800 ms at 30 metres down to 110 ms at the goal, each metre quickening it by the same share (before 900 to 200, in even steps); enemies nearby every 0.5 to 1 s (before 0.6 to 1.5), while aiming 0.18 to 0.5 s off the point (before 0.22 to 0.6), on the point unchanged. Guide test passes. Not heard yet.

### Rest of the log of test 25 (21 minutes) and what was added to test 26

Reached: pipe, battery, detonator, barricade blown open, third statue opened, its medallion taken. Two deaths: at 6:54 and at 20:44, seconds after the medallion; the newest autosave is from 18:35, around the barricade.

- **No guidance after the third medallion.** The objective then has new words ("ChangeTitleList" in the game's list), and the mod knew objectives by their first words only. `story_rules.py` and `make_goals.py` now add the later words (`A` lines in goals.txt): 14 for the whole game, and each leads to its own objective. All other lines of goals.txt are unchanged.
- **Led to the barricade while its explosive counted down** ("1 metre, ahead", 8 seconds left). Now guidance is quiet until it has gone off. At the barricade it says "Barricade that can be opened" instead of "Locked door".
- Monitors in a room were read again after every window, about ten times ("Door Control Service"). Now again only when changed, or after two minutes.
- Health was said twice: the word on the screen is left out while the health callouts are on. After loading, a state other than Fine is said once.
- Not changed: invisible triggers as "Object, Cross".

Checked: DLL builds without warnings; story (with a new case), guide, map, announcer and wait tests pass; objective trial: no way missing for Leon (the run for Claire has the one known note). None of it tried in the game.

2026-12-19, the user on the lock-on hum: "gets in the way", not as fluid or elegant as hoped. Switched off in their settings file (game closed), and off by default in the next build. The option stays. The racing heartbeat alone marks the point again; a smoother replacement was not asked for.

## 2026-12-19: test 27 installed with test mode on, not run yet

The user wants to try as much of the mod as possible without the fights stopping them ("full ammo / max health"), and to come back to the real save later.

- **Backup of all saves** (19:11 state): `private/save-backups/2026-12-19-before-test-mode/`, compared equal. To restore: game closed, copy `remote/win64_save` back into Steam's folder 883710 of this account, then compare. Put away the saves of the test play first.
- `src/test_mode.*`, only by `test_mode=1` under `[testing]` in settings.ini; off for everyone else, and not in the options pages. The greeting says "Test mode on, health and ammo refill". Health refills two seconds after a hit, so hits, callouts and haptics can still be judged; the game's own `Invincible` is set meanwhile (its effect on grabs that kill is not known). The weapon in hand and a knife refill at a fifth of their capacity, by the game's `Slot.fill`. Each refill is in the log.
- Never tried in the game yet.

### Log of test 27 (8 minutes, test mode)

Test mode works: the handgun filled from 0 to 12 at once and seven times later, health from 376 and from 920 to 1200. No crash, no way missing. The objective went on after the third medallion; all three medallions are in, and the mod leads to "Way on to the next area". The new passage was not entered yet. Manual slot 1 was overwritten at 19:29 with test play; the real one is in both backups of `before-test-mode`. The test save is copied to `private/save-backups/2026-12-19-test-mode-play/`.

## 2026-12-19: test 28 built, not installed

The user wants the item box, perhaps the typewriter too, known sooner. In the hall the typewriter was noticed at 5:14 and the box, which held two medallions, only at 5:38. Now both are in the list as soon as they are within 30 metres on foot, without having to be in view; not through walls or locked doors (`notice_landmarks`). Pushable "RickerShelf" things are now "Shelf" instead of "Object".

Test 28 was not installed: the game stayed open, and test 29 (everything from 28 plus sticky sights and the body beat, see [haptics.md](haptics.md)) was built meanwhile. The waiting installer was stopped. Test 29 also holds the gyro helper (pad_motion.py). Installed 2026-12-19 with the user's yes, not run yet. Test mode stays on.

Test 29 played: gyro aiming works, heartbeat silent on an enemy with other bone names. Fixed in test 30 (installed 2026-12-19 with the user's yes, not run yet), see [haptics.md](haptics.md).

Test 30 also wakes the fine motors through the helper: ordinary rumble had switched them off, the second reason why nothing was felt.

Test 30 played: heartbeat works in the game. Test 31 (sticky sights 75 percent weaker, `sticky_strength` in settings.ini) was installed 2026-12-20 with the user's yes, not run yet. Test mode stays on.

Test 32 (free aim by feel, height hum in 3D or plain, heartbeat off but selectable) built and installed 2026-12-20 with the user's yes, not run yet, see the end of [haptics.md](haptics.md). Test mode stays on. Source of test 31: `private/src-test31`.

2026-12-20: the user asked for a **private** GitHub repository with source and documents, without sounds, prepared for a later release. What is kept out and what is open: [release.md](release.md).
The same day the user had it made public ("just open source it. A lot of people have questions"). Licence GPL-3.0-only. No build is released.

2026-12-20: story tables and a one-command build of the navigation data published at the user's wish, without game data: [build-navigation.md](build-navigation.md). Item names now come from the game's item table instead of a play log. Plain stand-in sounds: `tools/make_sounds.py`, not heard by the user. The installed mod is unchanged.

2026-12-20: README with the user's critical notice (no release, do not buy the game for it) published with their yes.

2026-12-20, test 33 (installed 2026-12-20 with the user's yes; test 32 log kept as private/probe-test32.log): the pathfinder no longer leads to another part while the objective waits on the items, and a floor that gives way in a scene is a barrier. Details in [auto-nav.md](auto-nav.md). Offline checks passed; not checked in play.

2026-12-20, test 34 (installed 2026-12-20 with the user's yes; test 33 log kept as private/probe-test33.log): no "next area" towards a door locked beyond a crossing; the power panel, fuse and fuse box below and beside the east stairs are tasks now; see [auto-nav.md](auto-nav.md). Offline checks passed; not checked in play.

2026-12-21, test 35 (installed 2026-12-21; the user asked for the last fixes and said they would test that evening; test 34 log, if any, kept as private/probe-test34.log): check of the whole story for gaps in the guide, asked for by the user. One-sided doors, inverted locks, keys in other areas, floors and ladders that scenes change, and the missing steps of objective 11. Details in [auto-nav.md](auto-nav.md). New maps and goals are in `private/maps` (those of test 34: `private/maps-test34`); DLL and maps belong together. Second pass the same day, asked for by the user, with seven agents: puzzles, writing on walls, story steps, review of the code; see [puzzles.md](puzzles.md) and [auto-nav.md](auto-nav.md). Offline checks passed; not checked in play. Next: install, play on from the saved state, read the log.

Last additions to test 35: the man in the orphanage is said to be turned towards or away from the player (that a body's own z axis is its front is assumed, log line `searcher:`); under the table; things that visibly move and have a flag; names for about forty devices that were "Object" or wrong (a lift's lever was "Lift"); devices let into a wall are noticed; a needed item that was picked up but is not carried is mentioned after 6 s.
