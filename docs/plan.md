# Plan

1. Prove access: REFramework under Proton, speech, player, camera, doors, items, a ray cast.
2. Menus, subtitles, pickups, inventory, health, ammunition, prompts.
3. Walkable map: the game's navigation mesh if it covers the player's ways, otherwise from collision shapes. Check against a real walk.
4. Doors and keys: live state (open, closed, unseen) and what opens what.
5. Navigation: list, walking distances, route, beacon, reasons for blocked ways. Simulate before asking the user to test.
   Detailed play log first; data needed and rules: [navigation-lessons.md](navigation-lessons.md). Touch cues with the user's Haptic Vision: [haptics.md](haptics.md).
6. Enemies and combat, Mr. X included. Needs its own design with the user.
7. Full playthrough with both characters, then release after the user's approval.

Decided: aiming by cues only, no assist that aims; licence GPL-3.0-only with an extra permission (2026-12-20).
The method comes from MK11 Access, `docs/krypt-navigation.md`.

## User's decisions, 2026-12-19

- Full menus and UI are mandatory: every screen, not only the ones needed to start.
- Navigation: as close as possible to what a sighted player gets. Speak or sound a thing only if the game shows it (in view, a prompt, the in-game map, the HUD). No "list everything" mode unless the user asks for it.
  Working reading, to be checked with the user in play: things seen once stay in the list, as a sighted player remembers them; behind walls or not yet seen is not announced; a way leads only through places seen or shown on the map.
- The user has never played the game. Do not reveal story, enemies, puzzle answers or item places in conversation or test instructions; ask before any spoiler a test needs.
- Build the pathfinder; the sounds of MK11's Krypt may be used for it. This covers local development. Their notice limits Amethyst's permission to MK11 Access: **before any release here, Amethyst's permission for this mod is needed**, or other sounds.
- Options: an "Accessibility" page with the sound volumes, later the controls. Main feature: a beacon to the current objective that follows the story in real time. For this beacon the rule "only through places seen" does not apply.
- Holding R1 opens the list of places.
