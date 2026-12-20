# Touch cues with Haptic Vision

The user wants their project Haptic Vision (github.com/Lethal-Lawnmower/haptic-vision, GPL-3.0-only) in this mod (2026-12-19).
State: **heartbeat, gyro aiming and a settings page built for test 20 (last part of this page); not felt in this game yet.** Version read: 0.3.0, source 926c252.

**User, 2026-12-19, after reading the proposal below:** those ideas would not work, except perhaps a navigation beacon. They want Haptic Vision in the mod, but do not know how yet. So nothing is built; the list below is **superseded** except point 4.

## What it is

- It plays touch as sound on the two motors of a PS5 DualSense connected by **USB cable** (channels 3 and 4 of a 48 kHz, four-channel sound device). Not over Bluetooth, not on Xbox pads.
- A library for games: `haptic_vision.dll`, 64-bit, with a C interface (`hv_start`, `hv_effect`, `hv_live`, `hv_set`, `hv_end`, `hv_trigger_*`, `hv_stop`). 51 effects and 31 lasting ones that can be steered (side, strength, speed).
- It played on the user's DualSense under Wine. Not run on Windows itself, not used in a finished game yet.
- Without such a pad it does nothing, so the mod must stay complete without it. Touch supports speech and sound, it does not replace them.

## What has to be solved here

| Problem | Known | Plan |
|---|---|---|
| Ordinary rumble silences the motors, even at strength 0 | true for game and Steam Input | First test. The game has `via.hid.VibrationManager` and an option "Controller Vibration" (seen in tests 3 and 4). Try the option off before any hook |
| Steam Input hides the pad from the game | seen: the game gets a virtual Xbox pad | Bejeweled 3 worked with Steam open, but with an empty Steam Input setup. Try as it is first; turning Steam Input off changes the user's controls, so ask |
| Wine cannot raise the pad's own volume, it can rest at 0 | from the library's notes and San Andreas | `re2-access-proton.sh` runs on the Linux side: raise it at the start, put it back at the end. `amixer` is missing on the user's system; Haptic Vision's `alsa_volume.py` goes through libasound |
| The game may use DualSense motors or triggers itself | unknown | Look before using triggers; whoever writes last wins |
| Licence | GPL-3.0-only, the user's own code | Fits the GPL-3.0-only headers in `src/`. The licence of this whole project is still the user's decision. If bundled: provenance entry and the library's `licenses/` folder |

## What the user already decided elsewhere

- San Andreas, 2026-12-13: first "Beacon and ground feel, adjustable in the settings", then "can we have the haptic sonar turned off and just ground input for now?" So beacon pulses start **off** here too, unless the user says otherwise.
- Liked: walks on sand, gravel, wood and metal ("awesome"), the beacon finder ("perfect"), triggers ("awesome"), the spring and rattle textures ("great").
- The effects are starting points; the user feels each new one before the next is added.

## Earlier proposal (turned down except the beacon)

1. **Ground**: a step in alternate hands, texture from the floor. Take the moment from the game's own footstep if it can be read; San Andreas guessed it from the speed and it can drift. Floor kind: the game picks footstep sounds by material, where to read it is open.
2. **Wall and doorway**: light texture on the side of a near wall that stops at an opening. Never tried with a person.
3. **Prompt in reach**: one click when the game shows a button prompt.
4. **Beacon pulses**, off at first: the hand to turn to pulses (180 + 300 Hz, 18 ms), 2 + 10 x near^1.5 a second; in the right direction a low 85 Hz double beat in both hands every 0.45 s. Direction from the camera; the target was 10 degrees wide in San Andreas.
5. Health as a heartbeat, weapons and triggers: later, with the design for fights. They must not hide the game's own signals.

Every cue with its own switch and strength. Two or three at once at most. Things differ by rhythm and pitch, not only by strength.

## Faults found in San Andreas, not to repeat

- Never let an effect fall back to the headset: tie it to the pad. If the pad is in stereo mode, play nothing.
- After unplugging or a pause, drop old effects instead of playing them late.
- No memory work in the sound thread.
- Log pad found or lost, the reason for silence, and each change of ground.
- "Sent to the motors" is not "felt": only the user's hands count.

## Brainstorm reopened by the user, 2026-12-19

"Time for the haptic vision side of this." Brainstorming only, nothing approved to build. The sounds now in the mod (beacon, items, doors, ladders, enemies) already share one pair of ears, so touch should take work away from them.

