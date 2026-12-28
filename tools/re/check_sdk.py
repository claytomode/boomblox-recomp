#!/usr/bin/env python3
"""Check mods/sdk/boomblox.h against symbols/RBKE69.txt.

    python3 tools/re/check_sdk.py [mods/sdk/boomblox.h] [symbols/RBKE69.txt]

Every address define in the header carries a "sym:" comment naming its
symbol. The check fails when that name is missing from the symbols file, sits
at a different address, or when the header tags an item [V] that the symbols
file only has as I. Exits 1 on any mismatch.
"""
import re
import sys


def main():
    header = sys.argv[1] if len(sys.argv) > 1 else "mods/sdk/boomblox.h"
    symfile = sys.argv[2] if len(sys.argv) > 2 else "symbols/RBKE69.txt"
    by_name = {}
    for line in open(symfile):
        if not line.strip() or line.startswith("#"):
            continue
        code, _, note = line.partition("#")
        addr, _size, name = code.split()[:3]
        tag = note.split()[0] if note.split() else ""
        by_name.setdefault(name, []).append((int(addr, 16), tag))
    rx = re.compile(r"#define\s+(BB_\w+)\s+0x([0-9A-Fa-f]+)u?\s*/\*\s*sym:\s*(\S+)\s*(\[[VI]\])?")
    bad = n = 0
    for lineno, line in enumerate(open(header), 1):
        m = rx.search(line)
        if not m:
            if re.search(r"#define\s+BB_\w+\s+0x80[0-9A-Fa-f]{6}", line):
                print(f"{header}:{lineno}: address without a sym: comment")
                bad += 1
            continue
        n += 1
        macro, addr, name, tag = m.group(1), int(m.group(2), 16), m.group(3), m.group(4)
        if name not in by_name:
            print(f"{header}:{lineno}: {macro}: {name} is not in {symfile}")
            bad += 1
            continue
        if len(by_name[name]) > 1:
            print(f"{header}:{lineno}: {macro}: {name} names {len(by_name[name])} addresses "
                  f"in {symfile}; give the SDK item a unique symbol")
            bad += 1
            continue
        want, symtag = by_name[name][0]
        if want != addr:
            print(f"{header}:{lineno}: {macro} = {addr:08X}, but {symfile} has {name} at {want:08X}")
            bad += 1
        if tag == "[V]" and symtag != "V":
            print(f"{header}:{lineno}: {macro} is tagged [V] but {name} is {symtag or 'untagged'} in {symfile}")
            bad += 1
    print(f"{n} addresses checked, {bad} problems")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
