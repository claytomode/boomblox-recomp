#!/usr/bin/env python3
"""imgstat.py IMAGE.png X0 Y0 X1 Y1: print the mean R G B of a box (640x368
screenshot pixels) and its spread between channels. tools-smoke.sh uses it
to tell when the grey cheat keyboard is on screen."""
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from imgdiff import load  # noqa: E402


def main():
    rows, width = load(sys.argv[1])
    scale = width / 640.0
    x0, y0, x1, y1 = (int(float(v) * scale) for v in sys.argv[2:6])
    sums = [0, 0, 0]
    n = 0
    for y in range(y0, min(y1, len(rows))):
        r = rows[y]
        for x in range(x0, min(x1, len(r) // 3)):
            b, g, rr = r[3 * x], r[3 * x + 1], r[3 * x + 2]  # BMP is BGR
            sums[0] += rr
            sums[1] += g
            sums[2] += b
            n += 1
    mean = [s / max(n, 1) for s in sums]
    print(f"{mean[0]:.0f} {mean[1]:.0f} {mean[2]:.0f} {max(mean) - min(mean):.0f}")


if __name__ == "__main__":
    main()
