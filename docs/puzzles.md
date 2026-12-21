# Puzzles, devices and prompts

For maintainers. Written 2026-12-19. No solutions and no codes are in this file, and none may be added.

State: the code builds without warnings and the wording is tested with invented data (`tests/puzzle_words_test.cpp`).
Nothing here has run in the game yet. All class, method and field names were compared with `private/types.txt`.

## Rules

- Speak what a sighted player sees, not more. The game's own fields for the right answer are not read. Two exceptions,
  both because they decide what is drawn: the lamps of the button box, and the wave to reach on the signal box (below).
- One speech call for each change: item, value, place. If only the value changed, only the value.
- A read that fails says nothing and writes one line `puzzle: ... cannot read ...` to `probe.log`.
- Signs are described as drawn. Digits behind the drawn signs of the greenhouse keys are never said.

## Where the code is

- `src/puzzle_words.*`: all words and tables, and `Teller`, which decides what is new. No game in it.
- `src/puzzles.*`: finds the puzzle in use and reads it. `in_use()` is true while it takes the buttons.
- `src/surroundings.cpp`: names and states of devices, and how their sign wants the button pressed.
- `src/screen_reader.cpp`: fight prompts, combining, "use on", pages that are only pictures.

`puzzles::on_frame` makes at most one scene search every 100 ms, and one every 50 ms while a puzzle is in use. Kinds that
are not loaded are searched every 3 seconds. A slow search stretches the pause to twenty times its own length. No object
of the game is kept from one picture to the next. Leaving the game, loading and death reset everything.

## Puzzles

All types start with `app.ropeway.`.

| Puzzle | Type | Read from | Spoken |
|---|---|---|---|
| Wheel locks | `gimmick.action.GimmickDialLockBehavior` | `_Input`, `_CharTypes`, `_CurCylinder`, state | sign, wheel n of m; opened, does not open |
| Safe dial | `gui.GimmickSafeBoxDialBehavior` | `get_NowNumber`, `get_DialState`, result | number; dial reset; result |
| Number keys | `gui.GimmickNumberLockGuiBehavior` | `_Cursor`, `_UserInput`, `canPushKey`, state | key, key missing, what is entered, result |
| Keys with signs | `gui.GimmickNumberLockHothouseGuiBehavior2` | `getCurButton`, `_NumInputed`, `_NumCur`, `get_Routine` | the drawn sign, row and column, how many entered, result |
| Power panel | `gimmick.action.GimmickCircuitPuzzle` | `_CursorPos`, `Panels`, `Goals`, `_GoalLightPow` | shape, open sides, lit colour, row and column, goal lights |
| Switchboard | `gimmick.action.GimmickElectricTransformer` | `_Cursor`, switches, `SwitchParam` | switch on or off, both gauges from 0 to 10 with the red zones drawn on them |
| Dispenser | `gimmick.action.GimmickMedicineMachine` | `_CurCursor`, points, levels, sizes, `_CorrectLevel` (a line on the glass) | button, three tubes from the left, the line |
| Picture blocks | `gimmick.action.GimmickWordBlock` | `_CurrentIndex`, `_HaveBlock`, `getBlockByIndex` | half shapes at both edges, place, holding |
| Bookshelves | `gimmick.action.GimmickMobileBookShelf` | `Shelves[].PositionNum`, `PlayerHoldID` | shelf held, all places |
| Button box | `gui.ItemPortableSafeBehavior` | `SelectedCursor`, `IsSelectedNumber` | button, pressed, lamps lit, result |
| Signal box | `gui.ItemCurvePuzzleBehavior` | `_CorrectIndex` (the tab), `_UnitA`, `_UnitB`, phases | tab, both dials, wave fits |
| Trophy | `gui.NewInventoryDetailBehavior` | mesh parts 1 and 2, `get_HitDetailCollision` | the signs on the plate below it |
| Timers | `gui.CountDownBehavior`, `gui.GimmickC4NumGuiBehavior` | seconds left | at the start, each minute, 30, 10, 5 seconds |
| Small screens | `gui.GimmickWristTagReaderGuiBehavior`, `gui.GimmickSprayingMachineGuiBehavior` | `get_State` | a change within 4 metres |
| EMF Visualizer | `gimmick.action.GimmickWiringNodeBase` | `_OldDisp`, `Type`, `calcCapacityRate` | nearest new node with direction, quarters of the ring, done |

