# Before a public release

The repository is **private**. The user approved uploading the source and documents to a private repository on 2026-12-20, without the sounds. Making it public or publishing a build needs a new approval.

## Kept out of the repository

| What | Why |
|---|---|
| `private/`, maps, goals, play logs, screen texts, saves | game data or recordings of play |
| `tools/story/` | written by hand, but holds places and flag names from the game's files and the whole story's order. Without it `make_maps.py` and `make_goals.py` do not run. Whether it may be published is open |
| all `.wav` files | by Amethyst; the permission for this mod is not confirmed |
| ready-built libraries | fetched by whoever builds, see [PROVENANCE.md](../third_party/PROVENANCE.md) |

## Open

- [ ] Licence of the project: not chosen. The files carry `GPL-3.0-only` headers, some were copied from MK11 Access, and Haptic Vision is GPL-3.0-only, so GPL-3.0-only is what fits. The user decides. It then needs `LICENSE` and the same extra permission for the game and Steam Audio as MK11 Access.
- [ ] Sounds: Amethyst's permission, or other sounds. Without `way.wav` the guidance does not start.
- [ ] Maps and goals must be made on the player's PC from the installed game.
- [ ] Decide on `tools/story/`.
- [ ] Test mode off, a full playthrough with both characters, Windows with NVDA.
- [ ] Documents: [current-state.md](current-state.md) is a working diary with spoilers; write a player's guide without them.
- [ ] Read the proposed files and the whole history again before the repository becomes public.
