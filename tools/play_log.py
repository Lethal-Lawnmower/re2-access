#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reads a play log (docs/play-log.md): what is in it, whether it fits together, and what is missing.

    play_log.py LOG [--hits] [--story] [--type TYPE]
"""
import argparse
import math
import re
from collections import Counter, defaultdict

EXPECTED = "S STATE PAD WALL FLOOR E BODY SKELETON AIM SIGHT HIT LOSS REACT FIRE DOOR ITEM THING PROMPT MAPDOOR MAPPLACE N SAY PERF FLAGS FLAG SETFLAG RULE TRIGGER STORY OBJECTIVE OBJECTIVERULE EVENT INVENTORY".split()


def number_after(word, text, default=None):
    found = re.search(rf"(?:^| ){re.escape(word)} (-?[\d.]+)", text)
    return float(found[1]) if found else default


def read(path):
    """[(ms, type, rest)], {enum: {number: name}}, broken lines"""
    lines, enums, broken = [], {}, 0
    with open(path, encoding="utf-8", errors="replace") as file:
        for raw in file:
            parts = raw.rstrip("\n").split(" ", 2)
            if len(parts) < 2 or not parts[0].isdigit():
                broken += 1
                continue
            ms, kind, rest = int(parts[0]), parts[1], parts[2] if len(parts) > 2 else ""
            if kind == "#enum":
                name, *values = rest.split(" ")
                enums[name] = {int(v.split("=")[0]): v.split("=")[1] for v in values if "=" in v}
            else:
                lines.append((ms, kind, rest))
    return lines, enums, broken


def volumes(rest):
    """Hit volumes of a BODY line: [(part, side, enabled, a, b, radius)], metres"""
    out = []
    for part, side, enabled, where in re.findall(r"\[\S+ D (-?\d+) (-?\d+) -?\d+ on (\d) shape -?\d+ ([^\]]*)\]", rest):
        n = [float(x) for x in where.split()] if "?" not in where else []
        if len(n) == 7:
            out.append((int(part), int(side), enabled == "1", n[:3], n[3:6], n[6]))
        elif len(n) == 4:
            out.append((int(part), int(side), enabled == "1", n[:3], n[:3], n[3]))
    return out


def gap(point, a, b, radius):
    """Distance of a point from the skin of a capsule"""
    along = [q - p for p, q in zip(a, b)]
    length = sum(x * x for x in along)
    t = max(0, min(1, sum((p - q) * d for p, q, d in zip(point, a, along)) / length)) if length else 0
    return math.dist(point, [q + t * d for q, d in zip(a, along)]) - radius


def crossed_walls(lines):
    """Steps of the player that go through a wall measured just before: (bad, checked)"""
    wall, before, bad, checked = None, None, 0, 0
    for _, kind, rest in lines:
        if kind == "WALL" and " height 0.95 " in rest:
            wall = [float(x) for x in rest.split()[:3]], rest.split(" cm ")[1].split(" |")[0].split(",")
        elif kind == "S":
            at = [float(x) for x in rest.split()[:3]]
            if wall and len(wall[1]) > 1 and abs(at[1] - wall[0][1]) < 0.3:
                dx, dz = at[0] - wall[0][0], at[2] - wall[0][2]
                away = math.hypot(dx, dz)
                if 0.15 < away < 1.5:
                    n = len(wall[1])
                    limit = wall[1][round(math.atan2(dx, dz) / (2 * math.pi) * n) % n]
                    checked += 1
                    bad += limit != "-" and away * 100 > float(limit)
            before = at
    return bad, checked


def story(lines):
    """What happened when, with the walking left out. Holds spoilers."""
    for ms, kind, rest in lines:
        if kind in ("SETFLAG", "TRIGGER", "STORY", "EVENT", "INVENTORY", "PROMPT") or (kind == "FLAG" and " at first " not in rest) or (kind == "OBJECTIVE" and not rest.endswith("title 0")):
            print(f"{ms / 1000:8.1f} {kind} {rest}")


def flag_links(lines):
    """({flag: who sets it}, {flag: who asks for it}) from the loaded objects"""
    sets, asks = defaultdict(set), defaultdict(set)
    for _, kind, rest in lines:
        if kind == "RULE":
            who, _, rules = rest.partition(" | ")
            for flag in re.findall(r"SetFlagInfo\{Flag=(\S+)|FlagSetParam\{[^{}]*?Flag=(\S+)", rules):
                sets[flag[0] or flag[1]].add(who)
            for flag in re.findall(r"FlagID=(\S+)", rules):
                asks[flag].add(who)
    return sets, asks


def report(path, show_hits):
    lines, enums, broken = read(path)
    name = lambda enum, n: enums.get(enum, {}).get(int(n), str(int(n)))
    part_of = lambda n: name("app.ropeway.EnemyDefine.BodyParts", n)
    side_of = lambda n: name("app.ropeway.EnemyDefine.BodyPartsSide", n)
    kinds = Counter(kind for _, kind, _ in lines)
    print(f"{len(lines)} lines, {lines[-1][0] / 1000:.0f} s, {broken} broken, {len(enums)} number lists")
    print("Lines:", ", ".join(f"{k} {n}" for k, n in sorted(kinds.items())))
    print("Missing:", ", ".join(k for k in EXPECTED if not kinds[k]) or "nothing")

    walked, before = 0, None
    for _, kind, rest in lines:
        if kind == "S":
            at = [float(x) for x in rest.split()[:3]]
            step = math.dist(at, before) if before else 0
            walked += step if step < 1 else 0
            before = at
    bad, checked = crossed_walls(lines)
    print(f"Walked {walked:.0f} m. Steps through measured walls: {bad} of {checked}. Stuck: {sum(k == 'STUCK' and r.startswith('start') for _, k, r in lines)}")

    parts, reactions, body, fits, hits = Counter(), Counter(), {}, [], []
    for ms, kind, rest in lines:
        if kind == "BODY":
            body[rest.split()[0]] = ms, volumes(rest)
        elif kind == "REACT":
            for n in re.search(r"\[(.*?)\]", rest)[1].split(","):
                if n:
                    reactions[name("app.ropeway.EnemyDefine.DamageReaction", n)] += 1
        elif kind == "HIT" and rest.startswith("enemy "):  # the same hit is also written by other sources
            part, side = int(number_after("part", rest, -1)), int(number_after("side", rest, -1))
            victim = rest.split(" | ")[1]
            parts[f"{part_of(part)} {side_of(side)}"] += 1
            hits.append((ms, victim, part, side, rest))
            place = re.search(r" at (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) normal", rest)
            then, shapes = body.get(victim, (None, []))
            same = [v for v in shapes if v[0] == part and v[1] == side]
            if place and same and ms - then < 300:
                fits.append(min(abs(gap([float(x) for x in place.groups()], *v[3:])) for v in same))
    print("Hits on enemies:", ", ".join(f"{p} {n}" for p, n in parts.most_common()) or "none")
    print("Reactions:", ", ".join(f"{p} {n}" for p, n in reactions.most_common()) or "none")
    if fits:
        print(f"Hit place against the scanned body part: {sorted(fits)[len(fits) // 2] * 100:.0f} cm off in the middle, {max(fits) * 100:.0f} cm at most, {len(fits)} hits")
    scanned = defaultdict(set)
    for ms, kind, rest in lines:
        if kind == "BODY":
            scanned[rest.split()[0]] |= {(p, s) for p, s, *_ in volumes(rest)}
    if scanned:
        most = max(scanned.values(), key=len)
        print("Parts on a scanned body:", ", ".join(f"{part_of(p)} {side_of(s)}" for p, s in sorted(most)) or "none with a readable shape")
    sets, asks = flag_links(lines)
    if kinds["RULE"]:
        print(f"Story rules: {kinds['RULE']} objects ask for {len(asks)} flags and set {len(sets)}; {len(set(asks) & set(sets))} flags have both ends. Unnamed: {sum(f.startswith('id:') for f in set(asks) | set(sets))}")
    moved = {r.split()[0] for _, k, r in lines if k == "FLAG" and " at first " not in r}
    print(f"Flags changed in play: {len(moved)}, of them in a known rule: {len(moved & (set(asks) | set(sets)))}")
    perf = [r for _, k, r in lines if k == "PERF" and r.startswith("mean")]
    if perf:
        worst = Counter()
        for rest in perf:
            for task, ms in re.findall(r" (\w+) [\d.]+/([\d.]+)", rest):
                worst[task] = max(worst[task], float(ms))
        print("Slowest, ms:", ", ".join(f"{t} {v:.2f}" for t, v in worst.most_common(6)), "| late pictures:", kinds["LATE"])
    if show_hits:
        for ms, victim, part, side, rest in hits:
            print(f"{ms / 1000:8.1f} {victim} {part_of(part)} {side_of(side)} damage {number_after('damage', rest):.0f} health before {number_after('health', rest):.0f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log")
    parser.add_argument("--hits", action="store_true", help="list every hit on an enemy")
    parser.add_argument("--story", action="store_true", help="flags, triggers, scenes, objectives and items in order (spoilers)")
    parser.add_argument("--type", help="only print the lines of this type")
    options = parser.parse_args()
    if options.type:
        for ms, kind, rest in read(options.log)[0]:
            if kind == options.type:
                print(f"{ms / 1000:8.1f} {rest}")
    elif options.story:
        story(read(options.log)[0])
    else:
        report(options.log, options.hits)
