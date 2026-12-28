#!/usr/bin/env python3
"""Small reverse-engineering helpers for a GameCube/Wii DOL (needs capstone).

    dol.py dis  main.dol 0x80123450 [count] [--map symbols.map]
    dol.py xref main.dol 0x80588FF0 [--map symbols.map]
    dol.py func main.dol 0x80123450 [--map symbols.map]   # disassemble to blr

xref finds code that builds an address with lis/addi (or lis/ori, or
lis + load/store displacement), r13/r2 small-data references (addi or a
load/store off r13 = 0x805E9100 or r2 = 0x805ED800, the RBKE69 values), and
direct branches to it (bl, b and conditional branches).
"""
import argparse
import bisect
import struct

import capstone


class Dol:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        d = self.data
        offs = struct.unpack(">18I", d[0:72])
        addrs = struct.unpack(">18I", d[72:144])
        sizes = struct.unpack(">18I", d[144:216])
        self.sections = [(o, a, s, i < 7) for i, (o, a, s) in enumerate(zip(offs, addrs, sizes)) if s]
        self.text = [(o, a, s) for o, a, s, t in self.sections if t]

    def read(self, addr, n):
        for o, a, s, _ in self.sections:
            if a <= addr < a + s:                  # stop at the section's end
                return self.data[o + addr - a : o + min(addr - a + n, s)]
        return None

    def u32(self, addr):
        b = self.read(addr, 4)
        return struct.unpack(">I", b)[0] if b and len(b) == 4 else None


class Symbols:
    def __init__(self, path):
        self.rows = []
        if path:
            for line in open(path):
                line = line.split("#", 1)[0].strip()   # symbols/RBKE69.txt comments
                if not line:
                    continue
                a, s, n = line.split(None, 2)
                self.rows.append((int(a, 16), int(s, 16), n.split("\t")[0].strip()))
        self.rows.sort()
        self.keys = [r[0] for r in self.rows]

    def name(self, addr):
        i = bisect.bisect_right(self.keys, addr) - 1
        if i >= 0:
            a, s, n = self.rows[i]
            if addr == a:
                return n
            if s and addr < a + s:
                return f"{n}+0x{addr - a:X}"
        return None


def disasm(dol, syms, addr, count, stop_at_blr=False):
    md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
    for k in range(count):
        a = addr + 4 * k
        raw = dol.read(a, 4)
        if not raw or len(raw) < 4:
            break
        ins = next(md.disasm(raw, a), None)
        text = f"{ins.mnemonic:8s} {ins.op_str}" if ins else f".word    0x{struct.unpack('>I', raw)[0]:08X}"
        word = struct.unpack(">I", raw)[0]
        note = ""
        if word & 0xFC000000 == 0x48000000:
            disp = word & 0x03FFFFFC
            if disp & 0x02000000:
                disp -= 0x04000000
            target = (a + disp) & 0xFFFFFFFF if not word & 2 else disp & 0xFFFFFFFF
            n = syms.name(target)
            note = f"  ; -> {n}" if n else ""
        label = syms.name(a)
        if label and "+" not in label:
            print(f"\n{label}:")
        print(f"{a:08X}  {word:08X}  {text}{note}")
        if stop_at_blr and word == 0x4E800020:
            break


SDA_BASE = {13: 0x805E9100, 2: 0x805ED800}   # r13 and r2 in RBKE69
MEM_OPS = (32, 34, 36, 38, 40, 42, 44, 48, 50, 52, 54)


def xref(dol, target):
    """Yield (site, how) for code that forms, loads or branches to `target`."""
    for off, base, size in dol.text:
        hi = {}
        for o in range(0, size, 4):
            a = base + o
            w = struct.unpack_from(">I", dol.data, off + o)[0]
            op = w >> 26
            rd, ra, imm = (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
            simm = imm - 0x10000 if imm & 0x8000 else imm
            if op == 18:                      # b / bl / ba / bla
                li = w & 0x3FFFFFC
                if li & 0x2000000:
                    li -= 0x4000000
                if ((li if w & 2 else a + li) & 0xFFFFFFFF) == target:
                    yield a, "bl" if w & 1 else "b"
            elif op == 16:                    # bc
                bd = w & 0xFFFC
                if bd & 0x8000:
                    bd -= 0x10000
                if ((bd if w & 2 else a + bd) & 0xFFFFFFFF) == target:
                    yield a, "bcl" if w & 1 else "bc"
            if ra in SDA_BASE and (op == 14 or op in MEM_OPS):
                if (SDA_BASE[ra] + simm) & 0xFFFFFFFF == target:
                    yield a, "r%d small data" % ra
                continue
            if op == 15 and ra == 0:          # lis rd, imm
                hi[rd] = (imm << 16) & 0xFFFFFFFF
                continue
            if op == 14 and ra and ra in hi:  # addi rd, ra, simm (ra = 0 is li, not r0)
                if (hi[ra] + simm) & 0xFFFFFFFF == target:
                    yield a, "lis+addi"
            elif op == 24 and rd in hi:       # ori rA, rS, UIMM: the source rS is PPC bits 6-10
                if (hi[rd] | imm) & 0xFFFFFFFF == target:
                    yield a, "lis+ori"
            elif op in MEM_OPS and ra and ra in hi:  # loads/stores (ra = 0 means no base)
                if (hi[ra] + simm) & 0xFFFFFFFF == target:
                    yield a, "lis+mem"
            if w == 0x4E800020:               # blr: forget register state
                hi = {}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("cmd", choices=["dis", "xref", "func"])
    p.add_argument("dol")
    p.add_argument("addr")
    p.add_argument("count", nargs="?", type=int, default=40)
    p.add_argument("--map")
    args = p.parse_args()
    dol, syms = Dol(args.dol), Symbols(args.map)
    addr = int(args.addr, 16)
    if args.cmd == "dis":
        disasm(dol, syms, addr, args.count)
    elif args.cmd == "func":
        disasm(dol, syms, addr, 4000, stop_at_blr=True)
    else:
        for site, how in xref(dol, addr):
            n = syms.name(site)
            print(f"{site:08X}  {how}" + (f"  in {n}" if n else ""))


if __name__ == "__main__":
    main()
