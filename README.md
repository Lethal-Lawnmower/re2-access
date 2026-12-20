# Resident Evil 2 Access

A screen-reader mod for the **Resident Evil 2** remake (2019, Steam), with 3D navigation and aiming by sound and touch.

**Early development, no release.** It is tested in the game by one player on Linux (Proton) and only for the early part of the story. Windows is untested. The documents contain **spoilers**.

## What it does

- Reads menus, options, subtitles, documents, inventory, puzzles and prompts through your screen reader, with [Prism](third_party/PROVENANCE.md).
- Leads to the current objective with a 3D sound that follows the story, and has a list of doors, items and other things seen nearby.
- Aiming by feel and sound on a DualSense with [Haptic Vision](https://github.com/Lethal-Lawnmower/haptic-vision): textures near and on an enemy, a hum for the height, gyro aiming.
- Settings are two pages in the game's own options.

It gives information and leaves the playing to the player: it does not walk, aim or shoot for you.

## How it works

The mod is a plugin for [REFramework](https://github.com/praydog/REFramework), which gives access to the game's own objects while it runs. It changes no game file.

- **Text** comes from the game's own screens, not from pictures: names, values, selected rows and descriptions ([speech](docs/speech.md)).
- **Ways** are planned on a map made from the navigation meshes and walls in the player's own copy of the game, with the state of doors, keys and story read live ([walkable map](docs/walk-map.md), [what opens what](docs/story-rules.md)).
- **3D sound** is Valve's Steam Audio. **Touch** is sound played on the DualSense's two fine motors.
- **Aiming** compares the direction of the camera with where enemies in view are, and tells the difference by sound and touch. Whether a shot would hit is the game's own hit test ([aiming](docs/haptics.md)).

## Known limits

- The maps for the navigation are game data and not included. You can [make them from your own copy of the game](docs/build-navigation.md).
- The sounds it is tested with are not included; `tools/make_sounds.py` makes plain ones instead.
- Haptics need a DualSense on a USB cable.

## Build and install (Linux, Proton)

Needs CMake, Ninja and MinGW-w64 for x86_64.

```sh
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="$PWD/tools/mingw-x86_64.cmake"
cmake --build build
tests/run_tests.sh      # needs g++ and python3 with numpy, not the game
```

Haptic Vision's library is included. Installing also needs the other ready-built files in [PROVENANCE.md](third_party/PROVENANCE.md), [the maps and the sounds](docs/build-navigation.md):

```sh
python3 tools/install_linux.py "GAME_DIR"              # folder with re2.exe; game closed
python3 tools/install_linux.py "GAME_DIR" --uninstall
```

Steam launch option: `sh "GAME_DIR/re2_access/re2-access-proton.sh" %command%`

## Folders

`src/` the plugin, `tests/` tests with invented data and trials with local data, `tools/` installer, helpers and scripts for studying your own copy of the game, `docs/` documents, `third_party/` headers, licences and origin of other parts.

## Documents

- [Current state](docs/current-state.md): what is done, checked, open. [Plan](docs/plan.md). [Before a release](docs/release.md)
- [What the game offers](docs/engine-findings.md), [speech](docs/speech.md), [puzzles and prompts](docs/puzzles.md)
- Navigation: [objective beacon and options page](docs/auto-nav.md), [list of places](docs/place-list.md), [pathfinder](docs/pathfinder.md), [make the navigation data](docs/build-navigation.md), [walkable map](docs/walk-map.md), [what opens what](docs/story-rules.md), [lessons from earlier projects](docs/navigation-lessons.md)
- [Enemies](docs/enemies.md), [touch, aiming and gyro](docs/haptics.md), [record of play](docs/play-log.md)

## Licence

[GNU General Public License, version 3 only](LICENSE), with a [permission to combine the mod with the game and with Steam Audio](LICENSE-EXCEPTION.md). Amethyst's sounds are not part of it and are not included. Third-party parts keep their own licences: [PROVENANCE.md](third_party/PROVENANCE.md).
This project is not connected to Capcom. It contains no game files.
