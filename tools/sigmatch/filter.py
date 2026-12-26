#!/usr/bin/env python3
"""Filter raw sigmatch output down to matches worth trusting.

    filter.py raw.map > symbols.map

Dolphin signatures only hash opcodes, so short functions (getters, stubs)
collide with each other across unrelated libraries. Keep a match when it is
long enough to be distinctive, or when it is reasonably long and comes from a
library Boom Blox is known to link (Wii SDK, Metrowerks runtime). Names that
match at many addresses are collisions, not real functions, and are dropped.
"""
import collections
import sys

# Revolution (Wii) SDK, Metrowerks runtime and NintendoWare home button menu.
TRUSTED_LIBS = {
    "ai.a", "arc.a", "ax.a", "axfx.a", "base.a", "bte.a", "card.a", "db.a",
    "dsp.a", "dvd.a", "esp.a", "euart.a", "exi.a", "fs.a", "gx.a", "ipc.a",
    "kpad.a", "mem.a", "mtx.a", "nand.a", "net.a", "os.a", "pad.a", "sc.a",
    "si.a", "tpl.a", "usb.a", "vf.a", "vi.a", "wenc.a", "wpad.a", "wud.a",
    "homebuttonLib.a", "Runtime.PPCEABI.H.a", "MSL_C.PPCEABI.bare.H.a",
    "MSL_C++.PPCEABI.bare.H.a", "TRK_Hollywood_Revolution.a",
}
MIN_TRUSTED = 32
MIN_ANY = 128
MAX_ADDRESSES_PER_NAME = 3


def main() -> None:
    rows = []
    for line in open(sys.argv[1], encoding="latin-1"):
        head, _, origin = line.rstrip("\n").partition("\t")
        address, size, name = head.split(" ", 2)
        library = origin.split(" ")[0] if origin else ""
        rows.append((int(address, 16), int(size, 16), name.strip(), library))

    per_name = collections.Counter(name for _, _, name, _ in rows)
    for address, size, name, library in rows:
        if per_name[name] > MAX_ADDRESSES_PER_NAME:
            continue
        if size < MIN_ANY and not (library in TRUSTED_LIBS and size >= MIN_TRUSTED):
            continue
        # One token per name: DolRecomp splits map lines on whitespace.
        symbol = name.split("(")[0].replace(" ", "_")
        print(f"{address:08X} {size:08X} {symbol}")


if __name__ == "__main__":
    main()
