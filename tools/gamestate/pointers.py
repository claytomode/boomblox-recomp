"""Pointer scan: find chains from the game's static data to a heap address,
so a value can be found again after a restart or a level load.

A chain is (static_address, [off1, off2, ...]) meaning
    p = u32(static_address); p = u32(p + off1); ...; value at p + offN
(the last offset is applied without a final dereference).

    python3 pointers.py build/auto2 0x9055AE30 --depth 2 --max-offset 0x400

Needs numpy. This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import argparse
import sys

import numpy as np

from automation import MEM1, MEM2, Automation

# Static data and bss of main.dol (RBKE69): everything a chain may start from.
STATIC = (0x80556480, 0x805E8470)


class Memory:
    def __init__(self, snap):
        self.regions = []
        for base, data in sorted(snap.items()):
            words = np.frombuffer(data[: len(data) // 4 * 4], dtype=">u4").astype(np.uint32)
            self.regions.append((base, words))

    def u32(self, addr):
        for base, words in self.regions:
            i = (addr - base) >> 2
            if base <= addr and i < len(words) and addr % 4 == 0:
                return int(words[i])
        return None

    def referrers(self, lo, hi):
        """Addresses of words whose value lies in [lo, hi]."""
        out = []
        for base, words in self.regions:
            idx = np.nonzero((words >= lo) & (words <= hi))[0]
            out.extend((base + 4 * int(i), int(words[i])) for i in idx)
        return out


def scan(mem, target, depth, max_offset):
    """Return chains (static_address, offsets) that end at target."""
    chains = []
    frontier = [(target, [])]  # (address to reach, offsets after it)
    for _ in range(depth):
        nxt = []
        for addr, tail in frontier:
            for where, value in mem.referrers(max(addr - max_offset, 0x80000000), addr):
                offs = [addr - value] + tail
                if STATIC[0] <= where < STATIC[1]:
                    chains.append((where, offs))
                else:
                    nxt.append((where, offs))
        # Keep the frontier manageable: heap objects pointed to by many
        # places are explored once per address.
        seen = {}
        for addr, offs in nxt:
            seen.setdefault(addr, offs)
        frontier = list(seen.items())[:20000]
    return chains


def resolve(read_u32, static_address, offsets):
    p = read_u32(static_address)
    for off in offsets[:-1]:
        if not p:
            return None
        p = read_u32(p + off)
    return None if not p else p + offsets[-1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("autodir")
    ap.add_argument("target", type=lambda s: int(s, 0))
    ap.add_argument("--depth", type=int, default=2)
    ap.add_argument("--max-offset", type=lambda s: int(s, 0), default=0x400)
    args = ap.parse_args()
    auto = Automation(args.autodir)
    mem = Memory(auto.snapshot())
    chains = scan(mem, args.target, args.depth, args.max_offset)
    chains.sort(key=lambda c: (len(c[1]), sum(c[1])))
    for where, offs in chains[:60]:
        print("0x%08X %s" % (where, " ".join("+0x%X" % o for o in offs)))
    print("%d chains" % len(chains), file=sys.stderr)


if __name__ == "__main__":
    main()
