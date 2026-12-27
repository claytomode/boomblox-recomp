"""Find where a value lives in guest memory by comparing snapshots, the way
memory scanners do: start with every aligned address, then keep only those
whose value matches what the game shows after each change.

    from automation import Automation
    from scan import Scan
    s = Scan(Automation("build/auto2"), size=4)
    s.first(0)          # every address that currently holds 0
    ...change the value in game...
    s.next(1)           # keep those that now hold 1
    s.next_changed()    # or: keep those that changed (value unknown)
    print(s.hits())

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import struct

from automation import MEM1, MEM2

_FMT = {1: ">B", 2: ">H", 4: ">I", "f": ">f"}


class Scan:
    def __init__(self, auto, size=4, regions=(MEM1, MEM2)):
        self.auto = auto
        self.size = size
        self.width = 4 if size == "f" else size
        self.fmt = _FMT[size]
        self.regions = regions
        self.cands = None  # {address: last value}
        self.last = None

    def _values(self, snap):
        """Yield (address, value) for every aligned address in the snapshot."""
        w = self.width
        for base, data in snap.items():
            for (v,), off in zip(struct.iter_unpack(self.fmt, data[: len(data) // w * w]),
                                 range(0, len(data), w)):
                yield base + off, v

    def _snap(self):
        snap = {}
        for base, size in self.regions:
            snap[base] = self.auto.read(base, size)
        self.last = snap
        return snap

    def _read(self, addr):
        for base, data in self.last.items():
            if base <= addr < base + len(data):
                return struct.unpack_from(self.fmt, data, addr - base)[0]
        return None

    def first(self, value=None):
        """Start a scan: all addresses (or those equal to value)."""
        snap = self._snap()
        if value is None:
            self.cands = dict(self._values(snap))
        elif self.size == "f":
            self.cands = {a: v for a, v in self._values(snap) if abs(v - value) < 1e-4}
        else:
            self.cands = {a: v for a, v in self._values(snap) if v == value}
        return len(self.cands)

    def _filter(self, keep):
        self._snap()
        out = {}
        for a, old in self.cands.items():
            new = self._read(a)
            if new is not None and keep(old, new):
                out[a] = new
        self.cands = out
        return len(out)

    def next(self, value):
        if self.size == "f":
            return self._filter(lambda o, n: abs(n - value) < 1e-4)
        return self._filter(lambda o, n: n == value)

    def next_changed(self):
        return self._filter(lambda o, n: n != o)

    def next_unchanged(self):
        return self._filter(lambda o, n: n == o)

    def next_increased(self):
        return self._filter(lambda o, n: n > o)

    def hits(self, limit=40):
        return [(hex(a), v) for a, v in list(self.cands.items())[:limit]]
