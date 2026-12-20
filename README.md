# Resident Evil 2 Access

A screen-reader mod I'm building for the 2019 Resident Evil 2 remake, so blind players can play it with speech, 3D sound and touch.

## Critical notice: read this first

**This is not a release, and it is not remotely close to one.**

**Do not buy the game expecting this mod to work.** There is nothing here to download and play. Until this page clearly says the mod is ready, please don't buy the game for it and end up with hurt feelings when things don't work.

This page is here for technically savvy people who want to see how I'm building the mod, and maybe share tips and improvements.

**Spoiler warning:** the code and documents give away parts of the game.

## What I'm going for

A lot of accessibility mods hold your hand: auto walk, auto aim, auto fire. I want to do better than that. This mod gives you the information, and you play the game.

## Using this code

**Want to build it yourself?** Go ahead, but that's on you. What you get won't represent the beta or the finished mod. The navigation maps and the sounds I test with aren't included: you [make the maps from your own copy of the game](docs/build-navigation.md), and a script makes plain stand-in sounds.

**Want to learn from it?** Be my guest. I think accessibility knowledge should be shared, not hoarded by one person. Gatekeeping it helps nobody.

If you use the code in your own project, the license is GPL version 3. In short: if you share something built on it, share your source code under the same license too.

## What's in the works

- Menus, subtitles, documents, inventory and puzzles, read by your screen reader.
- A 3D sound that leads you to your current objective, and a list of things you've found nearby.
- Free aiming by sound and touch, with my other project, [Haptic Vision](https://github.com/Lethal-Lawnmower/haptic-vision), on a PS5 controller.

So far, I'm the only one testing it, on Linux, and only in the early part of the game.

## Want to help?

If you have a tip, an improvement or a question about how something works, [open an issue](https://github.com/Lethal-Lawnmower/re2-access/issues). Please don't ask for a release date. I don't have one.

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
