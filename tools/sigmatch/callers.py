#!/usr/bin/env python3
"""List the functions that call a given address in a DOL.

    callers.py main.dol 0x803FC604 [symbols.map]

Prints each `bl` site and, when a symbols map is given, the nearest named
symbol at or before the call site (the likely enclosing function).
"""
import bisect
import struct
import sys


def text_sections(dol):
    offs = struct.unpack(">7I", dol[0:28])
    addrs = struct.unpack(">7I", dol[0x48:0x64])
    sizes = struct.unpack(">7I", dol[0x90:0xAC])
    return [(o, a, s) for o, a, s in zip(offs, addrs, sizes) if s]


def main():
    dol = open(sys.argv[1], "rb").read()
    target = int(sys.argv[2], 16)
    names = []
    if len(sys.argv) > 3:
        for line in open(sys.argv[3]):
            code = line.split("#", 1)[0].split()       # "addr size name  # note" or "addr size name"
            if len(code) >= 3:
                names.append((int(code[0], 16), code[2]))
        names.sort()
    keys = [a for a, _ in names]
    for off, addr, size in text_sections(dol):
        for o in range(0, size, 4):
            ins = struct.unpack_from(">I", dol, off + o)[0]
            if ins & 0xFC000003 != 0x48000001:
                continue
            disp = ins & 0x03FFFFFC
            if disp & 0x02000000:
                disp -= 0x04000000
            site = addr + o
            if (site + disp) & 0xFFFFFFFF != target:
                continue
            i = bisect.bisect_right(keys, site) - 1
            near = f"  (after {names[i][1]} @ {names[i][0]:08X})" if i >= 0 else ""
            print(f"{site:08X}{near}")


if __name__ == "__main__":
    main()
