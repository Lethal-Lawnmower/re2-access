#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests tools/play_log.py with an invented log: python3 tests/play_log_test.py"""
import contextlib
import io
import pathlib
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "tools"))
import play_log

WALLS = ",".join(["100"] * 48)
LOG = f"""0 # play log 1
0 #enum app.ropeway.EnemyDefine.BodyParts 0=Head 1=Chest 6=Hand
0 #enum app.ropeway.EnemyDefine.BodyPartsSide 0=Center 1=Left 2=Right
0 #enum app.ropeway.EnemyDefine.DamageReaction 3=Knockback
100 WALL 0.00 0.00 0.00 height 0.95 cm {WALLS} | 48xroom
150 S 0.00 0.00 0.00 facing 0.0
200 S 0.00 0.00 0.50 facing 0.0
250 S 0.00 0.00 1.20 facing 0.0
900 BODY E1 2 [3.0 D 0 0 1 on 1 shape 3 5.00 1.50 0.00 5.00 1.70 0.00 0.100] [3.1 D 6 1 1 on 1 shape 1 6.00 1.00 0.00 0.050] [4.0 A on 0 shape 3 ?]
950 REACT E1 reactions [3] damage 100 part 0
951 HIT any part 0 side 0 priority 1 damage 100 original 100 ratio 1.000 wince 5 break 5 kill 0 armored 0 attack 1 weapon 1 category 1 health 800 of 900 at 5.120 1.600 0.000 normal 1.000 0.000 0.000 from 0 0 0 direction 1 0 0 | E1 | pl
951 HIT enemy part 0 side 0 priority 1 damage 100 original 100 ratio 1.000 wince 5 break 5 kill 0 armored 0 attack 1 weapon 1 category 1 health 800 of 900 at 5.120 1.600 0.000 normal 1.000 0.000 0.000 from 0 0 0 direction 1 0 0 | E1 | pl
1000 FLAG DoorX at first 1
1001 RULE app.Lever Lever@1.0,2.0,3.0 | SettingList=[Param{{Flag InfoList=[SetFlagInfo{{Flag=DoorA Value=1}}]}}]
1002 RULE app.Door Door@1.0,2.0,3.0 | _CkFlagForceOpen=Param{{KeyName=x Condition=CheckCondition{{FlagList=[FlagInfo{{FlagID=DoorA Value=1}}] Logic=0}}}}
1003 FLAG DoorA 0 -> 1
"""

with tempfile.TemporaryDirectory() as folder:
    path = pathlib.Path(folder) / "log.txt"
    path.write_text(LOG, encoding="utf-8")
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        play_log.report(path, True)
text = out.getvalue()
for wanted in ("Walked 1 m", "walls: 1 of 2", "Head Center 1\n", "Knockback 1", "2 cm off in the middle", "Hand Left", "health before 800", "1 flags have both ends", "Flags changed in play: 1, of them in a known rule: 1"):
    assert wanted in text, f"{wanted!r} is missing in:\n{text}"
print("play_log_test: all passed")
