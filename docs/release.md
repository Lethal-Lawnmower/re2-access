# Before a release

The source was uploaded to a private repository on 2026-12-20 and made **public** the same day at the user's wish, so that people can see how the mod works. The sounds stay out. Publishing a build (a release) still needs the user's approval.

## Kept out of the repository

| What | Why |
|---|---|
| `private/`, maps, goals, play logs, screen texts, saves | game data or recordings of play |
| `tools/story/` | written by hand, but holds places and flag names from the game's files and the whole story's order. Without it `make_maps.py` and `make_goals.py` do not run. Whether it may be published is open |
| all `.wav` files | by Amethyst; the permission for this mod is not confirmed |
| ready-built libraries, except Haptic Vision (the user's own, added 2026-12-20 at the user's wish) | fetched by whoever builds, see [PROVENANCE.md](../third_party/PROVENANCE.md) |

## Open

- [x] Licence of the project: GPL-3.0-only with the same extra permission as MK11 Access (game, Steam Audio), chosen by the user on 2026-12-20.
- [ ] Haptic Vision is GPL-3.0-only without that extra permission. It is the user's own work, so the user can give it there too; to be decided before others get a build.
- [ ] Sounds: Amethyst's permission, or other sounds. Without `way.wav` the guidance does not start.
- [ ] Maps and goals must be made on the player's PC from the installed game.
- [ ] Decide on `tools/story/`.
- [ ] Test mode off, a full playthrough with both characters, Windows with NVDA.
- [ ] Documents: [current-state.md](current-state.md) is a working diary with spoilers; write a player's guide without them.
- [x] Files and history read again before the repository became public (2026-12-20): no game files, recordings, sounds, secrets or personal paths.
