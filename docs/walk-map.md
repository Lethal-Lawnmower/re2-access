# The walkable map

2026-12-19, asked for by the user: decode everything needed to start the pathfinder.
State: **decoded for the whole main game, checked against one short real walk in the first area**. Study tools only; nothing of it is in the mod yet.

    python3 tools/unpack.py GAME private/RE2_RT_STM_Release.list private/unpacked .aimap.41 .aimapattr.42 .mcol.13020 .rcol.20 .cfil.7
    python3 tools/nav_map.py private/unpacked private/reference/re-rsz/rszre2rt.json private/story/rules.json private/navi --log PLAYLOG
    python3 tools/collision.py private/unpacked private/reference/re-rsz/rszre2rt.json gasstation2 --log PLAYLOG
    python3 tests/nav_map_test.py

The collision tools need numpy. `private/navi/<area>.json` holds game data and spoilers: never publish. A released mod must make the map on the player's PC.
Nothing was encrypted. File formats: kagenocookie/RE-Engine-Lib (MIT), see `third_party/PROVENANCE.md`.

## What the game has

| File | What | Read |
|---|---|---|
| `.aimap.41` | navigation meshes of the enemies: triangles, links, marks | 22 of 22, every layer ends exactly where the next part starts |
| `.mcol.13020` | walls and floors, 1,297,419 triangles | 2,015 of 2,015 |
| `userdata/mapdata/loadlevel` | which scenes are loaded for which mode | read |
| `userdata/mapdata/connection` | which room leads to which, partly with the place | readable, not used yet |
| `.rcol.20`, `.cfil.7` | hit shapes, filters | unpacked, not decoded, not needed for the way |

- Marks on cells: `Door`, `Ladder_Upper/Lower`, `Edge_Upper/Lower` (drops), `SewerSideway`. Ladders and drops are linked across the gap. **All links go both ways, drops too**: whether the player can climb back up must be found out otherwise.
- `_licker` (walls and ceilings) and `_around` (waypoints of the pursuer, dogs) are for single enemies, not for the player.
- **The same rooms for all four main runs** (Leon and Claire, first and second): level 100. 210, 220, 230 and 400 to 430 are the extra modes. Differences are in folders `gimmick_leon`, `gimmick_claire` and in flags. This answers the open question in [story-rules.md](story-rules.md).
- Collision of bodies: filter files under `Collision/Terrain/`. The rest is for shots, camera, sound.
- The room of a cell comes from the floor under it. The game's own table (`mapstructure`) was made for an older mesh; its cell numbers do not fit. Do not use it.

Format 2 since 2026-12-19: a link can name a gate, a door without a lock that only a condition opens.

## The result

| Area | Cells | Rooms | Connected pieces | Doors with locks | of them with door cells |
|---|---|---|---|---|---|
| gasstation2 | 588 | 1 | 5 | 3 | 3 |
| rpd | 3,594 | 53 | 1 | 56 | 53 |
| rpd_b1 | 2,715 | 18 | 12 | 14 | 14 |
| wastewater | 2,792 | 25 | 7 | 17 | 16 |
| orphanapproach | 2,197 | 6 | 12 | 4 | 4 |
| orphanasylum | 704 | 14 | 6 | 8 | 7 |
| crocodiliaarea | 941 | 5 | 7 | 2 | 2 |
| laboratory | 4,110 | 23 | 23 | 10 | 10 |
| laboratoryundermost | 1,232 | 9 | 88 | 10 | 10 |
| opening3 (added 2026-12-19) | 1,262 | 1 | 338 cells in the largest | 0 | 0 |

525 items have a place in these areas; 512 lie in a cell or within reach (1.6 m). 167 of 18,873 cells have no room (laboratory 158).

## Checked against the play of test 9 (first area only)

| Check | Result |
|---|---|
| player on the mesh | 2,876 of 2,899 places; the others at most 5 cm beside it |
| the mesh ends where the body's middle can go | yes: pressed against a door the player stood on its edge. No extra distance to walls needed |
| floor under the mesh | 11 cm lower in this area; 1 to 18 cm elsewhere |
| walls of the files against walls measured in the game, 95 cm high | 3,312 of 3,724 directions with a wall in both within 5 cm |
| the rest | 353 nearer in the files: almost all switchable barriers and one cart that stands elsewhere later; 59 farther; 49 only in the game, 8 only in the files |
| ways found between places of the walk | in five parts 15.1, 23.5, 19.7, 4.2 and 0 m; walked 24.7, 23.2, 21.0, 8.7 and 1.4 m |

The ways run over the middles of cells, so they are a little long. The pathfinder pulls them straight: [pathfinder.md](pathfinder.md).

## Open

- Pieces without a link: the lifts, scenes and seams the story needs are joined since 2026-12-19 ([auto-nav.md](auto-nav.md)); the pieces count in the table is from before. The rest is unjudged; some are places only enemies use.
- Switchable barriers (`CollidersFixed`, `CollidersMoving`, `_after` carts): their state must be read live.
- Five locked doors without door cells near them, 13 items too far from a cell.
- Only the first area is proved by a walk.
- Where the mod gets the map from: (a) read the game's archives itself and store the map, or (b) ask the engine. `via.navigation.NavigationSurface.queryPathSync` exists, but knows enemies' ways and only loaded maps. Recommendation: (a), own search, because it must know locks, keys and flags.
