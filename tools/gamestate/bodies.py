"""Count physics bodies that moved, straight from memory.

Havok keeps each rigid body's transform as four 16-byte vectors: three
rotation columns and a translation. A rotation's columns are unit length and
perpendicular, which almost nothing else in memory is, so scanning a snapshot
for that shape finds every block, ball and prop in the level without a
pointer chain. Two runs that load the same save state have their bodies at
the same addresses, so a tool test can mark the bodies after loading and
count how many moved after the tool was used, against a control run that
only aims.

    python3 bodies.py mark  build/auto2 /tmp/mark.npz   # after loading a state
    python3 bodies.py moved build/auto2 /tmp/mark.npz   # later: prints a count
    python3 bodies.py moving build/auto2                # bodies in motion now

    from bodies import mark, moved
    m = mark(a)                 # a = Automation(...)
    ...use a tool...
    n = moved(a, m)

Needs numpy. This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import sys

import numpy as np

from automation import Automation

UNIT = 1e-3        # tolerance for unit length and perpendicular columns
MAX_COORD = 1000.0  # levels are a few hundred units across at most
MOVE = 0.25         # a body counts as moved past this distance (a block is 1)


def transforms(snapshot):
    """{address: (16,) float64} for every rigid transform in a snapshot."""
    out = {}
    for base, buf in snapshot.items():
        for shift in range(0, 64, 16):
            n = (len(buf) - shift) // 64
            v = np.frombuffer(buf, dtype=">f4", count=n * 16, offset=shift)
            with np.errstate(all="ignore"):
                v = v.astype(np.float64).reshape(n, 16)
                c0, c1, c2, t = v[:, 0:3], v[:, 4:7], v[:, 8:11], v[:, 12:15]
                ok = (
                    (np.abs((c0 * c0).sum(1) - 1) < UNIT)
                    & (np.abs((c1 * c1).sum(1) - 1) < UNIT)
                    & (np.abs((c2 * c2).sum(1) - 1) < UNIT)
                    & (np.abs((c0 * c1).sum(1)) < UNIT)
                    & (np.abs((c0 * c2).sum(1)) < UNIT)
                    & (np.abs((c1 * c2).sum(1)) < UNIT)
                    & (np.abs(t).max(1) < MAX_COORD)
                    & (np.abs(t).sum(1) > 0.01)  # skip bare identity matrices
                )
            for i in np.flatnonzero(ok):
                out[base + shift + i * 64] = v[i].copy()
    return out


def mark(auto, settle=0.5):
    """Addresses and positions of the bodies at rest: transforms that do not
    change at all over `settle` seconds. Animated characters, the camera and
    swinging props are left out, so only what the player knocks over counts."""
    t0 = transforms(auto.snapshot())
    auto.wait(settle)
    t1 = transforms(auto.snapshot())
    keys = sorted(k for k in t0 if k in t1 and np.array_equal(t0[k], t1[k]))
    addrs = np.array(keys, dtype=np.uint64)
    pos = np.array([t1[k][12:15] for k in keys]).reshape(-1, 3)
    return {"addrs": addrs, "pos": pos}


def displacements(auto, m):
    """Distance each marked body has moved; NaN where it is no longer a transform."""
    t = transforms(auto.snapshot())
    d = np.full(len(m["addrs"]), np.nan)
    for i, k in enumerate(m["addrs"].tolist()):
        if k in t:
            d[i] = np.linalg.norm(t[k][12:15] - m["pos"][i])
    return d


def moved(auto, m, threshold=MOVE):
    """How many marked bodies moved more than threshold (or stopped being bodies)."""
    d = displacements(auto, m)
    return int(np.count_nonzero(np.isnan(d) | (d > threshold)))


def moving(auto, interval=0.5):
    """How many transforms change over `interval` seconds: bodies in motion
    right now, including animated ones (a spinning wheel, a walking character)."""
    t0 = transforms(auto.snapshot())
    auto.wait(interval)
    t1 = transforms(auto.snapshot())
    return sum(1 for k in t0 if k in t1 and not np.array_equal(t0[k], t1[k]))


def _main(argv):
    if len(argv) == 3 and argv[1] == "moving":
        print(moving(Automation(argv[2])))
        return 0
    if len(argv) != 4 or argv[1] not in ("mark", "moved"):
        print("usage: bodies.py mark|moved AUTOMATION_DIR MARK_FILE\n"
              "       bodies.py moving AUTOMATION_DIR", file=sys.stderr)
        return 2
    a = Automation(argv[2])
    if argv[1] == "mark":
        m = mark(a)
        np.savez(argv[3], **m)
        print(len(m["addrs"]))
    else:
        with np.load(argv[3]) as f:
            print(moved(a, {"addrs": f["addrs"], "pos": f["pos"]}))
    return 0


if __name__ == "__main__":
    sys.exit(_main(sys.argv))
