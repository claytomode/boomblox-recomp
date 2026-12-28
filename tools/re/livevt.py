#!/usr/bin/env python3
"""Count live objects per vtable in a running game (checks tools/re/classes.py).

    build/venv/bin/python tools/re/livevt.py build/classes/classes.tsv STATE.sav [STATE.sav ...]

Starts a hidden, muted test copy (tools/test/harness.py), loads each save state,
takes a memory snapshot and counts the aligned words equal to each vtable
address in classes.tsv. An object starts with its vtable pointer, so the count
is the number of live objects of that class (plus any stray pointers to the
vtable, so read small counts as "at least one"). Prints one block per state.
Save states are in build/test-cache/<module>/ after a test run.
"""
import collections
import os
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, "tools", "test"), os.path.join(ROOT, "tools", "gamestate")]

import numpy as np  # noqa: E402
from harness import Game  # noqa: E402


def main():
    table, states = sys.argv[1], sys.argv[2:]
    rows = [l.rstrip("\n").split("\t") for l in open(table)][1:]
    vt = {int(r[0], 16): r for r in rows}
    keys = np.array(sorted(vt), dtype=np.uint32)
    with tempfile.TemporaryDirectory() as work, Game.start(work) as g:
        for st in states:
            g.a.load_state(os.path.abspath(st))
            time.sleep(3)
            cnt = collections.Counter()
            for data in g.a.snapshot().values():
                arr = np.frombuffer(data[: len(data) // 4 * 4], dtype=">u4").astype(np.uint32)
                hits = arr[np.isin(arr, keys)]
                u, c = np.unique(hits, return_counts=True)
                for a, n in zip(u, c):
                    cnt[int(a)] += int(n)
            print(f"== {os.path.basename(st)}: {len(cnt)} vtables live, {sum(cnt.values())} objects")
            for a, n in cnt.most_common():
                r = vt[a]
                print(f"{a:08X}\t{n}\t{r[2] or '-'}\t{r[3]}")


if __name__ == "__main__":
    main()
