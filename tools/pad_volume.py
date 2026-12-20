#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Raises the DualSense's own volume, which can rest at 0, while the game runs; then puts the old one back.

pad_volume.py PID, the process that starts the game. The way to the volume is from Haptic Vision (alsa_volume.py), same author. Looks again every few seconds,
because the controller may be plugged in later. Haptic Vision cannot do this itself from inside Proton.
Meanwhile it hands the turning of the pad to the mod, see pad_motion.py: one process for both, as each waits for the launcher's other children.
"""
import ctypes
import os
import signal
import sys
import time

from pad_motion import Motion

MIXER, FULL = 2, 100


class Card:
    def __init__(self):
        self.alsa = ctypes.CDLL("libasound.so.2")
        self.alsa.snd_ctl_elem_value_get_integer.restype = ctypes.c_long
        self.alsa.snd_ctl_elem_value_set_integer.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_long]

    def volume(self, new=None):
        """The volume it had, or None without a controller. With a new one: sets all channels that the control has."""
        alsa, card, value = self.alsa, ctypes.c_void_p(), ctypes.c_void_p()
        if alsa.snd_ctl_open(ctypes.byref(card), b"hw:Controller", 0) < 0: return None
        try:
            alsa.snd_ctl_elem_value_malloc(ctypes.byref(value))
            alsa.snd_ctl_elem_value_set_interface(value, MIXER)
            alsa.snd_ctl_elem_value_set_name(value, b"PCM Playback Volume")
            if alsa.snd_ctl_elem_read(card, value) < 0: return None
            before = alsa.snd_ctl_elem_value_get_integer(value, 0)
            if new is not None and new != before:
                alsa.snd_ctl_elem_value_set_integer(value, 0, new)
                if alsa.snd_ctl_elem_write(card, value) < 0: return None
            return before
        finally:
            if value: alsa.snd_ctl_elem_value_free(value)
            alsa.snd_ctl_close(card)


def game_runs(pid):
    """Does the process still have a child other than this one? Steam's launcher, which takes over the process of the
    launch script, waits for all its children. Waiting for the launcher itself would keep both alive for ever."""
    try:
        children = set()
        for task in os.listdir(f"/proc/{pid}/task"):
            with open(f"/proc/{pid}/task/{task}/children") as f: children |= {int(c) for c in f.read().split()}
    except OSError: return False
    return bool(children - {os.getpid()})


def main():
    pid, card, before = int(sys.argv[1]), Card(), None
    stop = []
    for s in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP): signal.signal(s, lambda *_: stop.append(1))
    started, begun = time.monotonic(), False
    try: motion = Motion(os.path.join(os.path.dirname(os.path.abspath(__file__)), "pad_motion.bin"))
    except OSError: motion = None
    while not stop:
        runs = game_runs(pid)
        begun |= runs
        if not runs and (begun or time.monotonic() - started > 30): break
        now = card.volume()
        if now is not None and now != FULL and card.volume(FULL) is not None and before is None: before = now
        if motion: motion.run(3, stop)
        else: time.sleep(3)
    if before is not None: card.volume(before)


if __name__ == "__main__": main()
