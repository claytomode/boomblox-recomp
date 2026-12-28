#!/usr/bin/env python3
"""Convert symbols/RBKE69.txt to a decomp-toolkit symbols.txt.

    symbols2dtk.py symbols/RBKE69.txt [--rename renames.txt] > symbols.txt

Sections come from the RBKE69 section table (docs/binary-map.md). A name that
occurs twice gets an _ADDR suffix. --rename takes "ADDR NAME" lines that override
the name (used to give test functions their CodeWarrior-mangled names, which the
compiled objects must share for objdiff to pair them).
"""
import argparse
import re

SECTIONS = [  # (name, start, end, is_code)
    (".init", 0x80004000, 0x800068D4, True),
    ("extab", 0x800068E0, 0x800081B0, False),
    ("extabindex", 0x800081C0, 0x80008714, False),
    (".text", 0x80008720, 0x80556478, True),
    (".ctors", 0x80556480, 0x80556604, False),
    (".dtors", 0x80556620, 0x8055662C, False),
    (".rodata", 0x80556640, 0x8056E190, False),
    (".data", 0x8056E200, 0x805E10FC, False),
    (".sdata", 0x805E1100, 0x805E3C94, False),
    (".sbss", 0x805E3D00, 0x805E57EC, False),
    (".sdata2", 0x805E5800, 0x805E8458, False),
    (".sbss2", 0x805E8460, 0x805E8470, False),
    (".bss", 0x805E8480, 0x806E4344, False),
]


def section_of(addr):
    for name, lo, hi, code in SECTIONS:
        if lo <= addr < hi:
            return name, code
    return None, False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("symbols")
    ap.add_argument("--rename")
    ap.add_argument("--sizes", action="store_true", help="keep our [I] sizes (dtk sizes functions itself otherwise)")
    args = ap.parse_args()
    renames = {}
    if args.rename:
        for line in open(args.rename):
            line = line.split("#", 1)[0].split()
            if len(line) == 2:
                renames[int(line[0], 16)] = line[1]
    rows = []
    for line in open(args.symbols):
        body = line.split("#", 1)[0].split()
        if len(body) != 3:
            continue
        rows.append((int(body[0], 16), int(body[1], 16), body[2]))
    counts = {}
    for _, _, n in rows:
        counts[n] = counts.get(n, 0) + 1
    have = {a for a, _, _ in rows}
    rows += [(a, 0, n) for a, n in renames.items() if a not in have]
    seen = set()
    for addr, size, name in sorted(rows):
        sec, code = section_of(addr)
        if sec is None or addr in seen:
            continue  # _SDA_BASE_ and the like sit outside every section
        seen.add(addr)
        name = renames.get(addr, name)
        if counts.get(name, 0) > 1 and addr not in renames:
            name = f"{name}_{addr:08X}"
        name = re.sub(r"[^\w:~<>,.$@]", "_", name)
        kind = "function" if code else "object"
        attrs = [f"type:{kind}"]
        if size and (args.sizes or not code):
            attrs.append(f"size:{size:#X}".replace("0X", "0x"))
        attrs.append("scope:global")
        print(f"{name} = {sec}:{addr:#010X}; // {' '.join(attrs)}".replace(":0X", ":0x"))


if __name__ == "__main__":
    main()
