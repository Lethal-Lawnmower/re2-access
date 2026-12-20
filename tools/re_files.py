#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reads the game's scene (.scn.20), prefab (.pfb.17), data (.user.2) and state machine (.fsmv2.40, .bhvt.40, .motfsm2.42) files.

The classes' layout comes from rszre2rt.json of github.com/alphazolam/RE_RSZ (MIT); that project's template also documents the files.
    re_files.py LAYOUT FILE       print one file
"""
import json
import pathlib
import struct
import sys
import uuid


class Types:
    def __init__(self, path):
        self.by_id = {}
        for key, entry in json.load(open(path, encoding="utf-8")).items():
            fields = [(f["name"], f["type"], f["size"], f["align"], f["array"]) for f in entry.get("fields", [])]
            self.by_id[int(key, 16)] = (entry["name"], int(entry.get("crc", "0"), 16), fields)


class Object:
    """One saved object: its class and its values. Objects it refers to are Objects too."""
    __slots__ = ("type", "values", "index")

    def __init__(self, type, index):
        self.type, self.index, self.values = type, index, {}

    def __getitem__(self, name): return self.values.get(name)

    def __repr__(self): return f"<{self.type}>"


class FormatError(Exception): pass


SIMPLE = {"Bool": "<?", "S8": "<b", "U8": "<B", "S16": "<h", "U16": "<H", "S32": "<i", "U32": "<I", "S64": "<q", "U64": "<Q", "F32": "<f", "F64": "<d"}


class Block:
    """An RSZ block: a table of objects. `objects` are those the file around it refers to by number."""

    def __init__(self, data, start, types, end=None):
        magic, version, object_count, count, user_count, _, infos, values, users = struct.unpack_from("<4sIIIIIQQQ", data, start)
        if magic != b"RSZ\0" or version != 16:
            raise FormatError(f"no RSZ block at {start:#x}")
        self.data, self.mismatched = data, set()
        table = struct.unpack_from(f"<{object_count}I", data, start + 48)
        self.all = []
        layouts = []
        for i in range(count):
            type_id, crc = struct.unpack_from("<II", data, start + infos + 8 * i)
            name, known_crc, fields = types.by_id.get(type_id, (None, 0, None))
            if name is None:
                raise FormatError(f"unknown class {type_id:08x}")
            if crc != known_crc:
                self.mismatched.add(name)
            self.all.append(Object(name, i))
            layouts.append(fields)
        outside = {}
        for i in range(user_count):
            instance, _, path = struct.unpack_from("<IIQ", data, start + users + 16 * i)
            outside[instance] = wide(data, start + path)
        self.base = start
        self.at = start + values
        for i in range(1, count):
            if i in outside:
                self.all[i].values["path"] = outside[i]
                continue
            for name, kind, size, align, array in layouts[i]:
                self.all[i].values[name] = self.read_array(kind, size, align) if array else self.read(kind, size, align)
        self.objects = [self.all[i] for i in table]
        self.end = self.at

    def align(self, n): self.at = (self.at + n - 1) // n * n

    def number(self, format):
        value, = struct.unpack_from(format, self.data, self.at)
        self.at += struct.calcsize(format)
        return value

    def read_array(self, kind, size, align):
        self.align(4)
        count = self.number("<I")
        if count > len(self.data):
            raise FormatError(f"array of {count}")
        return [self.read(kind, size, align) for _ in range(count)]

    def read(self, kind, size, align):
        if kind in ("String", "Resource"):
            self.align(4)
            length = self.number("<I")
            if self.at + 2 * length > len(self.data):
                raise FormatError(f"text of {length}")
            text = self.data[self.at:self.at + 2 * length].decode("utf-16-le", "replace").rstrip("\0")
            self.at += 2 * length
            return text
        if kind == "RuntimeType":
            self.align(4)
            length = self.number("<I")
            text = self.data[self.at:self.at + length].decode("utf-8", "replace").rstrip("\0")
            self.at += length
            return text
        self.align(align)
        if kind in ("Object", "UserData"):
            index = self.number("<I")
            if index >= len(self.all):
                raise FormatError(f"object {index} of {len(self.all)}")
            return self.all[index] if index else None
        if kind in SIMPLE and struct.calcsize(SIMPLE[kind]) == size:
            return self.number(SIMPLE[kind])
        raw = self.data[self.at:self.at + size]
        if len(raw) != size:
            raise FormatError("end of file")
        self.at += size
        if kind in ("Guid", "GameObjectRef"):
            return uuid.UUID(bytes_le=raw)
        if size % 4 == 0 and kind != "Data" or size == 16 and align == 16:
            return struct.unpack(f"<{size // 4}f", raw)
        return int.from_bytes(raw, "little") if size <= 8 else raw


def wide(data, at):
    end = at
    while data[end:end + 2] not in (b"\0\0", b""):
        end += 2
    return data[at:end].decode("utf-16-le", "replace")


class Thing:
    """A game object or folder of a scene"""

    def __init__(self, name, object, guid=None):
        self.name, self.object, self.guid, self.parent, self.components, self.prefab = name, object, guid, None, [], None

    def component(self, type):
        return next((c for c in self.components if c.type == type), None)

    def path(self):
        return (self.parent.path() + "/" if self.parent else "") + self.name

    def place(self):
        """(position, rotation, size) in the scene, parents included"""
        transform = self.component("via.Transform")
        own = (transform["v0"][:3], transform["v1"], transform["v2"][:3]) if transform else ((0, 0, 0), (0, 0, 0, 1), (1, 1, 1))
        parent = self.parent
        while parent and not parent.components:  # folders have no place
            parent = parent.parent
        if not parent:
            return own
        (at, turn, size), (p, r, s) = own, parent.place()
        moved = rotate(r, [a * b for a, b in zip(at, s)])
        return tuple(a + b for a, b in zip(moved, p)), multiply(r, turn), tuple(a * b for a, b in zip(size, s))


def rotate(q, v):
    x, y, z, w = q
    tx, ty, tz = 2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])
    return v[0] + w * tx + y * tz - z * ty, v[1] + w * ty + z * tx - x * tz, v[2] + w * tz + x * ty - y * tx


def multiply(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz


class Scene:
    """things: game objects; folders: folders, some of which load another scene file (v5)"""

    def __init__(self, data, types):
        prefabs = []
        if data[:4] == b"SCN\0":
            objects, _, folder_count, prefab_count, _, folders, _, prefab_table, _, block = self.head(data)
            rows = [struct.unpack_from("<16siiHhi", data, 64 + 32 * i) for i in range(objects)]
            rows = [(uuid.UUID(bytes_le=g), i, p, n, f) for g, i, p, n, _, f in rows]
            folder_rows = [struct.unpack_from("<ii", data, folders + 8 * i) for i in range(folder_count)]
            prefabs = [wide(data, struct.unpack_from("<I", data, prefab_table + 8 * i)[0]) for i in range(prefab_count)]
        elif data[:4] == b"PFB\0":
            objects, _, _, _, _, _, _, _, block = self.head_prefab(data)
            rows = [(None, *struct.unpack_from("<iii", data, 56 + 12 * i), -1) for i in range(objects)]
            folder_rows = []
        else:
            raise FormatError("neither scene nor prefab")
        self.block = Block(data, block, types)
        table = self.block.objects
        by_id = {}
        self.things, self.folders = [], []
        for i, _ in folder_rows:
            by_id[i] = Thing(table[i]["v0"], table[i])
            self.folders.append(by_id[i])
        for guid, i, _, count, prefab in rows:
            thing = by_id[i] = Thing(table[i]["v0"], table[i], guid)
            thing.components = table[i + 1:i + 1 + count]
            thing.prefab = prefabs[prefab] if 0 <= prefab < len(prefabs) else None
            self.things.append(thing)
        for i, parent in folder_rows + [(r[1], r[2]) for r in rows]:
            by_id[i].parent = by_id.get(parent)

    @staticmethod
    def head(data):
        counts = struct.unpack_from("<5I", data, 4)  # objects, resources, folders, prefabs, data files
        return counts + struct.unpack_from("<5Q", data, 24)  # folders, resources, prefabs, data files, block

    @staticmethod
    def head_prefab(data):
        return struct.unpack_from("<5I", data, 4) + struct.unpack_from("<4Q", data, 24)


class Node:
    def __init__(self): self.children, self.actions, self.states, self.starts, self.anywhere = [], [], [], [], []


class StateMachine:
    """nodes by number. node.states: [(target, condition, events)], node.actions: Objects. A condition is an Object or None."""
    BLOCKS = ("actions", "selectors", "callers", "conditions", "events", "expressions", "fixed_actions", "fixed_callers", "fixed_conditions", "fixed_events", "fixed_expressions")

    def __init__(self, data, types):
        start = 0
        if data[4:8] == b"mfs2":
            start, = struct.unpack_from("<Q", data, 16)
        if data[start:start + 4] != b"BHVT":
            raise FormatError("no state machine")
        self.data, self.start = data, start
        nodes, *blocks, names, _, _, variables, _, _ = struct.unpack_from("<18Q", data, start + 8)
        self.blocks = {name: Block(data, start + at, types) for name, at in zip(self.BLOCKS, blocks)}
        self.names = start + names + 4
        action_by_id = {a["v1"]: a for name in ("actions", "fixed_actions") for a in self.blocks[name].objects}
        self.at = start + nodes
        count = self.u()
        self.nodes, order = {}, []
        for _ in range(count):
            node = Node()
            node.id = self.u(2)
            node.name = wide(data, self.names + 2 * self.u())
            node.parent = self.u(2)
            n = self.many()
            node.children = list(zip(zip(self.u(n), self.u(n)), self.u(n)))
            node.selector = self.u()
            self.u(self.many())
            self.u()
            n = self.many()
            ids, _ = self.u(n), self.u(n)
            node.actions = [action_by_id.get(i, f"action {i:08x}") for i in ids]
            node.priority = self.u()
            node.attributes = self.u() & 0xFFFF
            if not node.attributes & 0x20:
                raise FormatError("a decision tree, not a state machine")
            self.u(2)
            node.tags = self.u(self.many())
            node.branch, node.end = data[self.at], data[self.at + 1]
            self.at += 2
            n = self.many()
            events = [self.u(self.many()) for _ in range(n)]
            targets, conditions, _, _, extra = (self.u(n) for _ in range(5))
            node.states = [((t, x), self.condition(c), [self.event(e) for e in ev]) for t, x, c, ev in zip(targets, extra, conditions, events)]
            n = self.many()
            events = [self.u(self.many()) for _ in range(n)]
            targets, conditions, extra = (self.u(n) for _ in range(3))
            node.starts = [((t, x), self.condition(c), [self.event(e) for e in ev]) for t, x, c, ev in zip(targets, extra, conditions, events)]
            if not node.attributes & 4:
                n = self.many()
                targets, conditions, _, extra, _ = (self.u(n) for _ in range(5))
                node.anywhere = [((t, x), self.condition(c), []) for t, x, c in zip(targets, extra, conditions)]
            self.u()
            self.nodes[node.id] = node

    def u(self, n=None):
        if n is None:
            return self.u(1)[0]
        if self.at + 4 * n > len(self.data):
            raise FormatError("end of file")
        values = struct.unpack_from(f"<{n}I", self.data, self.at)
        self.at += 4 * n
        return values

    def many(self):
        n = self.u()
        if n > 5000:
            raise FormatError(f"list of {n}")
        return n

    def pick(self, name, i):
        if i == 0xFFFFFFFF:
            return None
        objects = self.blocks[("fixed_" if i & 0x40000000 else "") + name].objects
        i &= 0x3FFFFFFF
        return objects[i] if i < len(objects) else f"{name} {i}"

    def condition(self, i): return self.pick("conditions", i)
    def event(self, i): return self.pick("events", i)


def show(value, depth=0):
    """Text of a value, objects inside included"""
    if isinstance(value, Object):
        if depth > 8:
            return "..."
        return value.type.rsplit(".", 1)[-1] + "{" + " ".join(f"{k}={show(v, depth + 1)}" for k, v in value.values.items() if v is not None and v != [] and v != "") + "}"
    if isinstance(value, list):
        return "[" + ", ".join(show(v, depth + 1) for v in value) + "]"
    if isinstance(value, tuple):
        return "(" + " ".join(f"{v:.3g}" if isinstance(v, float) else str(v) for v in value) + ")"
    return str(int(value)) if isinstance(value, bool) else str(value)


def main():
    types, path = Types(sys.argv[1]), pathlib.Path(sys.argv[2])
    data = path.read_bytes()
    if ".scn" in path.name or ".pfb" in path.name:
        scene = Scene(data, types)
        for folder in scene.folders:
            print("FOLDER", folder.path(), folder.object["v5"] or "")
        for thing in scene.things:
            print("THING", thing.path(), show(thing.place()[0]), thing.prefab or "")
            for c in thing.components:
                print("    ", show(c))
    elif ".user" in path.name:
        for o in Block(data, struct.unpack_from("<Q", data, 32)[0], types).objects:
            print(show(o))
    else:
        machine = StateMachine(data, types)
        for node in machine.nodes.values():
            print("NODE", node.name, "in", machine.nodes[node.parent].name if node.parent in machine.nodes else "-", "end" if node.end else "")
            for a in node.actions:
                print("     does", show(a) if isinstance(a, Object) else a)
            for label, links in (("to", node.states), ("starts", node.starts), ("from anywhere to", node.anywhere)):
                for target, condition, events in links:
                    print(f"     {label}", machine.nodes[target].name if target in machine.nodes else target, "if", show(condition) if isinstance(condition, Object) else condition or "done", *map(str, events))


if __name__ == "__main__":
    main()
