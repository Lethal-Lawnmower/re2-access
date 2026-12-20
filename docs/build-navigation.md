# Making the navigation data yourself

**Spoilers:** the story tables in `tools/story/` describe the whole game step by step.

The repository holds no maps, because they are made from the game's files and belong to its makers. It holds what is needed to make them from **your own installed copy**. Nothing in the game's folder is changed, and nothing made here may be published.

## What you need

- The full game on Steam in its default branch. Tested with build 11636119 only; another version may stop with a message.
- Python 3.14 or newer (the archives use zstd) with numpy, and about 350 MB of space.
- Two files from other projects, which are not included here:

| File | What it is | From |
|---|---|---|
| `rszre2rt.json` | how the game's classes are stored | [alphazolam/RE_RSZ](https://github.com/alphazolam/RE_RSZ), MIT licence; commit 871a1d5c |
| `RE2_RT_STM_Release.list` | names of the files in the archives | [Ekey/REE.PAK.Tool](https://github.com/Ekey/REE.PAK.Tool), folder `Projects`; it states no licence, so it is only linked |

```sh
mkdir -p private
curl -L -o private/rszre2rt.json https://raw.githubusercontent.com/alphazolam/RE_RSZ/871a1d5c4c7b81c60c966d73ee63f4c4413ab56e/rszre2rt.json
curl -L -o private/RE2_RT_STM_Release.list https://raw.githubusercontent.com/Ekey/REE.PAK.Tool/d22c15314e84eecd31480acfe692092c48043ac0/Projects/RE2_RT_STM_Release.list
```

## One command

```sh
python3 tools/build_navigation.py "GAME_DIR" --list private/RE2_RT_STM_Release.list --layout private/rszre2rt.json
```

It took under a minute on the computer it was written on. At the end it says "Finished: 10 maps and the objectives". They are in `private/maps`, where `tools/install_linux.py` looks for them; git ignores that folder.

| Step | Script | Result |
|---|---|---|
| 1 | `unpack.py` | the scenes, state machines, tables and meshes that are needed |
| 2 | `story_rules.py` | which flag, key or lever opens what ([story-rules.md](story-rules.md)) |
| 3 | `nav_map.py` | navigation meshes joined with rooms, doors and items ([walk-map.md](walk-map.md)) |
| 4 | `make_maps.py` | one `.map` for each area, with the barriers and missing links of `tools/story/` |
| 5 | `make_goals.py` | `goals.txt`: where each objective leads, with the tasks of `tools/story/` |

If a step fails, the end of its output is shown; all of it is in `private/build-*.txt` (spoilers).

## Sounds

The sounds the mod is tested with are by Amethyst and are not included. `python3 tools/make_sounds.py` makes plain ones of the mod's own in `build/sounds`, and the installer uses them where others are missing. You can replace any of them with a `.wav` of the same name.

## The story tables

`tools/story/` was written by hand: which steps lie between two objectives, what is shut until when, and links the meshes lack. The format is explained in [`tools/story/__init__.py`](../tools/story/__init__.py). Places and flag names are the game's; the rest is this project's work under its licence. Lines marked "inferred" are not proved in play. Corrections are welcome.

Checked on 2026-12-20: built in an empty folder with nothing but the game and the two files above, all 10 maps are equal to the ones used in the tests, and the objectives have the same lines.
