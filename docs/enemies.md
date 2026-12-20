# Enemy sound

Approved by the user on 2026-12-19: the tracking sound of FF7 Rebirth Accessibility, at least for the enemy aimed at. State: heard by the user in test 15, also from a body on the floor; changed in test 16, not run.

- Weapon down: from the nearest enemy, 0.5 s apart at 2 m, 1.5 s at 15 m.
- Since test 32 replaced while an enemy is near the sights, see the end of [haptics.md](haptics.md). Before: weapon raised: from the enemy nearest to the sights, 0.6 s to 0.22 s apart as they come nearer, 0.1 s on the body (the damage ray meets an enemy before a wall). Beacon and item sounds pause.
- From the first time an enemy was in view (40 degrees, no wall, 25 m) or within 4 m without a wall: it keeps its sound while no wall is between, and 4 s longer.
- Dead ones are silent at once. One that lies on the floor alive keeps its sound, unless "Sound for Enemies on the Floor" is off in the Accessibility tab (user, 2026-12-19; on by default). Off: silent until it crawls or gets up. While on, the sound tells whether a still body is dead.
- Head and body sound the same so far. RE2 has no lock-on; the mod does not turn the camera.
- Volume: "Enemy Volume" in the Accessibility tab. Code: `src/enemies.cpp`. Amethyst's permission is needed before a release.

**Test 19 (user, 2026-12-19):** while not aiming, the nearest enemy sounds with `enemy_digimon.wav` of the Time Stranger mod (at 0.4 of its level, which is far louder than the others), every 0.6 to 1.5 s by distance. While aiming, the old `enemy.wav`. Same conditions and volume row as before.
