# SPDX-License-Identifier: GPL-3.0-only
"""How a DualSense is turned, handed to the mod inside Proton through a small shared file.

Steam shows the game only a virtual pad without motion sensors. Linux itself offers them as an ordinary input device, so
this reads them there. The other way round it wakes the fine motors when the mod asks: ordinary rumble, from the game or
Steam, switches them off until a report without the rumble bits arrives (measured 2026-12-19). Started by pad_volume.py. The way from sensors to angles is from Haptic Vision (motion.py), same author.
By hand, for a look at the numbers: pad_motion.py
"""
import fcntl
import glob
import math
import mmap
import os
import select
import struct
import sys
import time

SHARED = struct.Struct("<IIdd")  # "RE2M", a number that is odd while writing, degrees to the right, degrees the front is raised
WISH = 24                        # after that: a number the mod raises when it wants the motors awake
MAGIC = 0x4D324552
EVENT = struct.Struct("qqHHi")
# Lying still: for one second hardly any change, and close to what the sensor is known to say at rest. Narrow, because a
# slow, steady turn while aiming must not be taken for rest. The first time anything slow will do.
STILL, NEAR_REST, FIRST, STILL_REPORTS = 1.2, 0.3, 3.0, 250
QUIET = 0.15                    # degrees a second: noise of the sensor, not a movement


class Angles:
    """Feed it degrees a second and the pull of gravity; read right and nose, in degrees."""

    def __init__(self):
        self.right, self.rest, self.settled = 0.0, [0.0] * 3, False
        self.up = self.tilt = self.last = None
        self.recent = []

    @property
    def nose(self): return math.degrees(math.atan2(-self.tilt[2], math.hypot(self.tilt[0], self.tilt[1]))) if self.tilt else 0.0

    def update(self, turning, pull, now):
        seconds = now - self.last if self.last is not None else 0.0
        self.last = now
        if not 0 <= seconds < 0.1: seconds = 0.0  # a gap: do not guess what happened in it
        if self.up is None: self.up, self.tilt = list(pull), list(pull)
        self.up = [u + 0.02 * (p - u) for u, p in zip(self.up, pull)]
        self.recent.append(turning)
        if len(self.recent) == STILL_REPORTS:
            means = [sum(axis) / STILL_REPORTS for axis in zip(*self.recent)]
            if all(max(axis) - min(axis) < STILL and (abs(m - r) < NEAR_REST if self.settled else abs(m) < FIRST) for axis, m, r in zip(zip(*self.recent), means, self.rest)):
                self.rest = [0.7 * r + 0.3 * m for r, m in zip(self.rest, means)] if self.settled else means
                self.settled = True
            self.recent = []
        w = [t - r for t, r in zip(turning, self.rest)]
        if math.hypot(*w) < QUIET: w = [0.0] * 3
        x, y, z = (math.radians(v) * seconds for v in w)
        a, b, c = self.tilt  # "up" stays put in the room, so seen from the pad it turns the other way
        turned = (a - (y * c - z * b), b - (z * a - x * c), c - (x * b - y * a))
        self.tilt = [t + 0.01 * (p - t) for t, p in zip(turned, pull)]
        size = math.hypot(*self.up)
        # Around true vertical, so it works however the pad is held. Anticlockwise from above is to the left.
        if size > 0.5: self.right -= sum(v * u for v, u in zip(w, self.up)) / size * seconds


def find_sensor():
    for name in glob.glob("/sys/class/input/event*/device/name"):
        try:
            with open(name) as f: what = f.read()
        except OSError: continue
        if "DualSense" in what and "Motion Sensors" in what: return "/dev/input/" + name.split("/")[4]
    return None


def find_output():
    """The raw device of a DualSense on a cable; over Bluetooth the motors cannot be used anyway."""
    for name in glob.glob("/sys/class/hidraw/hidraw*/device/uevent"):
        try:
            with open(name) as f: what = f.read().upper()
        except OSError: continue
        if "HID_ID=0003:0000054C:00000CE6" in what or "HID_ID=0003:0000054C:00000DF2" in what: return "/dev/" + name.split("/")[4]
    return None


def wake_motors():
    path = find_output()
    if not path: return False
    try:
        pad = os.open(path, os.O_WRONLY | os.O_NONBLOCK)
        try: return os.write(pad, b"\x02" + bytes(47)) == 48  # an output report that changes nothing else
        finally: os.close(pad)
    except OSError: return False


class Motion:
    def __init__(self, shared_path):
        self.sensor, self.angles, self.number = None, Angles(), 0
        with open(shared_path, "wb") as f: f.write(bytes(WISH + 8))
        with open(shared_path, "r+b") as f: self.shared = mmap.mmap(f.fileno(), WISH + 8)
        self.woken = 0

    def open(self):
        path = find_sensor()
        if not path: return
        try:
            self.sensor = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
            self.values, self.steps = [], []
            for axis in range(6):  # three of the pull, three of turning
                about = bytearray(24)
                fcntl.ioctl(self.sensor, 0x80184540 + axis, about)  # EVIOCGABS
                value, *_, step = struct.unpack("6i", about)
                self.values.append(value), self.steps.append(step or (8192 if axis < 3 else 1024))
        except OSError: self.close()

    def close(self):
        if self.sensor is not None: os.close(self.sensor)
        self.sensor = None

    def tell(self):
        # Written in three steps, so that the reader can notice a half written one.
        self.number = (self.number + 1) & 0xFFFFFFFF | 1
        struct.pack_into("<I", self.shared, 4, self.number)
        struct.pack_into("<dd", self.shared, 8, self.angles.right, self.angles.nose)
        self.number = (self.number + 1) & 0xFFFFFFFF
        struct.pack_into("<I", self.shared, 4, self.number)
        struct.pack_into("<I", self.shared, 0, MAGIC)

    def wake_if_asked(self):
        wish = struct.unpack_from("<I", self.shared, WISH)[0]
        if wish != self.woken:
            self.woken = wish
            wake_motors()

    def run(self, seconds, stop=()):
        """Keeps the file up to date for so long."""
        end = time.monotonic() + seconds
        if self.sensor is None: self.open()
        while not stop and (left := end - time.monotonic()) > 0:
            self.wake_if_asked()
            if self.sensor is None: time.sleep(min(left, 0.5)); continue
            if not select.select([self.sensor], [], [], min(left, 0.5))[0]: continue
            try: data = os.read(self.sensor, EVENT.size * 64)
            except BlockingIOError: continue
            except OSError: self.close(); continue  # unplugged
            for s, us, kind, code, value in EVENT.iter_unpack(data):
                if kind == 3 and code < 6: self.values[code] = value
                elif kind == 0 and code == 0:
                    v = [value / step for value, step in zip(self.values, self.steps)]
                    self.angles.update(v[3:], v[:3], s + us / 1e6)
                    self.tell()


if __name__ == "__main__":
    motion = Motion(sys.argv[1] if len(sys.argv) > 1 else "/dev/shm/re2a-pad-motion")
    while True:
        motion.run(0.5)
        print(f"right {motion.angles.right:8.2f}  front up {motion.angles.nose:7.2f}  {'settled' if motion.angles.settled else ''}", flush=True)
