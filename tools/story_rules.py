#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What opens what: story flags, keys, locks, triggers and items of the whole game, from its scene and state machine files.
The output is game data and holds spoilers: keep it in private/, never publish.

    story_rules.py UNPACKED LAYOUT OUT.json [--log PLAYLOG]     UNPACKED: folder made by unpack.py, LAYOUT: see re_files.py
With a play log, number lists (item names ...) are taken from it and the result is compared with what happened in play.
"""
import argparse
import json
import pathlib
import re
import struct
import sys
import uuid
from collections import Counter, defaultdict

from re_files import FormatError, Object, Scene, StateMachine, Types, show, wide

EMPTY = uuid.UUID(int=0)
LOGIC = {0: "all", 1: "any", 2: "none", 3: "always"}  # app.ropeway.gimmick.CheckCondition.CheckLogic
# The state machines' actions that matter for the way -> the object's settings their key name looks up.
SETS = {"SetMultiFlag": "SetFlagSettings", "SetFlag": "GimmickOptionFlagSettings"}
CHECKS = {"CheckFlag": "CheckFlagSettings", "WaitFlag": "CheckFlagSettings"}
OTHERS = {"PlayEvent": "TimelineDirector", "GimmickFsmStateSet": "FsmStateSettings", "GimmickFsmStateSetAndCheck": "FsmStateSettings", "OpenUseItem": None, "AdvanceScenarioNo": None,
          "SetScenarioNo": "ScenarioNoSettings", "AddItemsToInventory": "AddItemsToInventorySettings", "AddItemToInventory": "AddItemToInventorySettings", "ReduceInventoryItem": "InventorySettings",
          "RemoveInventoryItem": "InventorySettings", "CheckHasItem": "InventorySettings", "CheckUsedItem": "CheckUsedItemSettings", "SaveCheckpoint": "SaveCheckpointOptionSettings", "MovePosition": "MovePositionSettings",
          "ObjectStateControl": "ObjectStateSettings"}


NOT_STORY = re.compile("Wwise|Illumination|[Ll]ight|effect|Effect|Voice|Motion|MeshParts")
# Fields of other components that name a flag the object sets: walked in, scene over, enemy dead or done, switch on.
CAUSES = re.compile(r"\.(FlagThenAccess|(Alter)?FlagIDWhenFinished|DeathNotifyFlag|\w*(Start|End)Flag|FirstEncountFlag|SwitchOnFlagID|SetFlag|EmergenceFlag)$")
# Flags the game's own code sets, told by their names.
BY_CODE = {r"(CF|EV)\d+_": "a scene plays", r"hasSm|^GetWP|^File_|^getMap": "an item, file or map is taken", r"^ScenarioFlag_": "the scenario step"}


def flag_names(data, start=0, names=None):
    """{id: name} of a .uvar file, lists inside included"""
    names = {} if names is None else names
    version, magic, _, rows, inside, _ = struct.unpack_from("<I4sQQQQ", data, start)
    count, lists = struct.unpack_from("<HH", data, start + (52 if version < 3 else 44))
    if magic != b"uvar":
        raise FormatError("no variables")
    for i in range(count):
        at = start + rows + 48 * i
        name, = struct.unpack_from("<Q", data, at + 16)
        names[uuid.UUID(bytes_le=data[at:at + 16])] = wide(data, start + name)
    if lists and inside:
        for at in struct.unpack_from(f"<{lists}Q", data, start + inside):
            flag_names(data, start + at, names)
    return names


def numbers_of(object, field):
    """Every value of a field, in the object and all it holds"""
    found = set()
    for key, value in object.values.items():
        for v in value if isinstance(value, list) else [value]:
            if isinstance(v, Object): found |= numbers_of(v, field)
            elif key == field: found.add(v)
    return found


def short(type): return type.rsplit(".", 1)[-1]


class Rules:
    def __init__(self, types, flags, machines):
        self.types, self.flags, self.machines = types, flags, machines

    def flag(self, id): return self.flags.get(id, str(id))

    def condition(self, c):
        """None when there is nothing to ask for"""
        if not c or not c["FlagList"]:
            return None
        asked = [f"{self.flag(f['FlagID'])}={int(f['Value'])}" for f in c["FlagList"] if f and f["FlagID"] != EMPTY]
        return {LOGIC.get(c["Logic"], c["Logic"]): asked} if asked and c["Logic"] != 3 else None

    def setting(self, object, component, key):
        c = object.get(component)
        for p in (c["SettingList"] or [] if c else []):
            if p and p["KeyName"] == key:
                return p

    def changes(self, param):
        """Flags a SetFlagSettings or GimmickOptionFlagSettings entry changes"""
        if not param:
            return []
        if param.type.endswith("FlagSetParam"):
            return [f"{self.flag(param['Flag'])}={param['Status']}"] if param["Flag"] != EMPTY else []
        return [f"{self.flag(f['Flag'])}={int(f['Value'])}" for f in param["InfoList"] or [] if f and f["Flag"] != EMPTY]

    def action(self, object, a):
        """(what, is a question) of an action, None when it does not matter"""
        kind, key = short(a.type), a["SettingKeyName"] or ""
        if a.type == "via.behaviortree.action.SetBool":  # mostly the machine's own variables, sometimes a story flag
            flag = self.flags.get(uuid.UUID(bytes_le=a["v2"]))
            return ({"set": [f"{flag}={a['v6']}"]}, False) if flag else None
        if kind in SETS:
            found = self.changes(self.setting(object, SETS[kind], key))
            return ({"set": found}, False) if found else None
        if kind in CHECKS:
            found = self.condition(getattr(self.setting(object, CHECKS[kind], key), "values", {}).get("Condition"))
            return ({"flags": found}, True) if found else None
        if kind in OTHERS:
            param = self.setting(object, OTHERS[kind], key) if OTHERS[kind] else None
            if kind == "PlayEvent":
                return ({"scene": param["EventID"]}, False) if param else None
            if kind == "ObjectStateControl":
                return None  # shown or hidden things: kept in the settings
            return {kind: show(param) if param else key}, False
        return None

    def machine(self, object, path, triggers):
        """What a state machine does and what must have been true on the way there: [{state, does, needs, not_before, from}].
        not_before: questions answered with no, mostly "was this done already when the room was loaded?"."""
        m = self.machines.get(path)
        if not m:
            return []
        doing = {i: [x for a in n.actions if isinstance(a, Object) and (x := self.action(object, a))] for i, n in m.nodes.items()}
        # Links: (target, taken when the node failed)
        links = {i: [(t, bool(c) and isinstance(c, Object) and c.type.endswith("Failed")) for t, c, _ in n.states] + [(t, False) for t, _, _ in n.starts + n.anywhere] for i, n in m.nodes.items()}
        for i, n in m.nodes.items():
            if n.end and n.parent in m.nodes:
                links[i] += [(t, bool(c) and isinstance(c, Object) and c.type.endswith("Failed")) for t, c, _ in m.nodes[n.parent].states]
        roots = [i for i, n in m.nodes.items() if n.parent not in m.nodes]
        entries = {r: "start" for r in roots}
        for trigger in triggers:
            for state, label in trigger["states"].items():
                for i, n in m.nodes.items():
                    if n.name == state:
                        entries[i] = f"{trigger['name'] or trigger['kind']} {label}"

        def reach(begin, without=None, only=None):
            """Nodes that can be reached; `only`: of the first node take only its links of this kind"""
            seen, todo = set(), list(begin)
            while todo:
                i = todo.pop()
                if i in seen or i == without or i not in m.nodes:
                    continue
                seen.add(i)
                todo += [t for t, _ in links[i]]
            return seen

        out = []
        asks = [i for i, d in doing.items() if any(q for _, q in d)]
        avoid = {a: reach(entries, without=a) for a in asks}
        for i, d in doing.items():
            does = [x for x, question in d if not question]
            if not does:
                continue
            needs, opposite = [], []
            for a in asks:
                if a != i and i in avoid[a]:
                    continue  # there is a way around this question
                yes = a == i or i in reach([t for t, failed in links[a] if not failed], without=a)
                no = a != i and i in reach([t for t, failed in links[a] if failed], without=a)
                if yes != no:
                    (needs if yes else opposite).extend(x["flags"] for x, q in doing[a] if q)
            begun = sorted({label for e, label in entries.items() if i in reach([e])})
            out.append({"state": m.nodes[i].name, "does": does, **({"needs": needs} if needs else {}), **({"not_before": opposite} if opposite else {}), "from": begun})
        return out

    def marks(self, object, where, out):
        """Flags named anywhere else in a component: {field: flag}"""
        for key, value in object.values.items():
            for v in value if isinstance(value, list) else [value]:
                if isinstance(v, uuid.UUID) and v in self.flags: out[f"{where}.{key}"] = self.flags[v]
                elif isinstance(v, Object) and where.count(".") < 6 and not v.type.endswith(("CheckCondition", "CheckFlag", "SetFlagInfo", "FlagSetParam")): self.marks(v, f"{where}.{key}", out)

    def describe(self, scene, thing, path):
        object = {short(c.type): c for c in thing.components}
        out = {}
        locks = []
        for p in (object["GimmickOptionDoorSettings"]["SettingList"] or []) if "GimmickOptionDoorSettings" in object else []:
            # The game's UnlockSettingType 0 NONE, 1 BOTH, 2 SIDE_AB and KeyType 0 NONE: cannot be unlocked from here, 1 ITEM, 2 INTERACT: by hand.
            sides = {0: (), 1: ("BothSide",), 2: ("SideA", "SideB")}.get(p["UnlockSetting"], ())
            lock = {side: {"key": u["Key"], "items": [i for i in u["ItemIDs"] or [] if i], "reuse": u["CanReuseItem"]} for side in sides if (u := p["UnlockByKeyItem" + side])}
            locks.append({"setting": p["UnlockSetting"], "sides": lock})
        if locks:
            out["locks"] = locks
        triggers = []
        interact = object.get("InteractBehavior")
        for t in (interact["MyInteract"]["Triggers"] or []) if interact and interact["MyInteract"] else []:
            if not t:
                continue
            states = {}
            success = []
            for f in t["Feedbacks"] or []:
                if f and f.type.endswith("FeedbackFSM"):
                    if f["FsmStateSuccess"]: states[f["FsmStateSuccess"]] = "success"
                    if f["FsmStateFailure"]: states[f["FsmStateFailure"]] = "failure"
                    if c := self.condition(f["ConditionSuccess"]): success.append(c)
            entry = {"kind": short(t.type), "name": t["UniqueName"], "on": t["_IsEnabled"], "once": t["IsSucceedOnce"], "states": states}
            if c := self.condition(t["ConditionValid"]): entry["valid"] = c
            if c := self.condition(t["Flags"]): entry["flags"] = c
            if success: entry["success"] = success
            for key in ("Items", "UselessItems"):
                if items := [(i["ItemId"], i["WeaponId"], i["WeaponParts"], i["Count"]) for i in t[key] or [] if i]: entry[key] = items
            for key in ("FsmStateStart", "FsmStateCancel"):
                if t[key]: entry["states"][t[key]] = key[8:].lower()
            if t.type.endswith("TriggerUseItem"):
                entry["states"].update({i["FsmStateUsed"]: "item used" for i in t["Items"] or [] if i and i["FsmStateUsed"]})
            triggers.append(entry)
        if triggers:
            out["triggers"] = triggers
        sets = {p["KeyName"]: f for name in ("SetFlagSettings", "GimmickOptionFlagSettings") if name in object for p in object[name]["SettingList"] or [] if p and (f := self.changes(p))}
        checks = {p["KeyName"]: c for p in (object["CheckFlagSettings"]["SettingList"] or []) if p and (c := self.condition(p["Condition"]))} if "CheckFlagSettings" in object else {}
        if sets: out["sets"] = sets
        if checks: out["checks"] = checks
        flows = []
        if "BehaviorTree" in object:
            for i in object["BehaviorTree"]["v1"] or []:
                handle = scene.block.all[i]
                if handle["v1"]:
                    flows.append(handle["v1"])
                    if steps := self.machine(object, handle["v1"].lower(), triggers): out.setdefault("steps", []).extend(steps)
        if item := object.get("ItemPositions"):
            out["item"] = {"id": item["InitializeItemId"], "weapon": item["InitializeWeaponId"], "bullet": item["InitializeBulletId"], "count": item["InitializeCount"], "extra": item["AdditionalItemId"]}
        for name in ("AddItemsToInventorySettings", "AddItemToInventorySettings"):
            if name in object and (given := {p["KeyName"]: ids for p in object[name]["SettingList"] or [] if p and (ids := sorted(numbers_of(p, "ItemID") - {0}))}):
                out.setdefault("gives", {}).update(given)
        if c := object.get("GimmickFlagControl"):
            out["area"] = {"enter": c["OnEnterKeyName"], "leave": c["OnLeaveKeyName"], "if": self.condition(c["Condition"])}
        if c := object.get("ScenarioController"):
            out["scenario"] = c["ScenarioNo"]
        if c := object.get("EnemySpawnController"):
            for key in ("On", "Off"):
                if c[key] and (asked := [f"{self.flag(f['FlagID'])}={int(f['Value'])}" for f in c[key]["CheckFlagList"] or [] if f and f["FlagID"] != EMPTY]):
                    out.setdefault("spawn", {})[key] = {LOGIC.get(c[key]["Logic"], c[key]["Logic"]): asked}
        marks = {}
        for c in thing.components:
            if c.type.startswith("app.ropeway.") and not NOT_STORY.search(c.type): self.marks(c, short(c.type), marks)
        if marks: out["marks"] = marks
        if not out:
            return None
        if c := object.get("GimmickControl"):
            if c["TargetGimmickList"]: out["moves"] = c["TargetGimmickList"]
        for c in thing.components:
            if "gimmick.action." in c.type and c["AssignMapID"]:
                out["map"] = c["AssignMapID"]
        if flows: out["flow"] = flows
        return {"scene": path, "name": thing.name, "at": [round(v, 2) for v in thing.place()[0]], **out}


def read_numbers(log):
    enums = {}
    for line in open(log, encoding="utf-8", errors="replace"):
        parts = line.rstrip("\n").split(" ")
        if len(parts) > 3 and parts[1] == "#enum":
            enums[parts[2].removeprefix("app.ropeway.")] = {int(v.split("=")[0]): v.split("=")[1] for v in parts[3:] if "=" in v}
    return enums


def item_names(root, types, objects):
    """{number of an item: its name in the files, sm73_101}. The game's item table has the names in the order of their numbers, without two
    that have no data. Checked against the items in the scenes whose object carries its name."""
    data = (root / "sectionroot/userdata/ropewayitemuserdata.user.2").read_bytes()
    from re_files import Block
    table = max((list(o.values) for o in Block(data, struct.unpack_from("<Q", data, 32)[0], types).all), key=lambda names: sum(n.startswith("sm") for n in names))
    table = [n for n in table if re.fullmatch(r"sm\d\d_\d+", n)]
    gap = table.index("sm70_112") + 1
    names = {i: n for i, n in enumerate([*table[:gap], "sm70_113", "sm70_114", *table[gap:]], 1)}
    seen = [(o["item"]["id"], m[0]) for o in objects if o.get("item") and o["item"]["id"] and (m := re.search(r"sm7\d_\d+", o["name"]))]
    right = sum(names.get(i) == n for i, n in seen)
    print(f"Item names: {len(names)}, {right} of {len(seen)} items in the scenes carry the same one")
    if right < 0.9 * len(seen): raise SystemExit("The item table does not fit this version of the game.")
    return names


def links(objects):
    """({flag: names of objects that change it}, {flag: those that ask for it})"""
    sets, asks = defaultdict(set), defaultdict(set)

    def asked(where, value):
        if isinstance(value, dict):
            for v in value.values(): asked(where, v)
        elif isinstance(value, list):
            for v in value:
                if isinstance(v, str) and re.fullmatch(r".+=[01]", v): asks[v[:-2]].add(where)
                elif not isinstance(v, str): asked(where, v)
    for o in objects:
        for changed in o.get("sets", {}).values():
            for flag in changed: sets[flag.rsplit("=", 1)[0]].add(o["name"])
        for step in o.get("steps", []):
            for d in step["does"]:
                for flag in d.get("set", []): sets[flag.rsplit("=", 1)[0]].add(o["name"])
        for field, flag in o.get("marks", {}).items():
            if CAUSES.search(field): sets[flag].add(o["name"])
        for key in ("checks", "spawn", "area"): asked(o["name"], o.get(key))
        for t in o.get("triggers", []): asked(o["name"], [t.get("valid"), t.get("flags"), t.get("success")])
    return sets, asks


def holds(condition, true):
    """Is a condition like {"all": ["A=1"]} met by the set of flags that are on?"""
    (logic, asked), = condition.items()
    met = [(a[:-2] in true) == (a[-1] == "1") for a in asked]
    return all(met) if logic == "all" else any(met) if logic == "any" else not any(met)


def check_needs(log, objects):
    """Were the decoded conditions true when the flags were set in play? The log sees flags up to a second late.
    Flags of scenes (CF005_Start, CF005_End) are taken from the scenes the log saw playing."""
    true, seen, history, playing, filmed = set(), set(), [], set(), False
    for line in open(log, encoding="utf-8", errors="replace"):
        ms, kind, rest = (line.rstrip("\n").split(" ", 2) + ["", ""])[:3]
        if kind == "EVENT" and " scenes" in rest:
            camera = " camera 1 " in f" {rest}"
            now = {("EV" if int(i) >= 20000 else "CF") + i[-3:] for i in re.findall(r"(\d{5}):2", rest)}
            true |= {f"{n}_Start" for n in now} | {f"{n}_End" for n in (playing if filmed and not camera else playing - now)}
            filmed = camera
            seen |= {f"{n}_{e}" for n in now for e in ("Start", "End")}
            playing = now
            history.append((int(ms), None, frozenset(true)))
        if kind == "FLAG" and (m := re.match(r"(\S+) (?:at first|\S+ ->) (\S+)", rest)):
            (true.add if float(m[2]) else true.discard)(m[1])
            seen.add(m[1])
            history.append((int(ms), m[1], frozenset(true)))
    steps = defaultdict(list)
    for o in objects:
        for step in o.get("steps", []):
            for d in step["does"]:
                for flag in d.get("set", []):
                    if flag.endswith("=1"): steps[flag[:-2]].append(step)
    good, bad = [], []
    for ms, flag, now in history:
        if flag not in now or not any(s.get("needs") for s in steps[flag]): continue
        later = frozenset().union(now, *(n for t, _, n in history if ms <= t < ms + 1500))
        if any(all(holds(c, now) or holds(c, later) for c in s.get("needs", [])) for s in steps[flag]): good.append(flag)
        else: bad.append(f"{flag} (asks {[s['needs'] for s in steps[flag] if 'needs' in s]})")
    print(f"Conditions before a flag was set in play: {len(good)} true as decoded, {len(bad)} not:", "; ".join(bad) or "-")


def compare(log, objects, sets):
    changed, live = set(), []
    for line in open(log, encoding="utf-8", errors="replace"):
        _, kind, rest = (line.rstrip("\n").split(" ", 2) + ["", ""])[:3]
        if kind == "FLAG" and " -> " in rest: changed.add(rest.split(" ")[0])
        elif kind == "TRIGGER": live.append(rest.split(" ")[0].rsplit("@", 1))
    print(f"Flags that changed in play: {len(changed)}; with a known cause: {len(changed & set(sets))}; without:", ", ".join(sorted(changed - set(sets))) or "none")
    check_needs(log, objects)
    places = defaultdict(list)
    for o in objects: places[o["name"]].append(o["at"])
    right = [name for name, at in live if any(max(abs(a - float(b)) for a, b in zip(p, at.split(","))) < 0.3 for p in places.get(name, []))]
    print(f"Triggers that went off in play: {len(live)}; decoded with the same name and place: {len(right)}; others:", ", ".join(f"{n}@{a}" for n, a in live if n not in right) or "none")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("unpacked"), parser.add_argument("layout"), parser.add_argument("out"), parser.add_argument("--log")
    options = parser.parse_args()
    root = pathlib.Path(options.unpacked) / "natives/stm"
    types = Types(options.layout)
    flags = flag_names((root / "sectionroot/userdata/ropewayglobalvariables.uvar.2").read_bytes())
    machines, failed = {}, Counter()
    for file in root.rglob("*.fsmv2.40"):
        try: machines[str(file.relative_to(root))[:-3].lower()] = StateMachine(file.read_bytes(), types)
        except (FormatError, struct.error) as e: failed[f"{file.name}: {e}"] += 1
    rules, objects, scenes, missing = Rules(types, flags, machines), [], 0, Counter()
    bodies = defaultdict(list)  # name: [(scene, place)] of the doors, levers ... that the controls move
    for file in sorted(root.rglob("*.scn.20")):
        path = str(file.relative_to(root))[:-7]
        try: scene = Scene(file.read_bytes(), types)
        except (FormatError, struct.error) as e: failed[f"{path}: {e}"] += 1; continue
        scenes += 1
        for thing in scene.things:
            if thing.component("app.ropeway.gimmick.action.GimmickControl") is None and any("gimmick.action." in c.type for c in thing.components):
                bodies[thing.name].append((path, [round(v, 2) for v in thing.place()[0]]))
            if found := rules.describe(scene, thing, path):
                objects.append(found)
                missing.update(f for f in found.get("flow", []) if f.lower() not in machines)
    purposes = []
    for file in root.rglob("*.user.2"):
        if "purpose" in file.name.lower():
            from re_files import Block
            data = file.read_bytes()
            for o in Block(data, struct.unpack_from("<Q", data, 32)[0], types).objects:
                for p in next((v for v in o.values.values() if isinstance(v, list) and v and isinstance(v[0], Object)), []):
                    purposes.append({"file": file.name, "text": str(p["PurposeTextId"]), "start": [flags.get(f, str(f)) for f in p["StartFlags"] or []], "type": p["Type"],
                                     "titles": [str(t["TextId"]) for t in p["ChangeTitleList"] or []],
                                     "progress": [[flags.get(f, str(f)) for f in q["ProgressFlags"] or []] for q in p["ProgressList"] or []]})
    for o in objects:  # a control stands anywhere; what it moves stands where the player meets it
        for name in o.get("moves", []):
            near = [(len(pathlib.os.path.commonprefix([where, o["scene"]])), at) for where, at in bodies.get(name, [])]
            if near: o.setdefault("bodies", {})[name] = max(near, key=lambda n: n[0])[1]
    numbers = read_numbers(options.log) if options.log else {}
    numbers.setdefault("gamemastering.Item.ID", item_names(root, types, objects))
    out = pathlib.Path(options.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps({"numbers": numbers, "purposes": purposes, "objects": objects}, ensure_ascii=False, indent=0))
    sets, asks = links(objects)
    locked = [o for o in objects if o.get("locks") and "/rogue/" not in o["scene"]]
    print(f"Doors with lock data {len(locked)}, of them with the door's own place {sum('bodies' in o for o in locked)}")
    print(f"{scenes} scenes, {len(machines)} state machines, {len(flags)} named flags, {sum(failed.values())} files not read")
    for what, n in failed.most_common(5): print("   ", what)
    print(f"{len(objects)} objects with rules; state machine files not found: {len(missing)}", *[f"\n    {n} x {f}" for f, n in missing.most_common(5)])
    count = Counter(k for o in objects for k in o)
    print("With", ", ".join(f"{k} {n}" for k, n in count.items() if k not in ("scene", "name", "at")), f"| objectives {len(purposes)}")
    unnamed = {f for f in set(sets) | set(asks) if re.fullmatch(r"[0-9a-f]{8}-.*", f)}
    print(f"Flags set {len(sets)}, asked for {len(asks)}, both {len(set(sets) & set(asks))}, asked for but never set here {len(set(asks) - set(sets))}, ids without a name {len(unnamed)}")
    left = set(asks) - set(sets)
    for pattern, cause in BY_CODE.items():
        hit = {f for f in left if re.search(pattern, f)}
        left -= hit
        print(f"    of these set when {cause}: {len(hit)}")
    checked = {f for o in objects if "/rogue/" not in o["scene"] for f in links([o])[1]}
    print(f"    unexplained: {len(left)}, outside the extra modes: {len(left & checked)}")
    if options.log: compare(options.log, objects, sets)


if __name__ == "__main__":
    main()
