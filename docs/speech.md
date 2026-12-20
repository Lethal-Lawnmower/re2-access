# How the mod speaks

Taken from the user's other projects (Injustice 2 Access `current-state.md` 2026-12-13, MK11 Access, XV2 Access `speech-design.md`, the user's global rules).
Where they differ the newest wins: XV2 still queued the description after the row; since 2026-12-13 everything about a row is **one** speech call.

| Situation | Speech | Interrupts |
|---|---|---|
| New screen or question | title or question, then the chosen row | yes |
| Row chosen | heading, name, value, description, position last: "Camera Inversion, When Aiming, None, 2 of 8" | yes |
| Value changed, same row | the value only | yes |
| Other new text on an open screen | the text | no |
| Subtitles | each page when it comes up, never mixed with menus | no; new focus cuts them off |
| Nothing changed | nothing | - |

- A change must stand still for 80 ms, so that row, value and description, which the game draws in different screens and pictures, end up in the same line. A restless screen holds up the others for 300 ms at most.
- An interrupting line empties the queue: no stale rows.
- Total of a list: `ScrollList.ItemMax`. `ItemCount` is only the number of rows drawn (seen: row 7 "of 6"); options take the total from the game's own list.
- Button hints are not read on their own. The bottom line's description (`GUI_GeneralGuide/m_guide`) is.
- Buttons inside texts are said by name (`src/button_names.cpp`). Start-up pictures wait their turn (`src/startup_pictures.cpp`).
- Code: `src/announcer.cpp` (rules, tested without the game), `src/screen_reader.cpp` (what is on the screen), `src/speech.cpp` (Prism, own thread).