New facts: the user's DualSense is connected by USB. **The game has DualSense code of its own**: `via.hid.DualSenseDevice`, `via.hid.HDVibrationSource`, singletons `hikako.WwiseVibrationManager` (seen live) and `AdaptiveTriggerManager`, next to ordinary rumble through `app.ropeway.VibrationManager` (motors, `IsOptionSettingVibrationOff`). Whether any of it is active with the user's setup (Steam Input shows the game an Xbox pad) is not known. So: first find out who drives the motors, then add ours.

Offered to the user, in this order:

1. Beacon in the hands: the side to turn to pulses, faster when nearer, quiet when facing the right way (Haptic Vision finder).
2. Aim click: crisp click when the sights land on an enemy, a softer one when they leave (the user's own idea 1). `enemies.cpp` already knows this moment (`on_target`).
3. Enemy closing in, on its side or behind (ideas 18, 21).
4. Grabbed: spring squeeze until free (idea 19, 46).
5. Dials and locks: one tick for each turn (idea 2), never a hint at the solution.
6. Health heartbeat (22), dry click when empty (23).

## The user's design: heartbeat for aiming (2026-12-19, planning, nothing built)

User: "a heartbeat sensor": cold while far off the target, warmer when nearer, "super fast heartbeat when you lock onto the point"; the point configurable: head, chest/heart, legs. Aiming with the gyro as an option. The game's own rumble: silence gameplay effects (triggers, gunshots), keep the rumble of cutscenes. Replaces "aim click" (2) and the health heartbeat (6) of the list above: two heartbeats would be confused.

Found by reading types only, not tried:

| Need | Found |
|---|---|
| Body parts | place of each part is already read for the play log; part under the sights too (`AIM` lines) |
| Heartbeat | Haptic Vision has a one-beat effect `heartbeat` (`hv_effect`), strength and side can be set for each beat |
| Gyro | `hv_read` gives the pad's movement; `CameraSystem.addAnglePlayerCamera(yaw, pitch)` could turn the view. Steam Input has a gyro setting of its own; not both at once |
| Rumble | all plain rumble seems to pass `VibrationManager.requestAdd` / `requestUpdate`, so it could be let through only while the game is in a scene (`IsEvent`). Adaptive triggers: `hikako.AdaptiveTriggerManager`, detailed vibration: `WwiseVibrationManager`, role unknown |

Proposal: rate = how near; side = left or right; pitch of the beat = up or down (idea 6). Only while aiming, only at an enemy that is in view. Order: prove that a beat can be felt in the running game beside Steam and the game's rumble; then heartbeat; then gyro.

## Built for test 20, 2026-12-19

User: "Yes", both questions as recommended (aiming sound and heartbeat together at first; hidden part: the nearest one that can be hit), and "have this all be configurable", on a settings page of its own named Haptic Vision.

| Row | Start | Does |
|---|---|---|
| Haptic Vision | on | everything below |
| Haptic Strength | 7 of 10 | `hv_master` |
| Aiming Heartbeat | on | `src/heartbeat.*`: 1.15 s between beats when cold (35 degrees), 0.4 s close by, 0.21 s on the point. Side = side to turn to, full after 8 degrees. 95 Hz level, an octave for 12 degrees up or down |
| Heartbeat Target | Chest | Chest, Head, Legs: joints `spine_2`, `head`, the nearer `*_leg_tibia` (knee). Hidden behind a wall: the next part |
| Lock-on Hum | off since 2026-12-19 | test 22, the user's wish of 2026-12-19: "humming, violent, whisping, reverberating, smooth", on top of the heartbeat when on the point. `src/hum.h`: 78 and 85 Hz tones that swell against each other 7 times a second, rushing air around 190 Hz swaying 3.5 times a second; in over 0.12 s, out over 0.22 s; holds through slips under 0.12 s; gives way to the thud. Rendered with `tests/hum_render.cpp`: level 0.22 to 0.49, peak 0.97 with the heart, no clipping. Not felt yet |
| Aiming Sound | on | off: aim by the heartbeat alone |
| Enemy Down Thud | on | user, 2026-12-19: "a thud that way you know that they're on the floor". Chest falls from above 0.95 m to below 0.5 m of an enemy that was in view in the last 1.5 s; 58 Hz and a second bump, on its side, weaker with distance. Dead or alive feels the same: a sighted player cannot be sure either. Log: `enemy: down` |
| Enemy Getting Up | on | approved by the user, 2026-12-19: 0.4 s of grains and three rising ticks when the chest of an enemy in view comes from below 0.5 m to above 0.75 m. Also for one that lay there from the start. Log: `enemy: getting up` |
| Game Rumble While Playing | off | hooks on `VibrationManager.request*` hold the game's rumble back while playing, only when the pad can be felt; scenes (`IsEvent`) pass |
| Gyro Aiming | off | `CameraSystem.addAnglePlayerCamera`, only while aiming. Unit and direction are measured with the first small turns, see "gyro:" in the log |
| Gyro Speed | 5 of 10 | 1.5 degrees for each degree of the pad |

Changing a row plays one beat. Without a pad it says "No DualSense controller found on a USB cable".

Code: `src/touch.*` (the library), `src/aim_touch.*`, `src/enemies.cpp` (`aim`), `src/option_page.cpp` (two pages; values use the game's unused numbers `TMP_0` to `TMP_7`, `_PC_DEL_0`, `_PC_DEL_1`, `_PC_DEL_3`).

**Checked**: `tests/heartbeat_test.cpp`; `tests/touch_check.cpp` under Proton Experimental with Steam open, in a prefix of its own: motors ready, movement read. Nothing was played.
**The pad's own volume was 0** (ALSA "PCM Playback Volume"), so nothing would have been felt. `tools/pad_volume.py`, started by the launch script, raises it while the game runs and puts it back; tried: 0, 100, 0.

**Not known until played**: whether the game or Steam sends rumble in another way; whether the motors come back after the rumble of a scene (`wake_motors` sends a trigger report without rumble bits for that); whether the three words of Heartbeat Target are drawn (else a slider 0 to 2); gyro; the game's own trigger effects, which are not touched. Log: `touch:`, `rumble:`, `heartbeat:`, `gyro:`, `options:`.

Not built: beacon in the hands and the other ideas of the list.

User on the heartbeat in the game, 2026-12-19: "Heart haptics seem mostly good."

## Why aiming is hard so far: measured in test 27 (2026-12-19)

The user is unsure about aiming: "as blind people, we haven't had a free aiming system". From the play log: 79 shots with the handgun, 22 hits. Target was Head, the game's Aim Assist on.

- Only 5 shots were fired while the heartbeat raced; 3 of them hit. Of the other 74, 17 hit: the heartbeat says "not yet" although a shot would hit the body.
- The sights were on the point 16 times, 11 of them for less than 0.15 seconds: shorter than anyone can react. The head is a window of 1 to 2 degrees to each side at that distance.
- The right stick is used in full flicks, which jump over so small a window.

So the main fault is the design, not the player. Ideas, none approved: a separate beat for "a shot would hit the body"; the sights slowing down on an enemy; turning to the nearest enemy when the weapon is raised.

### Test 29: sticky sights and a beat for the body (built 2026-12-19)

The user chose sticky sights as "a fair middle ground" and set the principle: no auto walk, auto aim, auto fire or auto play; better than hand-holding. **Turning to the enemy by itself is dropped.**

- **Sticky Sights**, on at first, in the Haptic Vision page in place of Lock-on Hum (which the user found in the way; the game has no more free option numbers). `pad_input::limit_look` caps how far the right stick counts in the game's own `InputUnit`; the mod never turns the camera. Measured speeds from the play logs, full push 112 degrees a second, 0.7 about 24, 0.5 about 15, 0.4 about 10 (the last three measured while not aiming). Cap: 1 from 10 degrees beside the enemy, 0.5 on its outline, 0.42 on the chosen part. A push smaller than the cap is left alone.
- **Heartbeat, three steps**: 1150 down to 560 ms while only warmer; steady 330 ms when a shot would hit the body (the same ray as the fast enemy sound); 210 ms racing on the chosen part.
- The log says how long the sights stayed on an enemy and how fast a far pushed stick turned then, so the cap can be checked. Not tried in the game: whether the camera reads the stick from where it is capped.
- Left for later: `touch::hum` has no caller any more. The game's `IsFocusHold` was never on at any of the 79 shots; what it means is not known.

### Test 29: gyro aiming gets its readings (built 2026-12-19, at the user's request; not tried in the game)

**Cause of the missing readings**: Steam hides the real DualSense from the game. **Way round it**: Linux offers the motion sensors as an ordinary input device ("DualSense Wireless Controller Motion Sensors", readable by the user, about 250 readings a second, noise below 0.2 degrees a second). `tools/pad_motion.py` reads it outside Proton, inside the helper that already sets the pad's volume, and writes two angles to `re2_access/pad_motion.bin`; `touch.cpp` maps that file and falls back to the library when there is no helper.

- Angles as in Haptic Vision (motion.py): turning around true vertical, front edge up and down with gravity. Changed: rest is learned from a whole second within narrow limits, so a slow, steady turn while aiming is not taken for drift; below 0.15 degrees a second counts as still.
- Gyro speed 6 (the user's setting) means 1.8 degrees of aim for each degree of the pad. The unit and direction of the game's camera call are still learned from the first small turns ("gyro:" in the log).
- Sticky sights do not slow the gyro. Switching Gyro Aiming on says so when the movement cannot be read. Steam's own gyro setting must be off, or both turn the view.
- The helper starts only through the launch script, and only while Haptic Vision is not switched off at the start of the game.

**Checked**: `tests/pad_motion_test.py` (invented turns, slow ones, a minute lying still); the real pad lying still; `tests/motion_check.cpp` under Proton Experimental in a prefix of its own saw the values change live; the helper ends with the process that starts the game. **Not checked**: a real hand turning the pad, and whether the camera follows `addAnglePlayerCamera`.

### Test 29 played: heartbeat silent, cause found (2026-12-19)

- **User**: no haptics felt, sticky sights "might be working".
- **Cause**: `enemies::aim` knew only the bones `head`, `spine_2` and the two `_leg_tibia`. The only enemy met in this run has the other set (`Head`, `Chest`, `L_Shin`, `R_Shin`), so there was no target and no beat. The collision files show both sets across the enemies; `bone_of` now tries both, then Neck, Stomach, COG. Earlier tests met enemies with the first set only.
- ~~Motors are fine~~ **wrong**: that measurement was the hands moving the pad, and the tone had gone to the headset (`pw-play` fell back to the default device). See the next section.
- Only an enemy with `spine_2`, or one that has stood tall, can now count as lying on the floor; low creatures would otherwise fall silent.
- **Gyro works in the game**: readings arrive, the camera follows 1 to 1 in radians, sideways reversed and corrected by the measuring. The user lowered the speed from 6 to 4 and changed the target to Chest.
- 17 shots, 14 hits (test 27: 79 and 22). One large enemy close by, so not a fair comparison.
- New log line at the end of each aiming: beats played, looks with and without a target.

### The fine motors were off: cause and fix (2026-12-19, test 30)

The user did not feel the test vibration and was right. Measured with the pad's own motion sensor, as strength at exactly the pitch played (sound sent to the device by its full name, links checked):

| State | Strength at 90 Hz |
|---|---|
| Tone playing, after an ordinary rumble report | none (3) |
| Same tone, after a report without rumble bits | 5985 |
| After a report with only flag 0x02 | none again |

So ordinary rumble, from the game or Steam, switches the sound-driven motors off until a report without the rumble bits arrives. `wake_motors` was meant for that, but inside Proton the library cannot reach the pad. Now the mod raises a number in `pad_motion.bin` before every beat, thud and scrape (at most ten times a second) and `pad_motion.py` sends the empty report. **Checked end to end**: motors blocked on purpose, a Windows program under Proton asked, strength 6109 at 90 Hz. **Not checked**: in the game, and whether Steam sends rumble so often that beats are cut short. How often this spoiled earlier tests is not known.

For later tests: look at the pitch, not at the spread, and name the sound device in full.

**Felt by the user** (2026-12-19): "I heard the haptics and felt them"; the pad had been put down during the pulses that were missed. Which of the test vibrations was felt is not known: the last test, which waits for the pad to be picked up, had not started when the user wrote, and was stopped. The heartbeat in the game (test 30) is still to be felt.

### Test 30 played; sticky sights 75 percent weaker (2026-12-19, test 31)

- **User**: sticky sights "good, however, too sticky ... reduce it by, honestly, 75%"; the strength may sit in the config for those who look for it.
- **Built in test 31**: `sticky_strength` in `settings.ini`, section `[navigation]`, 0 to 100 percent, 25 at first and written there on the first start; read when the game starts. 100 is as in test 30, 0 is none. Not in the options page. Reckoned in turning speed, not in stick travel, because the last bit of the stick makes most of the speed: on the body a full push is planned to reach about 88 degrees a second instead of 15 (free: 112). Only very far pushes are still slowed. Not tried in the game.
- **Test 30's log**: heartbeat works again in the game, 106 beats in one long aiming, a target in 625 of 625 looks. 39 shots, 33 hits, part of them in test mode against a large enemy.
- **Seen, not changed**: at the edge of the chosen part the signal flips between racing and steady up to several times a second. Leaving the point a little later than entering it would calm it.

## Idea for steered aiming haptics (2026-12-20, proposal, nothing built)

Asked the Haptic Vision session for advice at the user's request. Its answer, as yet theory for aiming:

- Already possible in 0.3.0: `hv_live` starts a lasting voice, `hv_set(v, setting, value, seconds)` glides it (0.05 to 0.1 s per step). Steering at frame rate in a game is untested.
- Wisp (`HV_AIR`) from about 20 degrees, narrower and higher as the aim closes in, **strength multiplied by turning speed**: it flares when sweeping past an enemy and is silent when holding still. Fine grit on the body, crisp ticks (12 to 20 a second) on the chosen part.
- The heartbeat stays and speaks while holding still; texture lowered to half for about 60 ms on each beat.
- Side: fully on the motor to turn toward beyond about 15 degrees, both near the target. Whether this can be felt is untested.
- Edge of the chosen part: leave a little outside the entry edge, hold at least 150 ms, glide about 80 ms.
- Under Proton the controller's volume must be high (pad_volume.py) and the fine motors awake (pad_motion.py).

Next step, if the user agrees: a demo on the controller outside the game, then test 32.

Update 2026-12-20: the Haptic Vision session built the demo itself (its idea 51 "wisp", `haptic_vision/ideas/freeaim.py`) and is running it for the user, so none is made here. Its starting numbers: reach 35 degrees, wisp full at 120 degrees a second, grit 450 taps a second at 150 to 300 Hz, ticks 16 a second at 240 Hz, glide 60 ms. It reports that the user wants no heartbeat for now and gyro for fine aiming; whether that also means the mod is to be confirmed by the user here. Nothing changed in the mod.

Demo results 2026-12-20, reported by the Haptic Vision session (stand-alone test on the real controller, not the game; 5 targets a try):

| Try | Body hits | Weak point hits | Misses | Average per target |
|---|---|---|---|---|
| 1: textures only | 5 | 0 | 22 | 25.3 s |
| 2: with edge clicks | 5 | 1 | 1 | 9.6 s |

Try 2 added a click on reaching the body (330 Hz snap, then 110 Hz), a soft unclick on leaving, a double tick on reaching the weak point (330 Hz, 4 ms fade, 50 ms apart), holding-still strength 0.5 instead of 0.35, ticks 320 Hz at 18 a second. User, as relayed: "a little hard to differentiate when you're actually on the body part" (try 1), "quite a bit better" (try 2). Only two tries, so practice may explain part of the gain. The one miss was 9 degrees too high: an up/down cue is missing. Start from try 2's numbers if test 32 is approved. Nothing changed in the mod yet.

The user, as relayed 2026-12-20: do not build free aim around still targets. Real enemies differ in size, come several at once and some move sporadically. Suggestions from the Haptic Vision session, all theory: hit test instead of fixed widths, reach scaled with apparent size, wisp from the motion of sights and enemy relative to each other, at most one click per enemy in 150 ms, another click when crossing onto a different enemy, a cue for high/low. Open: the side of the wisp cannot mean both "turn this way" and "it moves this way"; keep it as "turn this way". Test 32 waits until the user has finished tuning.

Moving targets, run A, 2026-12-20 (reported by the Haptic Vision session, stand-alone test): 6 of 6 hit, all on the body, 0 on the weak point, 11 misses. Two targets at once, 5.6 to 13.9 degrees wide, about 12 degrees a second, turning suddenly every 0.4 to 1.8 s, within 30 degrees sideways and 10 up or down. Times 3.2, 5.0, 17.3, 9.4, 6.2 s from appearing; the last 59.7 s from the start of the run. User, as relayed: "mostly solid"; tuning not called finished.

- Design: wisp strength from relative motion, its side means "turn this way"; clicks at most every 0.15 s per target; low double knock from one target straight onto another; a puff on its side when another target comes within 60 percent of the reach; glide 60 ms.
- Misses: 10 of the 11 offsets were passed on. 5 mostly up or down (3 of them low, 2 high), 5 mostly sideways, and all 5 of those to the left. Cause of the left lean unknown; could be the sign convention, the test or the hand.
- Not tested: run B with a high/low cue (wisp pitch up to half an octave), and a faint wisp that stays when just beside a target.

Correction to run A (from the Haptic Vision session, 2026-12-20): 10 misses, not 11; all were logged. "Left" means the shot went left of the target. Side mapping is covered by a test there. Possible cause: at 8 to 13 degrees off the side is only 0.77 to 0.93, so still partly in both hands; candidate fix is fully one side beyond about 5 degrees. Gyro drift and the way of holding are unchecked; run B will log drift and side at each shot.

Runs B and C, 2026-12-20 (reported by the Haptic Vision session; same 6 moving targets, 2 at a time, as run A):

| Run | Height cue | Misses | Average per hit |
|---|---|---|---|
| A | none | 10, 5 mostly high or low | 16.8 s |
| B | wisp pitch in the hands | 6 | 30.9 s |
| C | quiet hum in the headset (the user's idea) | 4, none mostly high or low | 8.0 s |

User, as relayed: B "didn't make a difference", C "so much better... That was great." Use the hum, not the pitch in the hands. Same targets three times, so practice may explain part of the gain.

- Hum: plain tone, 220 Hz at the target's height, a fifth lower to a fifth higher over 8 degrees down to up; loudness level x closeness squared, closeness = 1 - gap/35 degrees; silent on the body; pan 0.2 to 0.8 toward the target.
- Left lean of run A did not return (B: 3 misses each side); gyro drift 0.5 degrees, so not the cause.
- In the mod the hum could come from the enemy's real direction through Steam Audio. Must not clash with the enemy sounds already played while aiming. Tuning not called finished; nothing built.

Run D, 2026-12-20 (reported by the Haptic Vision session, same 6 targets): hum in 3D through Steam Audio, 1 miss, 6.9 s per hit (plain hum: 4 misses, 8.0 s). The user, as relayed, wants both kept as options: 3D and plain, "good and great options". Fourth time on the same targets, so practice counts here too.

- A plain 220 Hz tone gives the HRTF nothing to shape. Use 12 harmonics falling as 1/n^1.3 plus about 12 percent white noise; bilinear interpolation.
- For test 32: setting Height Hum with Off, Plain, 3D. Reference: `haptic_vision/spatial.py` and HeightTone in `haptic_vision/ideas/freeaim.py` (the user's own project, GPL-3.0-only).
- Options page ids are used up: the hum can take over the Aim Sound row. Tuning not called finished; nothing built.

## Test 32: free aim by feel and the height hum (2026-12-20)

Built after the user's yes to the tuning of idea 51. Nothing here turns, picks a target or shoots.

| What | Where |
|---|---|
| Which enemy, air, grit, ticks, clicks, hum pitch; no game in it | `src/aim_feel.*`, `tests/aim_feel_test.cpp` |
| Enemies as seen from the sights: outline along the bones (head, chest, both shins), so it fits any size; hit by the damage ray | `enemies::sights`, `enemies::aim` |
| The lasting voice, clicks and the brush in the hands | `src/touch.cpp` |
| The tone: rich for 3D, plain otherwise; ends by itself 0.2 s after the last value | `src/sound/height_hum.*`, `spatial::set_hum` |

- Read about 30 times a second. Reach 15 to 35 degrees, smaller for an enemy that looks small. Two equally near do not take turns (1 degree). A slip off the body under 70 ms does not count; the chosen part is left at 1.3 times its size; at most one click per enemy in 150 ms.
- Side and height lead to the chosen part, not to the middle of the body. Air strength follows the motion of sights and enemy relative to each other.
- Options: Aiming Heartbeat became **Aiming Feel** (Off, Textures, Heartbeat; `aim_feel`, default Textures), Heartbeat Target became **Aiming Target** (same key), Aiming Sound became **Height Hum** (Off, Plain, 3D; `height_hum`, default 3D). Hum and clicks follow Enemy Volume. The old keys `heartbeat` and `aim_sound` are no longer read. The unused lock-on hum is removed.
- The sound of the nearest enemy still plays while aiming when no enemy is within reach: otherwise an enemy far to the side would be silent.
- Sticky sights use the same outline now, so they also fit the size of the enemy.
- **Checked**: `aim_feel_test`, `heartbeat_test`; `aim_render` under Wine (strength in the hands set to match the Python test the user tuned with, sides, no clipping, silence afterwards). **Not checked**: anything in the game.
- Log: one line for each click and a summary after each aiming ("aim: ...").
