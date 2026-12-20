#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Makes the navigation data of the mod from your own installed copy of the game, in one go.

    build_navigation.py GAME_DIR --list RE2_RT_STM_Release.list --layout rszre2rt.json [--work FOLDER]

GAME_DIR holds re2.exe. Where the two other files come from: docs/build-navigation.md. The game's files are only read.
WORK (default: private) gets about 350 MB; the finished maps are in WORK/maps, where install_linux.py looks for them.
Everything in it is made from the game: do not publish or share it. It also holds spoilers.
"""
import argparse
import os
import pathlib
import subprocess
import sys
import time

TOOLS = pathlib.Path(__file__).resolve().parent
ENDINGS = (".scn.20", ".pfb.17", ".user.2", ".fsmv2.40", ".motfsm2.42", ".uvar.2", ".aimap.41", ".aimapattr.42", ".mcol.13020", ".rcol.20", ".cfil.7")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=pathlib.Path)
    parser.add_argument("--list", type=pathlib.Path, required=True)
    parser.add_argument("--layout", type=pathlib.Path, required=True)
    parser.add_argument("--work", type=pathlib.Path, default=TOOLS.parent / "private")
    o = parser.parse_args()
    if sys.version_info < (3, 14): sys.exit("Needs Python 3.14 or newer: the game's archives are packed with zstd, which older ones cannot read.")
    try: import numpy  # noqa: F401
    except ImportError: sys.exit("Needs numpy: python3 -m pip install numpy")
    if not (o.game / "re2.exe").exists(): sys.exit(f"re2.exe is not in {o.game}")
    for file in (o.list, o.layout):
        if not file.is_file(): sys.exit(f"Missing: {file}. See docs/build-navigation.md")
    unpacked, rules, navi, maps = o.work / "unpacked", o.work / "story/rules.json", o.work / "navi", o.work / "maps"
    for folder in (unpacked, rules.parent, navi, maps): folder.mkdir(parents=True, exist_ok=True)
    steps = [
        ("Unpacking what is needed", "unpack.py", o.game, o.list, unpacked, *ENDINGS),
        ("Reading the story rules", "story_rules.py", unpacked, o.layout, rules),
        ("Joining the navigation meshes", "nav_map.py", unpacked, o.layout, rules, navi),
        ("Writing the maps", "make_maps.py", unpacked, o.layout, navi, maps),
        ("Writing the objectives", "make_goals.py", unpacked, rules, navi, maps),
    ]
    for number, (what, script, *arguments) in enumerate(steps, 1):
        print(f"Step {number} of {len(steps)}: {what}", flush=True)
        begin = time.monotonic()
        done = subprocess.run([sys.executable, str(TOOLS / script), *map(str, arguments)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=os.environ | {"PYTHONIOENCODING": "utf-8"})
        (o.work / f"build-{number}-{script[:-3]}.txt").write_text(done.stdout, encoding="utf-8")  # spoilers: not shown
        if done.returncode: sys.exit(f"{script} failed:\n" + "\n".join(done.stdout.splitlines()[-15:]))
        print(f"  done in {time.monotonic() - begin:.0f} s", flush=True)
    made = sorted(maps.glob("*.map"))
    if len(made) != 10 or not (maps / "goals.txt").exists(): sys.exit(f"Not complete: {len(made)} of 10 maps. The game's version may be another one than 11636119.")
    print(f"Finished: {len(made)} maps and the objectives are in {maps}")


main()
