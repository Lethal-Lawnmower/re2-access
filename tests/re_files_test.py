#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests the readers of tools/ with invented data: python3 tests/re_files_test.py"""
import json
import pathlib
import struct
import sys
import tempfile
import uuid

sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "tools"))
import re_files
import story_rules

LAYOUT = {"1": {"name": "t.Holder", "crc": "a", "fields": [{"name": "On", "type": "Bool", "size": 1, "align": 1, "array": False}, {"name": "Name", "type": "String", "size": 4, "align": 4, "array": False},
                                                           {"name": "List", "type": "Object", "size": 4, "align": 4, "array": True}]},
          "2": {"name": "t.Flag", "crc": "b", "fields": [{"name": "Id", "type": "Guid", "size": 16, "align": 8, "array": False}, {"name": "Value", "type": "S32", "size": 4, "align": 4, "array": False}]}}
ID = uuid.uuid4()


def block():
    text = "Door".encode("utf-16-le") + b"\0\0"
    values = ID.bytes_le + struct.pack("<i", -7) + b"\1" + b"\0" * 3 + struct.pack("<I", 5) + text + b"\0\0" + struct.pack("<II", 1, 1)
    head = struct.pack("<4sIIIIIQQQ", b"RSZ\0", 16, 1, 3, 0, 0, 56, 80, 80) + struct.pack("<I", 2) + b"\0" * 4
    return head + struct.pack("<IIIIII", 0, 0, 2, 0xB, 1, 0xC) + values


with tempfile.TemporaryDirectory() as folder:
    path = pathlib.Path(folder) / "layout.json"
    path.write_text(json.dumps({"0": {"name": "", "crc": "0", "fields": []}, **LAYOUT}))
    b = re_files.Block(block(), 0, re_files.Types(path))
holder, = b.objects
assert holder["On"] is True and holder["Name"] == "Door" and holder["List"][0]["Id"] == ID and holder["List"][0]["Value"] == -7
assert b.end == len(block()) and b.mismatched == {"t.Holder"}  # its check number was changed on purpose
half = 2 ** -0.5
assert all(abs(a - e) < 1e-9 for a, e in zip(re_files.rotate((0, half, 0, half), (0, 0, 1)), (1, 0, 0)))  # a quarter turn: +z becomes +x
assert story_rules.holds({"all": ["A=1", "B=0"]}, {"A"}) and not story_rules.holds({"all": ["A=1", "B=1"]}, {"A"})
assert story_rules.holds({"any": ["A=1", "B=1"]}, {"A"}) and not story_rules.holds({"none": ["A=1", "B=1"]}, {"A"})
print("re_files_test: all passed")
