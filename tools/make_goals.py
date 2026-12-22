#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Where each objective leads: private/maps/goals.txt      make_goals.py UNPACKED RULES NAVI MAPS
The result is game data and holds spoilers: never publish it.

Lines, fields separated by tabs, ids as 32 hex digits in memory order:
  O text-id start-flag            an objective, followed by its parts
  A text-id                       other words the game shows for the same objective later on
  P flag                          a part is done when this flag is on; the last one ends the objective
  T area who x y z wait-flag      a place for this part; who: L, C or * ; wait-flag: the place counts until it is on, or -
  S area other x y z              here one area goes over into the other
  N area who x y z until words items    what has to be done before the part's places count, in this order; area -: no place, only words
  G area gate open                a shutter or a lift of the map: open while this condition is true
  R area who x y z other x y z open   a lift or a scene takes the player from the first area to the other
  H area door ax ay az bx by bz   places beside a door that opens differently from its sides A and B
  D area door flag                this flag is on once the door is unlocked
  K area who item x y z flag      a place of an item that opens doors; the flag is on once it was taken
Conditions: see story/__init__.py; here with ids, i80 for a carried item, - for never"""
import json
import pathlib
import re
import sys
from collections import defaultdict

import numpy as np

import story
from story_rules import flag_names

AREAS = {"gasstation2", "opening3", "rpd", "rpd_b1", "orphanapproach", "orphanasylum", "crocodiliaarea", "wastewater", "laboratory", "laboratoryundermost"}
# Areas that really touch. Others only use the same numbers for different places.
TOUCHING = [("rpd", "rpd_b1"), ("rpd_b1", "orphanapproach"), ("orphanapproach", "orphanasylum"), ("orphanapproach", "crocodiliaarea"), ("crocodiliaarea", "wastewater")]
EXTRA_MODES = re.compile(r"level_[234]\d\d|developextra|rogue")

root, rules, navi, out = map(pathlib.Path, sys.argv[1:5])
data = json.loads(rules.read_text())
ids = {name: id.bytes_le.hex() for id, name in flag_names((root / "natives/stm/sectionroot/userdata/ropewayglobalvariables.uvar.2").read_bytes()).items()}
# The game's "hasSm.." flags only mean "carried now" and go off when the item is used, combined or stored. The tables mean "was picked up":
# the mod remembers that itself (src/taken_items.h), asked for by an id of its own (taken_item in src/nav/objective.h).
for number, name in data["numbers"]["gamemastering.Item.ID"].items():
    if "hasS" + name[1:] in ids and int(number) > 0: ids["hasS" + name[1:]] = (b"taken\0" + bytes(8) + int(number).to_bytes(2, "little")).hex()
objects = [o for o in data["objects"] if not EXTRA_MODES.search(o["scene"])]
item_names = data["numbers"]["gamemastering.Item.ID"]


def area_of(o):
    parts = re.search(r"scenariono/([^/]+)|location/([^/]+)", o["scene"])
    name = parts and (parts[1] or parts[2])
    return name if name in AREAS else None


def who(o):
    return "L" if re.search(r"/leon_", o["scene"]) else "C" if re.search(r"/claire_", o["scene"]) else "*"


def asked(condition):
    return [f[:-2] for f in (condition or {}).get("all", []) + (condition or {}).get("any", []) if f.endswith("=1")]


def placed(o): return any(abs(v) > 0.01 for v in o["at"])


items = defaultdict(list)
for o in objects:
    if o.get("item") and placed(o) and area_of(o):
        for id in {o["item"]["id"], o["item"]["extra"]} - {0, None}: items["hasS" + item_names.get(str(id), "?")[1:]].append(o)

setters = defaultdict(list)
for o in objects:
    for key, flags in (o.get("sets") or {}).items():
        for f in flags:
            if f.endswith("=1"): setters[f[:-2]].append((o, key))


# This one ends in the next area, where a scene puts the player. What starts that scene in this area is the place to go to.
BEFORE_A_SCENE = {"PurposeFlag_040_p": "SceFlag_1_1_081"}
TASKS, TARGETS = story.all_of("TASKS") or {}, story.all_of("TARGETS") or {}
DOORS, PARTS = story.all_of("DOORS") or {}, story.all_of("PARTS") or {}
used = set()


def condition(text):
    """Flag names to ids"""
    def term(t):
        sign, t = ("!", t[1:]) if t.startswith("!") else ("", t)
        if t.startswith("item:"): return sign + "i" + str(int(t[5:]))
        if t not in ids: raise SystemExit(f"no flag {t}")
        return sign + ids[t]
    return "-" if text in ("", "never") else "|".join("+".join(term(t) for t in group.split("+")) for group in text.split("|"))


def places(flag, depth=0):
    """[(area, who, at, wait-flag)]"""
    found = []
    for o, _ in setters[flag]:
        wanted = [f for t in o.get("triggers") or [] if t["on"] or t["kind"] == "TriggerCheckFlag" for f in asked(t.get("flags"))]
        wanted += [f for s in o.get("steps") or [] if flag + "=1" in json.dumps(s["does"]) for n in s.get("needs") or [] for f in asked(n)]
        goods = [f for f in wanted if items[f]]
        if goods and len({f for f in goods}) == 1: found += [(area_of(i), who(i) if who(i) != "*" else who(o), i["at"], goods[0]) for i in items[goods[0]]]
        elif placed(o) and area_of(o): found.append((area_of(o), who(o), o["at"], "-"))
        elif depth < 3:
            for t in o.get("triggers") or []:  # one object for several parts: what the part's own number asks for is not told apart in the files
                for f in asked(t.get("valid")):
                    if items[f]: found += [(area_of(i), who(i), i["at"], f) for i in items[f]]
    best = {}
    for a, w, at, f in found: best.setdefault((a, w, f, *(round(v) for v in at)), (a, w, at, f))
    return list(best.values())


def task(w, a, at, until, words):
    needs = re.search(r"\s*\[([\d,]+)\]$", words)
    return "\t".join(map(str, ("N", a or "-", w, *(at or (0, 0, 0)), condition(until), (words[:needs.start()] if needs else words) or "-", needs[1] if needs else "-")))


lines, parts, without = [], 0, []
for p in data["purposes"]:
    if p["start"][0].startswith("Lost"): continue
    lines.append(f"O\t{__import__('uuid').UUID(p['text']).bytes_le.hex()}\t{ids[p['start'][0]]}")
    lines += [f"A\t{__import__('uuid').UUID(t).bytes_le.hex()}" for t in p["titles"]]
    for group in p["progress"]:
        for flag in group:
            if flag not in ids: continue
            parts += 1
            lines.append(f"P\t{ids[flag]}")
            found = places(flag)
            if flag in BEFORE_A_SCENE: found = places(BEFORE_A_SCENE[flag]) + found
            if flag in TARGETS: found = [(a, w, at, "-") for w, a, at in TARGETS[flag]]
            used.add(flag)
            lines += [task(*t) for t in TASKS.get(flag, [])]
            if not found: without.append(flag)
            lines += [f"T\t{a}\t{w}\t{at[0]}\t{at[1]}\t{at[2]}\t{ids.get(f, '-')}" for a, w, at, f in found]
    if p["start"][0] in PARTS:
        flag, tasks = PARTS[p["start"][0]]
        lines.append(f"P\t{ids[flag]}")
        lines += [task(*t) for t in tasks]

maps = {a: json.loads((navi / f"{a}.json").read_text()) for a in sorted(AREAS)}
middles = {a: np.array([np.mean(corners, axis=0) for corners in m["points"]]) for a, m in maps.items()}
for a, b in TOUCHING:
    gaps = np.linalg.norm(middles[a][:, None] - middles[b][None], axis=2)
    doorways = {x: {c for d in maps[x]["doors"] for c in d["cells"]} for x in (a, b)}  # a place in a doorway would lead around its lock
    near, taken = [int(i) for i in np.argsort(gaps.min(1)) if gaps.min(1)[i] < 1.0 and int(i) not in doorways[a] and int(gaps[i].argmin()) not in doorways[b]], []
    for i in near:  # one place every four metres is enough
        if all(np.linalg.norm(middles[a][i] - t) > 4 for t in taken): taken.append(middles[a][i])
    for t in taken:
        for x, y in ((a, b), (b, a)): lines.append(f"S\t{x}\t{y}\t{t[0]:.2f}\t{t[1]:.2f}\t{t[2]:.2f}")
    print(a, b, len(taken), "places to go over")

if lost := (set(TASKS) | set(TARGETS)) - used: raise SystemExit(f"parts that do not exist: {lost}")
made = json.loads((navi.parent / "rides.json").read_text())  # written by make_maps.py
rides = made["rides"]
for a, d in made["twins"]: maps[a]["doors"].append(d)  # doors that the mesh of another area knows
lines += ["\t".join(map(str, ("H", a, door, *p, *q))) for a, door, p, q in made["sides"]]
lines += [f"G\t{a}\t{gate}\t{condition(open)}" for a, gate, open in made["gates"]]
lines += [f"R\t{a}\t{w}\t" + "\t".join(f"{v:.2f}" for v in p) + f"\t{b}\t" + "\t".join(f"{v:.2f}" for v in q) + f"\t{condition(open)}" for a, p, b, q, w, open in rides]

def asked_elsewhere(flag, name):
    """Setting 0 of a lock seems to mean "not locked". Then its flag counts only if something else uses it."""
    return any(flag + "=" in json.dumps(o) and not (o.get("locks") and o["name"] == name) for o in objects)


# A few locks work the other way round: "Unlock" clears a flag that something else sets, so the door is locked while the flag is on
# (seen in play for doors 2_1_030w and 2_1_210).
shut_by = {o["name"].replace("_control", ""): f[:-2] for o in objects for f in (o.get("sets") or {}).get("Unlock", []) if o.get("locks") and f.endswith("=0")}
doors = 0
control = {o["name"].replace("_control", ""): f[:-2] for o in objects for k, fs in (o.get("sets") or {}).items() for f in fs if o.get("locks") and k == "Unlock" and f.endswith("=1")}
for a, m in maps.items():
    for d in m["doors"]:
        if (a, d["name"]) in DOORS: lines.append(f"G\t{a}\t{d['name']}\t{condition(DOORS[a, d['name']])}")
        elif (flag := shut_by.get(d["control"].replace("_control", ""))) in ids and any(flag + "=1" in json.dumps(o.get("sets")) for o in objects):
            lines.append(f"G\t{a}\t{d['name']}\t{condition('!' + flag)}")
            print("  locked while a flag is on:", a, d["name"], flag)
        elif d["locks"] and (flag := control.get(d["control"].replace("_control", ""))) in ids and (any(l["setting"] for l in d["locks"]) or asked_elsewhere(flag, d["control"])):
            doors += 1
            lines.append(f"D\t{a}\t{d['name']}\t{ids[flag]}")
wanted_items = {i for m in maps.values() for d in m["doors"] for lock in d["locks"] for s in lock["sides"].values() for i in s["items"]}
for i in sorted(wanted_items):
    name = "hasS" + item_names.get(str(i), "?")[1:]
    for a, w, at in sorted({(area_of(o), who(o), tuple(o["at"])) for o in items[name]}):
        if any(i == item and a == area and sum((u - v) ** 2 for u, v in zip(at, p)) < 1 for item, area, p in story.all_of("NO_KEYS")): continue
        lines.append(f"K\t{a}\t{w}\t{i}\t{at[0]}\t{at[1]}\t{at[2]}\t{ids.get(name, '-')}")
lines += ["\t".join(map(str, ("K", a, w, i, *at, condition(taken) if taken != "-" else "-"))) for a, w, i, at, taken in story.all_of("KEYS")]
out.mkdir(exist_ok=True)
(out / "goals.txt").write_text("\n".join(lines) + "\n")
print(sum(l[0] == "O" for l in lines), "objectives,", parts, "parts, without a place:", without, "|", doors, "doors with a flag")
