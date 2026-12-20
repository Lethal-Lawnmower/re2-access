# List of places

Approved by the user on 2026-12-19: hold R1. State: list and guidance worked in the game (tests 13 and 14). Objectives and pickup button: **test 15, built, not run**.

| Button while R1 is held | Does |
|---|---|
| up, down | group: objectives, items, collectibles (documents and raccoon figures, test 19), doors, objects; empty ones are skipped |
| left, right | entry, nearest first |
| Cross | pickup button, asked for by the user on 2026-12-19: takes what is within reach, else leads to the nearest item seen |
| Triangle | health button, 2026-12-19: "Health, Fine", Caution, Danger or Poison; no number |
| Square | weapon button, asked for by the user on 2026-12-19: weapon in hand, loaded, reserve; then the sub-weapon, a knife with its gauge in steps of 5 percent |
| left stick click | leads there, or stops if that is where it leads |

- A short press (under 0.25 s) is handed to the game afterwards: change ammunition. While held, the game sees neither R1, the directional buttons nor the stick click; slow walking on R1 is hidden too. Not in menus, scenes and while aiming.
- One call: "Items. Name, 12 metres, ahead left, 2 of 5". Metres on foot.
- A chosen place goes before the objective; after arriving or stopping the objective beacon goes on.

Only what was seen (`src/surroundings.cpp`): loaded, drawn, at most 40 degrees off the middle of the picture, no wall between, within 25 m (things to use 9 m, as the game marks them only close by). It stays in the list until it is gone while the player is within 8 m, or another game is loaded. Item names are the game's own (`ItemManager`). A door is called locked only after it was touched. Other things get a plain word from their fixed name, else "Object".

Code: `src/nav/pick_list.*` (`tests/pick_list_test.cpp`), `src/pad_input.cpp` (hook after `InputUnit.update`, clears the game's action bits), `src/auto_nav.cpp`.
To be proved in the game: that the action bits are the only way the game reads these buttons; that a short press still changes ammunition; that names and sight are right. Windows and people are not in the list.

## Objectives, things within reach (test 15)

- Objectives: only the one the game shows now, in its own words, with "next area", "first an item for a locked door" or "place not known". Finished and later ones are not listed: they do not lead anywhere, or would tell the story. Choosing it starts or stops the beacon until the objective changes, also against the setting.
- Within reach: the game's own sign (`InteractManager._TrgWks_Activated`, trigger types key and use item). Spoken only: "Key, Cross". The chest sound is not used (user, 2026-12-19). In test 14 it stood from about 0.7 m, whatever the direction of the camera, for 9 s before the user pressed Cross; nothing had told them.
- Guidance to an item now ends 0.35 m before its standing place instead of 1 m. Replay of the real walk: arrival at -12.9 -14.4, where the sign was on; before -13.5 -14.4, out of reach.
- Sounds of things seen, chosen by the user on 2026-12-19 (test 19): **items** and collectibles within 8 m, `item.wav` from the Time Stranger mod, three nearest in turn, "Item Volume"; **doors and things to use** within 6 m, `key-object.wav` (Amethyst's "interact", the item sound before), two nearest in turn every 1.5 s, "Door and Object Volume", 4 of 10 at first; **ladders** within 8 m, `ladder.wav` from the Time Stranger mod, the nearest without a gap (every 1.3 s, test 26; before every 3.5 s), same volume row, at the end the player is at. Ladders come from `GimmickLadder` (`_PosLow`, `_PosHigh`, only while `checkUsable`) and are in the list as "Ladder up" and "Ladder down"; before, those built into the level were left out. All quiet while aiming. No chest sound (user).
- Unproved: that handing over the action ITEM (Cross) makes the game take the thing.
- Collectibles (user, 2026-12-19): documents (`InteractBehavior` with "File" in its name, also without a picture of its own) and unbroken `GimmickRaccoonFigure`. Only after being in view, within 12 m. Figures are broken, not taken. Unproved: whether a document that was read leaves the list.
