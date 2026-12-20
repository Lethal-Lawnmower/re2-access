#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prints the screen layouts of the game (.gui.430027) as text, for local study.
  gui_layout.py FILE [FILE ...]
Layout of the file, found by looking at it: a list of containers (guid, name, class, elements, clips); an element has three guids, name, class
and a list of attributes (type, -1, name, value). All places are counted from the start of the file."""
import pathlib, struct, sys

SHOWN = ('Message', 'MessageId', 'MessageType', 'ItemCount', 'ItemMax', 'Loop', 'InputType', 'CursorType')


def read(path):
    d = pathlib.Path(path).read_bytes()
    u64 = lambda at: struct.unpack_from('<Q', d, at)[0]
    def ascii(at): return d[at:d.index(b'\0', at)].decode('utf-8', 'replace') if 0 < at < len(d) else ''
    def wide(at):
        end = at
        while 0 < at and end + 1 < len(d) and d[end:end + 2] != b'\0\0': end += 2
        return d[at:end].decode('utf-16-le', 'replace')
    def attributes(at):
        out = {}
        if not 0 < at < len(d) - 8: return out
        for i in range(u64(at)):
            kind, _, name, value = struct.unpack_from('<iiQQ', d, at + 8 + i * 24)
            name = ascii(name)
            if kind == 1: out[name] = bool(value & 0xFF)
            elif kind == 13: out[name] = wide(value)
            elif kind == 14: out[name] = ascii(value)
            elif kind == 10: out[name] = struct.unpack('<d', struct.pack('<Q', value))[0]
            elif name == 'MessageId': out[name] = (kind, d[value:value + 16].hex() if 0 < value < len(d) - 16 else value)
            else: out[name] = (kind, wide(value) if name == 'Message' else value)
        return out
    def element(at):
        own, box = d[at:at + 16], d[at + 16:at + 32]
        name, kind, attrs = struct.unpack_from('<QQQ', d, at + 48)
        return own, box, wide(name), ascii(kind), attributes(attrs)
    containers_at, view_at = u64(0x38), u64(0x40)
    boxes = {}
    count = u64(0x48)
    for i in range(count):
        at = u64(0x50 + i * 8)
        guid = d[at:at + 16]
        name, kind, elements, clips = struct.unpack_from('<QQQQ', d, at + 16)
        n = struct.unpack_from('<I', d, elements)[0] if elements else 0
        # two forms: "count, 0, places" for elements
        items = [element(u64(elements + 8 + j * 8)) for j in range(n)] if n < 5000 else []
        boxes[guid] = (wide(name), ascii(kind), items)
    return boxes, element(view_at)


def show(boxes, root):
    def walk(guid, depth, seen):
        name, kind, items = boxes.get(guid, ('?', '?', []))
        for own, box, name, kind, attrs in items:
            extra = ', '.join(f'{k}={attrs[k]}' for k in SHOWN if k in attrs)
            print('  ' * depth + f'{name} : {kind.replace("via.gui.", "")}' + (f'  [{extra}]' if extra else '') + ('' if attrs.get('Visible', True) else '  hidden'))
            if box in boxes and box not in seen and any(box): walk(box, depth + 1, seen | {box})
    own, box, name, kind, attrs = root
    print(f'{name} : {kind}'); walk(box, 1, {box})


if __name__ == '__main__':
    for path in sys.argv[1:]:
        print('=====', pathlib.Path(path).name)
        try: show(*read(path))
        except Exception as e: print('not read:', type(e).__name__, e)