Button box: lamp i belongs to one button, and the game lights it as soon as that button is down. To say *which* lamp is
lit, the list of the order has to be read. Only entries of buttons already pressed are used; the others are dropped at once,
neither spoken nor logged.

Arrays of plain values are read from memory (length at 0x1c, elements from 0x20), as the game's own code does, because the
framework has no call for them. The length is compared with the one the array gives; if they differ, nothing is read.

## Devices and prompts

- Name: `GimmickIconMessenger.GimmickDispKey` is the name of a text (`Mes_Sys_MapGimmick_...`), the one the map uses. Unused
  texts are dropped. Numbered ones are doors that name their key, and one names a person; both are left out on purpose.
- State: switch on or off, plug in a socket or empty, medallions in the statue, size of the gears on both axles.
- Sign on the screen: `gui.FloatIconBehavior.get_ButtonTypeValue` gives "hold <button>" or "cannot be used now".
  It is in `Reach::prompt`; empty means a plain press.
- Being grabbed: ui2005 (defence item: its own texts), ui2006 (struggle: a picture, so "Tap <button>"), ui2007 (finish).
  These skip the announcer, interrupt everything, and nothing cuts them off for 0.7 seconds.
- Documents: the page is known by the game's own name of its text (`via.gui.message.getName`). Pages without any text are
  described from a table in `puzzle_words.cpp`.

## Second pass, 2026-12-21: from the game's files and program, not yet in a run

Seven agents, reports with spoilers in `private/sweep2/`. Changed after it:

- Switchboard: the red zones are said; no words before a switch is chosen (they cut off the heading). Power panel: lit lines before the first
  branch were called dark; brightness instead of a colour that does not differ; lamps lit of how many. Number keys: every key had the wrong name.
  Signal box: "fits" was also said at a mirrored place. Picture blocks: top and front of a block, and the shapes painted on the box. Bookshelves:
  places, end of the rail, the gap above. Button box: the ring and its arrows. Spare key without a figure: a reader of its own.
- Plug sockets: the printed label (from the drawn child, never from the field with the right plug), the plug in it, the place on the wall, the shutter
  beside it. Full sockets are listed too.
- Circuit breakers: their label. Hatch in the greenhouse: the signs on its label. Readers: the level. Laboratory doors: their plates. Automatic doors are listed.
- EMF Visualizer: with or without power. Crane: name and place. Gas pipe in the tunnel: can be aimed at.
- `src/writing.*`: writing on walls and boards, from the textures. Hints are said when they come into view, room signs are in the list under "Signs".
- Pictures in documents 11, 12, 13, 55 and 57 were described wrongly or in part.

## Open; the first run has to settle it

| Question | Look for in the logs |
|---|---|
| How long is a device "occupied"? | `puzzle: <type>, <name>`, `puzzle raw: switchboard` |
| Is the drawn label found by its mesh? | `surroundings: ... shows ...`, `no label read at` |
| Is the allowance for the thing in front of a writing right? | `writing: n hidden, wall ... metres before it` |
| Dials A and B are left and right; lamp i of the button box | speech against a picture |
| A spot in the detail view means the underside of the trophy | `puzzle raw: trophy` |
| Does the play clock go back when a save is loaded? | `taken items: clock` |
| The struggle prompt is a repeated press | a fight |

## Still silent

- The second fight against G with the crane, and the panel of the cooling system.
- That an item was refused by a device, and slots that cannot be combined: no field was found that says so for certain.
- Claire in the orphanage: which way the light of the pursuer points, and whether the child is under the table.
- The lock and unlock buttons of the car key.
