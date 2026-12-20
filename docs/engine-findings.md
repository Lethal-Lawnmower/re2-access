# What the game offers the mod

Study of 2026-12-19, Steam build 11636119. Sources: the type list the plugin writes (`private/types.txt`, 22644 types), files unpacked from the installed game,
and the log of the second test. "Seen" means seen in the running game; everything else is read from names and files and still has to be proved live.
This page names classes, not story. `private/` holds game data and spoilers.

## Tools

- `tools/unpack.py`: takes files out of the player's own `.pak` (version 4.0). Of 7068 wanted files 6955 were found, none encrypted.
  It needs a list of paths; `RE2_RT_STM_Release.list` of github.com/Ekey/REE.PAK.Tool was used. That project states no licence: its list stays in `private/`, no code of it was copied.
- `tools/gui_layout.py`: prints screen layouts (`.gui.430027`). All 160 were read, result in `private/layouts.txt`.
- Message files (`.msg.17`) were not decoded. Not needed: the game gives every text by its id, `via.gui.message.get(Guid)`.

## Texts

- `via.gui.Text` has a `MessageType`: **Static** shows the message behind `MessageId`, **Dynamic** shows `Message`. 237 static and 168 dynamic texts in the layouts.
- Cause of the fault in test 2 (seen): rows are filled through `MessageId`, while `Message` keeps the designers' Japanese sample. The reader took `Message`, so it said the sample and dropped every title.
- `MessageType` is not among the class's methods; it is read from the engine's property list. Whether that works is shown by the word in brackets in `screens.txt`.
- `ScrollList` gives index and count correctly (seen).

## Screens

61 lists in 160 layouts. Object names, layout numbers and classes `app.ropeway.gui.*Behavior` match one to one for nearly all.

| Screens | Plan |
|---|---|
| Dialogs, title, main menu, story, difficulty, language, options, pause, load and save, records, file list, objectives, results, bonus | General reader; check each |
| Brightness (5 classes) | `get_CurrentStep`; added |
| Option rows with sliders | value drawn by a part the layout file only links to; look at it live |
| Key bindings | `KeyBindBehavior`: row, column, waiting for a key |
| Inventory (`GuiSlot`, `GuiCaption`, `GuiTab`, `GuiVital`) | Slots have no names on them. `NewInventorySlotBehavior.SelectSlotNo` and `SelectMode`, then `survivor.Inventory.getSlot(i)`: `DisplayName`, `Number`, `MaxNumber`, `BulletName`, `IsFatSlot`. Caption screen has name, kind, description. Tabs have no text: `getTabMode` (Map, Item, File) |
| Item box, `GUI_ItemLocker` | `ItemList` and `Cursor`; the second layout has names |
| Health | `PlayerManager.get_CurrentHPRatio`, `inventory.Vital` (Fine, Caution, Danger) and five condition texts |
| Ammunition | `RemainingBulletBehavior` texts, `Inventory.MainSlot` |
| Files (documents) | `FileBehavior`: page, first and last page |
| Map | `MapBehavior` and `FloorMapBehavior`, see below |
| Prompts in the world | `FloatIconBehavior`: `ButtonType` and the object it belongs to |
| Puzzles, keypads, computers | own classes (`Gimmick...GuiBehavior`, `ItemPuzzleBehavior`), about 25 layouts; one by one, without giving the answer |
| Subtitles | `GUI_SubTitle`, general reader, never interrupting |

## World and navigation

- **Player and camera**: `PlayerManager.get_CurrentPosition`, `get_CurrentPlayer`; `camera.CameraSystem.MainCamera`.
- **Doors**: `gamemastering.UIMapManager.get_getDoorData` gives the state the player's own map knows: NOT_CHECKED, LOCKED, LOCKED_ITEM, UNLOCKED, UNLOCKED_ITEM, WIPED, BROKEN, ONEWAY, ONEWAY_REV,
  with a message id. `gui.DoorInfo` adds the rooms on both sides. This is exactly "what a sighted player knows", as the user wants.
- **Rooms and places on the map**: `gui.RoomInfo` / `BaseInfo.Mode` NoDisp, Opened, Entried; `MapInfo` and `GimmickInfo` with position and message; typewriters, item boxes, barricades, windows, all with state.
- **Interaction**: `gimmick.action.InteractManager._TrgWks_Activated` holds what can be used right now; `Trigger.get_DisplayName`, owner object, type (Area, Key, Sight, UseItem).
- **Items**: `gimmick.action.SetItem`: kind, number, position. Only to be told when seen.
- **Navigation mesh**: the files hold 22, of which the large ones cover whole areas. `NavigationMapManager.getMapHandle(location, purpose)`; purposes: general and some enemies.
  `via.navigation.NavigationSurface.queryPathSync(start, end, report)` finds a way. Open: does it cover all places the player can reach, does it know locked doors, can the mod ask without disturbing enemies?
  If not, read the `.aimap.41` files or build from collision (`.mcol`), as in the Krypt.
- **Rays** for "can it be seen": `via.physics.System`, or the game's `app.Collision.CollisionSystem`.
- **Enemies**: `EnemyManager.get_ActiveEnemyList`, `EnemyController.get_IsInSight`, `get_IsTargetFind`, `get_TargetFindState`. Needs a design with the user.
- **Objective**: `PurposeManager.get_CurrentPurposes`.
- **Buttons**: `InputSystem` knows the player's key assignment and has `Inhibit`, a mask to keep buttons from the game.
