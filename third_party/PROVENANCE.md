# Third-party provenance

| Part | Version | Licence | Source |
|---|---|---|---|
| REFramework `dinput8.dll` and API headers | nightly-01476, 726412df44fc; DLL SHA-256 a6b11a86c1aa6552... | MIT | github.com/praydog/REFramework-nightly; headers from a clone of the main repository on 2026-12-19; unmodified |
| Prism `prism.dll`, headers | v0.18.4, SHA-256 723e649b43988ccf... | MPL-2.0 and bundled | copied from MK11 Access, see its provenance file |
| `prism_orca_bridge.dll` and `.dll.so` | the same | MPL-2.0 | the same |
| Steam Audio `phonon.dll`, headers | 4.8.1, SHA-256 of the DLL ca3dbc01dbc24492... | Apache-2.0; parts in it: `steamaudio/THIRDPARTY.md`, among them Intel IPP (Intel Simplified Software License) | copied from MK11 Access on 2026-12-19, unmodified |
| Krypt sounds, 7 `.wav` files, and `enemy.wav` from the same mod | 2026-12-19 | Amethyst's permission is for MK11 Access only; not under the GPL | copied from MK11 Access, see `krypt-sounds/NOTICE.txt`. **Not to be released here without Amethyst's permission for this mod** |
| Time Stranger sounds, `time-stranger-sounds/*.wav` | mod version 1.1, fetched 2026-12-19 | by Amethyst; as test sounds only, reported by the user 2026-12-19, Amethyst reviews the work first; not under the GPL | the Accessibility Mod Manager's package, see `time-stranger-sounds/NOTICE.txt`. **Not to be released before Amethyst confirms**; `item.wav`, `ladder.wav` and `enemy_digimon.wav` are used and installed from test 19 on, the others are not |
| Haptic Vision `haptic_vision.dll`, header | 0.3.0, source 926c252, DLL SHA-256 9439c1f0da07b1fb... | GPL-3.0-only, by the user; MinGW-w64 runtime inside (`haptic-vision/licenses/`) | copied from the user's project on 2026-12-19, unmodified |
| `src/sound/` | 2026-12-19 | GPL-3.0-only | changed copies from MK11 Access, same author |

The project is GPL-3.0-only; [LICENSE-EXCEPTION.md](../LICENSE-EXCEPTION.md) covers Steam Audio (Intel IPP inside) and the game.

Ready-built files are ignored by git, except `haptic_vision.dll`. Its source: github.com/Lethal-Lawnmower/haptic-vision at commit 926c252023388d256ad1f33b8ed50bd42beaf086, folder `native/`.

## Study aid, not distributed: RE_RSZ

github.com/alphazolam/RE_RSZ, commit 871a1d5c4c7b81c60c966d73ee63f4c4413ab56e, MIT (copyright 2021 alphazolam), fetched 2026-12-19. `rszre2rt.json` is read by `tools/re_files.py`; `RE_RSZ.bt` was read for the file formats, the readers were written anew. Copy with licence in `private/reference/re-rsz/`. If a release ever ships the layout, add its licence text.

## Study aid, not distributed: RE-Engine-Lib

github.com/kagenocookie/RE-Engine-Lib, commit b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9, MIT, read 2026-12-19 for the formats of `.aimap` and `.mcol`. `tools/walk_files.py` was written anew, no code copied. Licence text kept in `private/reference/re-engine-lib/`. `tools/collision.py` and `tools/nav_map.py` use numpy (BSD), not distributed.
