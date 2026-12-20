#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Installs or removes the test plugin. Only adds files; never changes a game file.
  install_linux.py GAME_DIR [--uninstall]      GAME_DIR holds re2.exe"""
import argparse, hashlib, json, pathlib, shutil, sys

root = pathlib.Path(__file__).resolve().parent.parent
prism, ref = root / 'third_party/prism', root / 'third_party/reframework'
files = {
    'dinput8.dll': ref / 'bin/dinput8.dll',
    'reframework/plugins/re2_access.dll': root / 'build/re2_access.dll',
    're2_access/prism.dll': prism / 'bin/prism.dll',
    're2_access/prism_orca_bridge.dll': prism / 'bin/prism_orca_bridge.dll',
    're2_access/wine/prism_orca_bridge.dll.so': prism / 'wine/prism_orca_bridge.dll.so',
    're2_access/re2-access-proton.sh': root / 'tools/re2-access-proton.sh',
    're2_access/licenses/Prism-LICENSE.txt': prism / 'LICENSE',
    're2_access/licenses/Prism-NOTICE.txt': prism / 'NOTICE',
    're2_access/licenses/REFramework-LICENSE.txt': ref / 'LICENSE',
    're2_access/pad_volume.py': root / 'tools/pad_volume.py',
    're2_access/pad_motion.py': root / 'tools/pad_motion.py',
    're2_access/haptic_vision.dll': root / 'third_party/haptic-vision/bin/haptic_vision.dll',
    're2_access/licenses/HapticVision-LICENSE.txt': root / 'third_party/haptic-vision/LICENSE',
    're2_access/licenses/HapticVision-MinGW.txt': root / 'third_party/haptic-vision/licenses/COPYING.MinGW-w64-runtime.txt',
    're2_access/phonon.dll': root / 'third_party/steamaudio/bin/phonon.dll',
    're2_access/licenses/SteamAudio-LICENSE.md': root / 'third_party/steamaudio/LICENSE.md',
    're2_access/licenses/SteamAudio-THIRDPARTY.md': root / 'third_party/steamaudio/THIRDPARTY.md',
    're2_access/licenses/Sounds-NOTICE.txt': root / 'third_party/krypt-sounds/NOTICE.txt',
    're2_access/licenses/Sounds-NOTICE-2.txt': root / 'third_party/time-stranger-sounds/NOTICE.txt',
}
# The sounds the mod is tested with are not in the repository. tools/make_sounds.py makes plain ones for those that are missing.
files |= {f're2_access/sounds/{p.name}': p for p in sorted((root / 'third_party/krypt-sounds').glob('*.wav'))}
for name in ('way', 'arrived', 'item', 'key-object', 'ladder', 'enemy', 'enemy_digimon'):
    test_sound = root / f'third_party/time-stranger-sounds/{name}.wav'
    if test_sound.exists(): files[f're2_access/sounds/{name}.wav'] = test_sound
    else: files.setdefault(f're2_access/sounds/{name}.wav', root / f'build/sounds/{name}.wav')
# Made from the player's own game files by tools/make_maps.py and tools/make_goals.py; never part of a release.
maps = root / 'private/maps'
files |= {f're2_access/maps/{p.name}': p for p in (sorted(maps.iterdir()) if maps.exists() else [])}


def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()


parser = argparse.ArgumentParser()
parser.add_argument('game', type=pathlib.Path)
parser.add_argument('--uninstall', action='store_true')
options = parser.parse_args()
game = options.game
manifest = game / 're2_access/installed.json'
old = json.loads(manifest.read_text()) if manifest.exists() else {}

if options.uninstall:
    if not old: sys.exit('Not installed here.')
    for name, sha in old.items():
        path = game / name
        if path.exists() and digest(path) == sha: path.unlink()
        elif path.exists(): print('kept, changed since install:', name)
    manifest.unlink()
    (game / 're2_access/pad_motion.bin').unlink(missing_ok=True)  # made by pad_motion.py
    sys.exit(print('Removed. Logs and REFramework settings stay. Clear the Steam launch option too.'))

if not (game / 're2.exe').exists(): sys.exit('re2.exe is not in that folder.')
if not maps.exists(): print('No maps: everything but the guidance will work. See docs/build-navigation.md')
for name, source in files.items():
    if not source.exists(): sys.exit(f'Missing: {source}')
    target = game / name
    if target.exists() and old.get(name) != digest(target): sys.exit(f'{name} exists and is not ours; stopping.')
for name, source in files.items():
    (game / name).parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, game / name)
manifest.write_text(json.dumps({name: digest(game / name) for name in files}, indent=1))
print('Installed', len(files), 'files.')
