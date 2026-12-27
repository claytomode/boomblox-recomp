#!/usr/bin/env python3
"""imgdiff.py A.png B.png [X0 Y0 X1 Y1]: print the percentage of pixels that differ clearly
(summed RGB difference above 90) between two screenshots, compared as 160 px
wide thumbnails. The optional box (in 640x368 screenshot pixels) limits the
comparison to that area, which keeps the animated sky out. Uses macOS sips to decode, so it needs no Python packages.

Used to compare a tool run with a control run that only aims: idle animation
and particles give a low baseline, a block or character that moved gives more.
"""
import os
import struct
import subprocess
import sys
import tempfile

THRESHOLD = 60
W = 160


def load(path):
    if not os.path.isfile(path):
        sys.exit(f"imgdiff: no such file: {path}")
    fd, tmp = tempfile.mkstemp(suffix=".bmp")
    os.close(fd)
    try:
        subprocess.run(["sips", "-s", "format", "bmp", "-Z", "160", path, "--out", tmp],
                       capture_output=True, check=True)
        data = open(tmp, "rb").read()
    finally:
        os.remove(tmp)
    if len(data) < 54:
        sys.exit(f"imgdiff: could not decode {path}")
    offset = struct.unpack("<I", data[10:14])[0]
    width, height = struct.unpack("<ii", data[18:26])
    row = (width * 3 + 3) // 4 * 4
    pix = data[offset:]
    rows = [pix[r * row:r * row + width * 3] for r in range(abs(height))]
    if height > 0:  # bottom-up BMP
        rows.reverse()
    return rows, width


def main():
    (ra, wa), (rb, _) = load(sys.argv[1]), load(sys.argv[2])
    scale = wa / 640.0
    box = [int(float(v) * scale) for v in sys.argv[3:7]] or [0, 0, wa, len(ra)]
    x0, y0, x1, y1 = box
    y1 = min(y1, len(ra), len(rb))
    total = changed = 0
    for y in range(y0, y1):
        a, b = ra[y], rb[y]
        for x in range(x0, min(x1, len(a) // 3, len(b) // 3)):
            i = 3 * x
            total += 1
            if abs(a[i] - b[i]) + abs(a[i + 1] - b[i + 1]) + abs(a[i + 2] - b[i + 2]) > THRESHOLD:
                changed += 1
    print(f"{100.0 * changed / max(total, 1):.1f}")


if __name__ == "__main__":
    main()
