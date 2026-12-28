#!/usr/bin/env python3
"""Decomp feasibility spike driver (docs/decomp-feasibility.md).

    python3 tools/decomp/spike.py fetch      # dtk, objdiff-cli, wibo, compilers; patched DOL copy
    python3 tools/decomp/spike.py setup      # dtk split of main.dol with our symbols, test units
    python3 tools/decomp/spike.py verify     # relink the split and compare with the DOL
    python3 tools/decomp/spike.py match      # compile the test C++ with each candidate, objdiff it
    python3 tools/decomp/spike.py show ADDR OBJ   # objdiff rows for one test function

Everything that comes from the game or the toolchain lives in build/decomp (git-ignored):
the header-patched DOL copy, dtk, objdiff-cli, wibo, the compilers and the split objects.
The repo holds only this script, the dtk config, our symbol names and the hand-written
test C++ (tools/decomp/config, tools/decomp/src). wibo on Apple silicon needs Rosetta 2.
"""
import json
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
B = ROOT / "build" / "decomp"
T = B / "tools"
DTK, OBJDIFF, WIBO = T / "dtk", T / "objdiff-cli", T / "wibo"
CFG = B / "cfg"
REPO_CFG = ROOT / "tools" / "decomp" / "config"
REPO_SRC = ROOT / "tools" / "decomp" / "src"

DTK_TAG, OBJDIFF_TAG, WIBO_TAG = "v1.9.1", "v3.8.3", "1.3.0"
COMPILERS_URL = "https://files.decomp.dev/compilers_20251118.zip"
DOL_SHA1 = "0e5881d55e484f7c17e3cb0c87d7dda88a58fae8"

# Test functions: address -> (unit name, source file). Names come from cfg/spike_renames.txt.
TESTS = {
    0x800F9A18: "spike", 0x80014738: "spike", 0x800B9B50: "spike", 0x8013D7E0: "spike",
    0x8013D808: "spike", 0x80040958: "spike", 0x80156388: "spike", 0x8015A420: "spike",
    0x801595D0: "spike", 0x80158788: "spike", 0x80158854: "spike", 0x80158ACC: "spike",
    0x801629DC: "spike", 0x80162230: "spike", 0x80162830: "spike",
    0x8003B63C: "eastl_spike", 0x8004C290: "eastl_spike",
    0x8015969C: "spike", 0x8015EA70: "spike",   # round 2: medium functions
    0x8015A524: "spike", 0x800D0F04: "spike",
}

BASE_FLAGS = ["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int",
              "-fp", "hardware", "-Cpp_exceptions", "off", "-RTTI", "off"]


def run(cmd, **kw):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True, **kw)


def fetch():
    """Download the tools into build/decomp and make the header-patched DOL copy."""
    import hashlib
    import platform
    import zipfile
    T.mkdir(parents=True, exist_ok=True)
    arch = "arm64" if platform.machine() == "arm64" else "x86_64"
    osname = "macos" if sys.platform == "darwin" else "linux"
    gets = [("encounter/decomp-toolkit", DTK_TAG, f"dtk-{osname}-{arch}", DTK),
            ("encounter/objdiff", OBJDIFF_TAG, f"objdiff-cli-{osname}-{arch}", OBJDIFF),
            ("decompals/wibo", WIBO_TAG, "wibo-macos" if osname == "macos" else "wibo-x86_64", WIBO)]
    for repo, tag, asset, dest in gets:
        if not dest.exists():
            url = f"https://github.com/{repo}/releases/download/{tag}/{asset}"
            subprocess.run(["curl", "-sSLfo", str(dest), url], check=True)
            dest.chmod(0o755)
    comp = B / "compilers"
    if not comp.exists():
        z = B / "compilers-dl" / "compilers.zip"
        z.parent.mkdir(exist_ok=True)
        subprocess.run(["curl", "-sSLfo", str(z), COMPILERS_URL], check=True)
        with zipfile.ZipFile(z) as f:
            f.extractall(comp)
    src = ROOT / "orig" / "main.dol"
    d = bytearray(src.read_bytes())
    if hashlib.sha1(d).hexdigest() != DOL_SHA1:
        sys.exit("orig/main.dol is not RBKE69 rev 0")
    assert struct.unpack(">II", d[0xD8:0xE0]) == (0x805E3D00, 0x4770)
    struct.pack_into(">I", d, 0xDC, 0x806E4344 - 0x805E3D00)
    (B / "orig").mkdir(exist_ok=True)
    (B / "orig" / "main.dol").write_bytes(d)
    print("tools in", T, "; patched DOL in", B / "orig")


def renames():
    out = {}
    for line in open(REPO_CFG / "spike_renames.txt"):
        line = line.split("#", 1)[0].split()
        if len(line) == 2:
            out[int(line[0], 16)] = line[1]
    return out


def dtk_split():
    r = run([DTK, "dol", "split", "cfg/config.yml", "out"], cwd=B)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)


def fill_gaps(path):
    """Extend data symbols over the alignment gap before the next one (the GC/1.3.2
    linker fills such gaps with 0x30 bytes, so they must belong to a symbol)."""
    lines = path.read_text().splitlines()
    rx = re.compile(r"^(\S+) = (\.rodata|\.sdata2|\.sdata|\.data):0x([0-9A-F]+); // (.*)$")
    ents = sorted(((i, m) for i, l in enumerate(lines) if (m := rx.match(l))),
                  key=lambda e: int(e[1].group(3), 16))
    for (i, m), (_, m2) in zip(ents, ents[1:]):
        sm = re.search(r"size:0x([0-9A-F]+)", m.group(4))
        if m.group(2) != m2.group(2) or not sm:
            continue
        a, b, sz = int(m.group(3), 16), int(m2.group(3), 16), int(sm.group(1), 16)
        if a + sz < b and b - (a + sz) < 8:
            lines[i] = lines[i].replace(f"size:0x{sm.group(1)}", f"size:0x{b - a:X}")
    path.write_text("\n".join(lines) + "\n")


def func_sizes():
    sizes = {}
    for line in open(CFG / "symbols.txt"):
        m = re.match(r'^(".*?"|\S+) = \.(?:text|init):0x([0-9A-F]+); //.*?size:0x([0-9A-F]+)', line)
        if m:
            sizes[int(m.group(2), 16)] = int(m.group(3), 16)
    return sizes


def setup():
    CFG.mkdir(parents=True, exist_ok=True)
    shutil.copy(REPO_CFG / "config.yml", CFG / "config.yml")
    r = run([sys.executable, ROOT / "tools/decomp/symbols2dtk.py", ROOT / "symbols/RBKE69.txt",
             "--rename", REPO_CFG / "spike_renames.txt"])
    sym = CFG / "symbols.txt"
    # 0x805E3160 is one 4-byte object; dtk would split it at a byte access (0x8033E804)
    sym.write_text(r.stdout + "lbl_805E3160 = .sdata:0x805E3160; // type:object size:0x4\n")
    splits = CFG / "splits.txt"
    header = (REPO_CFG / "splits_header.txt").read_text().rstrip("\n") + "\n"
    splits.write_text(header)
    dtk_split()          # first pass: dtk adds its own symbols and sizes
    fill_gaps(sym)
    sizes = func_sizes()
    units = []
    for addr in sorted(TESTS):
        units.append(f"\nspike/f_{addr:08X}.cpp:\n\t.text       start:0x{addr:08X} end:0x{addr + sizes[addr]:08X}\n")
    splits.write_text(header + "".join(units))
    dtk_split()
    print("split ok:", len(units), "test units")


def verify():
    cfgj = json.load(open(B / "out/config.json"))
    (B / "link.rsp").write_text("\n".join(u["object"] for u in cfgj["units"]) + "\n")
    run([WIBO, B / "compilers/GC/1.3.2/mwldeppc.exe", "-fp", "hardware", "-nodefaults",
         "-lcf", "out/ldscript.lcf", "-map", "main.map", "-o", "main.elf", "@link.rsp"], cwd=B)
    run([DTK, "elf2dol", "main.elf", "main_rebuilt.dol"], cwd=B)
    a = (B / "main_rebuilt.dol").read_bytes()
    b = (B / "orig/main.dol").read_bytes()
    print("rebuilt DOL identical to orig/main.dol (header-patched copy):", a == b)


DOL = None


def dol_read(addr, n):
    global DOL
    if DOL is None:
        d = (B / "orig/main.dol").read_bytes()
        offs, addrs, sizes = (struct.unpack(">18I", d[i:i + 72]) for i in (0, 72, 144))
        DOL = (d, [(o, a, s) for o, a, s in zip(offs, addrs, sizes) if s])
    d, secs = DOL
    for o, a, s in secs:
        if a <= addr < a + s:
            return d[o + addr - a:o + addr - a + n]
    return b""


def literals(obj):
    """Local literal objects (@N, @STRING@...) of a compiled object: name -> bytes."""
    s = obj.with_suffix(".s")
    run([DTK, "elf", "disasm", obj, s])
    out, cur, buf = {}, None, b""
    for line in s.read_text().splitlines():
        line = line.strip()
        m = re.match(r'^\.obj (?:"([^"]+)"|([^,\s]+)),', line)
        if m:
            cur, buf = m.group(1) or m.group(2), b""
        elif cur and line.startswith(".endobj"):
            out[cur], cur = buf, None
        elif cur:
            for v in re.findall(r"\.(?:4byte|byte|2byte) (0x[0-9A-Fa-f]+)", line):
                n = {"4": 4, "2": 2}.get(line[1], 1)
                buf += int(v, 16).to_bytes(n, "big")
            m = re.match(r'^\.(string|asciz) "(.*)"$', line)
            if m:
                buf += m.group(2).encode().decode("unicode_escape").encode("latin1") + b"\0"
    return out


CONST_SECTIONS = [(0x80556640, 0x8056E1A0), (0x805E5800, 0x805E8460)]   # .rodata, .sdata2
DATA_SECTION = (0x8056E200, 0x805E1100)                                  # .data (strings)


def normalize(text, lits, size_hint, string_ok=False):
    """Replace literal symbols by their bytes so pool-label differences compare equal.
    A target label only counts as a literal if it is in .rodata/.sdata2, or in .data when
    our side is a string literal; anything else stays a name and so stays a difference."""
    def tgt(m):
        addr = int(m.group(1), 16) + (int(m.group(2)[1:], 16) if m.group(2) else 0)
        const = any(lo <= addr < hi for lo, hi in CONST_SECTIONS)
        string = string_ok and DATA_SECTION[0] <= addr < DATA_SECTION[1]
        if not (const or string):
            return m.group(0)
        n = max(len(v) for v in lits.values()) if lits else 4
        return "<" + dol_read(addr, size_hint or n).hex() + ">"
    def base(m):
        return "<" + lits.get(m.group(1), b"?").hex() + ">"
    text = re.sub(r"lbl_([0-9A-F]{8})(\+0x[0-9A-Fa-f]+)?", tgt, text)
    return re.sub(r'"?(@STRING@[^@"]*|@\d+)"?(?=@)', base, text)


def objdiff_match(target, base, symbol, lits=None, addr=None):
    """Return (objdiff percent, verdict). verdict is 'match' when every differing row is
    a literal load whose value in the DOL equals ours, 'diff' otherwise."""
    r = run([OBJDIFF, "diff", "-1", target, "-2", base, symbol, "-o", "-", "--format", "json"])
    if r.returncode:
        return None, "objdiff failed"
    j = json.loads(r.stdout)
    rows = []
    pct = None
    for side in ("left", "right"):
        sym = next((s for s in j.get(side, {}).get("symbols", []) if s.get("name") == symbol), None)
        if sym is None:
            return None, "symbol missing"
        if side == "left":
            pct = sym.get("match_percent")
        rows.append(sym.get("instructions", []))
    if len(rows[0]) != len(rows[1]):
        return pct, "diff"
    verdict, deltas = "match", set()
    for lrow, rrow in zip(*rows):
        if not (lrow.get("diff_kind") or rrow.get("diff_kind")):
            continue
        lt = lrow.get("instruction", {}).get("formatted", "")
        rt = rrow.get("instruction", {}).get("formatted", "")
        if lrow.get("diff_kind") != "DIFF_ARG_MISMATCH":
            return pct, "diff"
        if lits:
            m = re.search(r'"?(@STRING@[^@"]*|@\d+)"?(?=@)', rt)
            n = len(lits.get(m.group(1), b"")) if m else 4
            if normalize(lt, lits, n, "@STRING@" in rt) == normalize(rt, lits, n):
                continue
        ctx = tu_context_row(lt, rt, deltas)
        if not ctx:
            return pct, "diff"
        verdict = "ctx"
    if len(deltas) > 1:
        return pct, "diff"
    if verdict == "ctx" and addr is not None and ctx_problems(base, symbol, addr):
        return pct, "ctx rejected"
    return pct, verdict


DATA_LABEL = re.compile(r"\b(?:lbl|jumptable)_([0-9A-F]{8})(?:\+0x[0-9A-Fa-f]+)?")
OUR_DATA = re.compile(r'(?:\.\.\.data\.\d+|"?@\d+"?)(?:\+0x[0-9A-Fa-f]+)?')
ADDI = re.compile(r"^addi (r\d+), (r\d+), (-?0x[0-9a-fA-F]+)$")


def tu_context_row(lt, rt, deltas):
    """True when a row differs only in what the rest of the TU decides: the .data symbol
    a string or jump table is addressed from, or an addi offset into that .data (all such
    offsets in a function must shift by the same amount, collected in deltas)."""
    if lt == rt:
        return True   # objdiff flags e.g. the lwzx of a jump table without a text change
    def in_data(m):
        return DATA_SECTION[0] <= int(m.group(1), 16) < DATA_SECTION[1]
    tl = DATA_LABEL.sub(lambda m: "<DATA>" if in_data(m) else m.group(0), lt)
    tr = OUR_DATA.sub("<DATA>", rt)
    if tl == tr and "<DATA>" in tl:
        return True
    ml, mr = ADDI.match(lt), ADDI.match(rt)
    if ml and mr and ml.group(1, 2) == mr.group(1, 2):
        deltas.add(int(ml.group(3), 16) - int(mr.group(3), 16))
        return True
    return False


CANDIDATES = ["GC/3.0a3", "GC/3.0a5", "GC/3.0a5.2", "Wii/1.0RC1", "Wii/1.0a", "Wii/0x4201_127",
              "Wii/1.0", "Wii/1.1", "Wii/1.3", "Wii/1.5", "Wii/1.6", "Wii/1.7"]
FLAGSETS = {
    "O4p-inl_off": ["-O4,p", "-inline", "off"],
    "O4p-inl_auto": ["-O4,p", "-inline", "auto"],
    "O2-inl_on": ["-O2", "-inline", "on"],
    "O4p-inl_off-strpool": ["-O4,p", "-inline", "off", "-str", "reuse,pool,readonly"],
    "O4p-inl_off-fpc_off": ["-O4,p", "-inline", "off", "-fp_contract", "off"],
    "O4p-inl_off-fpc_on": ["-O4,p", "-inline", "off", "-fp_contract", "on"],
    "O4p-inl_on-fpc_on": ["-O4,p", "-inline", "on", "-fp_contract", "on"],
    "O4p-inl_noauto-fpc_on": ["-O4,p", "-inline", "noauto", "-fp_contract", "on"],
}


def match(candidates=CANDIDATES, flagsets=FLAGSETS, verbose=True):
    names = renames()
    objs = B / "objs"
    objs.mkdir(exist_ok=True)
    results = {}
    for cc in candidates:
        for fname, flags in flagsets.items():
            key = f"{cc} {fname}"
            row = {}
            for src in sorted(set(TESTS.values())):
                o = objs / f"{src}_{cc.replace('/', '_')}_{fname}.o"
                r = run([WIBO, B / "compilers" / cc / "mwcceppc.exe", *BASE_FLAGS, *flags,
                         "-c", REPO_SRC / f"{src}.cpp", "-o", o], cwd=B)
                if r.returncode:
                    print(key, src, "compile failed:", (r.stdout + r.stderr)[-300:])
                    continue
                lits = literals(o)
                for addr, s in TESTS.items():
                    if s != src:
                        continue
                    row[addr] = objdiff_match(B / f"out/obj/spike/f_{addr:08X}.o", o, names[addr], lits, addr)
            results[key] = row
            if verbose:
                full = sum(1 for v in row.values() if v[1] == "match")
                print(f"{key:24s} {full:2d}/{len(TESTS)} match  " + " ".join(
                    f"{a:08X}:{'M' if v[1] == 'match' else ('--' if v[0] is None else f'{v[0]:.0f}')}"
                    for a, v in sorted(row.items())))
    return results




def show_pair(target, base, name):
    """Print objdiff's rows for one function, marking the ones that differ."""
    r = run([OBJDIFF, "diff", "-1", target, "-2", base, name, "-o", "-", "--format", "json"])
    j = json.loads(r.stdout)
    sides = []
    for side in ("left", "right"):
        sym = next(s for s in j[side]["symbols"] if s.get("name") == name)
        sides.append(sym.get("instructions", []))
        if side == "left":
            print(name, sym.get("match_percent"))
    for lrow, rrow in zip(*sides):
        lk, rk = lrow.get("diff_kind", ""), rrow.get("diff_kind", "")
        lt = lrow.get("instruction", {}).get("formatted", "")
        rt = rrow.get("instruction", {}).get("formatted", "")
        mark = "  " if not (lk or rk) else "!!"
        print(f"{mark} {lt:44s} | {rt:44s} {lk or rk}")


def show(addr_hex, obj):
    """Print the instruction rows objdiff marks as different: spike.py show ADDR OBJ."""
    addr = int(addr_hex, 16)
    show_pair(B / f"out/obj/spike/f_{addr:08X}.o", obj, renames()[addr])


# --- ctx verdict check: follow .data addresses through lis/addi on both sides -------------
def _elf(path):
    """Minimal big-endian ELF32 reader: sections, symbols, RELA lists by target section."""
    d = Path(path).read_bytes()
    shoff, = struct.unpack(">I", d[0x20:0x24])
    shentsize, shnum, shstrndx = struct.unpack(">HHH", d[0x2E:0x34])
    secs = [dict(zip(("nm", "ty", "fl", "ad", "of", "sz", "ln", "inf", "al", "es"),
                     struct.unpack(">10I", d[shoff + i * shentsize:shoff + i * shentsize + 40])))
            for i in range(shnum)]
    def cstr(base, o):
        return d[base + o:d.index(b"\0", base + o)].decode("latin1")
    for s in secs:
        s["name"] = cstr(secs[shstrndx]["of"], s["nm"])
    symtab = next(s for s in secs if s["ty"] == 2)
    strtab = secs[symtab["ln"]]["of"]
    syms = []
    for k in range(symtab["sz"] // 16):
        nm, val, sz, info, _, shn = struct.unpack(">IIIBBH", d[symtab["of"] + k * 16:symtab["of"] + k * 16 + 16])
        syms.append(dict(name=cstr(strtab, nm), val=val, sz=sz, shn=shn, type=info & 15))
    relas = {}
    for s in secs:
        if s["ty"] == 4:
            relas[s["inf"]] = [(o, inf >> 8, inf & 255, add) for o, inf, add in
                               (struct.unpack(">IIi", d[s["of"] + k * 12:s["of"] + k * 12 + 12])
                                for k in range(s["sz"] // 12))]
    return d, secs, syms, relas


_LOGIC_XO = {28, 60, 444, 412, 316, 124, 476, 284, 24, 536, 792, 824, 26, 954, 922}
_NODEST_XO = {0, 32, 151, 215, 407, 663, 727, 983, 467, 144, 86, 54, 278, 246, 470, 1014,
              982, 598, 854, 4, 150, 918, 662, 535, 599}
_RA_ONLY_XO = {183, 247, 439, 695, 759, 567, 631}       # stores/FP loads with update
_RD_RA_XO = {55, 119, 311, 375}                           # integer loads with update


def _gpr_dests(w):
    """GPRs an instruction writes (the integer and paired-single subset CodeWarrior emits)."""
    op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    if op in (7, 8, 12, 13, 14, 15, 32, 34, 40, 42):
        return {rd}
    if op in (33, 35, 41, 43):
        return {rd, ra}
    if op == 46:
        return set(range(rd, 32))
    if op in (37, 39, 45, 49, 51, 53, 55, 57, 61):
        return {ra}
    if op == 4 and (w >> 1) & 0x3F in (38, 39):          # psq_lux / psq_stux
        return {ra}
    if op in (20, 21, 23, 24, 25, 26, 27, 28, 29):
        return {ra}
    if op == 31:
        xo = (w >> 1) & 0x3FF
        if xo in _LOGIC_XO or xo in _RA_ONLY_XO:
            return {ra}
        if xo in _RD_RA_XO:
            return {rd, ra}
        if xo in (533, 597):                              # lswx / lswi
            return set(range(rd, 32)) | set(range(0, 32))
        if xo in _NODEST_XO:
            return set()
        return {rd}
    return set()


_CAP = 8   # more possible values than this for one register = unknown


def ctx_problems(our_obj, symbol, addr):
    """Second gate on a "ctx" verdict. Anything it cannot verify is a problem, except
    for the limits listed at the end.

    Dataflow over the function's control-flow graph (forward and backward edges, and
    jump-table edges), run to a fixpoint (non-convergence is a problem). For each
    register it keeps the set of .data addresses it may hold: our side as (section,
    offset) from relocations, and the DOL side as the address built in the same
    instruction slots. A register written any other way, clobbered by a call (r0,
    r3-r12), or reaching a join without a value on some path, is unknown.

    Every .data address the function builds is compared, unless it is only ever used as
    a base for further addi:
    - inside a data object (a symbol with a size), the whole object is compared byte for
      byte. Relocated words are masked, except jump-table entries into this function,
      which must point at the same place;
    - otherwise it is a string, compared up to and including its NUL.
    An address outside our .data, a missing NUL or an unknown DOL address is a problem.
    A relocated word in a data object that points at our own .data (a string table) must
    point at the same string in the DOL.
    An addi whose immediate differs between the sides must start from a register whose
    every possible value is an address in our own initialised data (TU .data/.rodata);
    from a named external or a .bss base the immediates must be equal.

    Limits (not checked): pointers in .data to code outside the function (vtables) or to
    named externals; a base whose only other uses are as a load base or as a call
    argument other than r3;
    .data loaded directly with lwz/lbz @l (compared by tu_context_row by label only);
    addresses that go through memory (spilled and reloaded); the contents of .bss and of
    named externals (objdiff compares those names; offsets from them must be equal).
    Returns a list of problems (empty = the ctx verdict holds)."""
    d, secs, syms, relas = _elf(our_obj)
    sym = next((s for s in syms if s["name"] == symbol and s["type"] == 2), None)
    if sym is None:
        return ["symbol not found in our object"]
    sec = secs[sym["shn"]]
    size = sym["sz"]
    ours = d[sec["of"] + sym["val"]:sec["of"] + sym["val"] + size]
    orig = dol_read(addr, size)
    words = [struct.unpack(">I", ours[r:r + 4])[0] for r in range(0, size - 3, 4)]
    gwords = [struct.unpack(">I", orig[r:r + 4])[0] for r in range(0, size - 3, 4)]
    rel = {}
    for off, si, ty, add in relas.get(sym["shn"], []):
        if sym["val"] <= off < sym["val"] + size:
            rel[(off - sym["val"]) & ~3] = (ty, syms[si], add)
    def sbytes(shn):
        s = secs[shn]
        return d[s["of"]:s["of"] + s["sz"]] if s["ty"] == 1 else b""
    # Jump tables: relocated words in our .data that point into this function.
    def table_entries(shn, off):
        obj = next((s for s in syms if s["shn"] == shn and s["type"] == 1 and
                    s["val"] <= off < s["val"] + max(s["sz"], 1)), None)
        if obj is None:
            return []
        out = []
        for roff, si, ty, add in relas.get(shn, []):
            t = syms[si]
            rt = t["val"] + add - sym["val"]
            if ty == 1 and obj["val"] <= roff < obj["val"] + obj["sz"] and \
                    t["shn"] == sym["shn"] and 0 <= rt < size:
                out.append((roff - off, rt))
        return out
    all_tables = [rt for shn in {r[1]["shn"] for r in rel.values()} if shn < len(secs)
                  for roff, si, ty, add in relas.get(shn, [])
                  for rt in [syms[si]["val"] + add - sym["val"]]
                  if ty == 1 and syms[si]["shn"] == sym["shn"] and 0 <= rt < size]

    # Control-flow graph.
    def succs(i):
        w, r = words[i], i * 4
        op = w >> 26
        nxt = [i + 1] if i + 1 < len(words) else []
        if op in (16, 18) and not w & 2:
            disp = (w & 0xFFFC) - ((w & 0x8000) << 1) if op == 16 else \
                   (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)
            if w & 1:                                  # bl / bcl: a call, falls through
                return nxt
            if op == 18 and r in rel:                  # tail call
                return []
            tgt = [(r + disp) // 4] if 0 <= r + disp < size else []
            if op == 18 or (w >> 21) & 0x14 == 0x14:   # unconditional
                return tgt
            return tgt + nxt
        if op == 19:
            xo = (w >> 1) & 0x3FF
            if xo in (16, 528) and not w & 1 and (w >> 21) & 0x14 == 0x14:
                return sorted({t // 4 for t in all_tables}) if xo == 528 else []
        return nxt

    def local_data(shn):
        """A section of our object with contents that is not code: TU .data, .rodata."""
        return 0 < shn < len(secs) and secs[shn]["ty"] == 1 and not secs[shn].get("fl", 0) & 4

    UNK = None
    def step(i, regs, rec):
        """Apply instruction i to regs (dict reg -> frozenset of values). A value is
        (def key, our (shn, off) or None for a bare @ha, DOL address or UNK).
        rec(kind, ...) is called in the final pass to collect checks."""
        w, wg, r = words[i], gwords[i], i * 4
        op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        imm_o = (w & 0xFFFF) - ((w & 0x8000) << 1)
        imm_g = (wg & 0xFFFF) - ((wg & 0x8000) << 1)
        rl = rel.get(r)
        def put(reg, vals):
            if vals and len(vals) <= _CAP:
                regs[reg] = frozenset(vals)
            else:
                regs.pop(reg, None)
        if op == 15 and ra == 0 and rl and rl[0] == 6:          # lis rD, sym@ha
            put(rd, {((r,), None, (wg & 0xFFFF) << 16)})
            return
        if op == 14 and ra != 0 and rl and rl[0] == 4:          # addi rD, rA, sym@l
            loc = (rl[1]["shn"], rl[1]["val"] + rl[2])
            vals = set()
            for v in regs.get(ra, {(None, None, UNK)}):
                g = (v[2] + imm_g) & 0xFFFFFFFF if v[1] is None and v[2] is not UNK else UNK
                vals.add(((r, v[0]), loc, g))
            for v in vals:
                rec("def", r, v)
            put(rd, vals)
            return
        if op == 14 and ra != 0 and not rl:                     # addi rD, rA, imm
            base = regs.get(ra)
            if base and all(v[1] is not None and local_data(v[1][0]) for v in base):
                vals = set()
                for v in base:
                    rec("base", r, v)
                    g = (v[2] + imm_g) & 0xFFFFFFFF if v[2] is not UNK else UNK
                    vals.add(((r, v[0]), (v[1][0], v[1][1] + imm_o), g))
                for v in vals:
                    rec("def", r, v)
                put(rd, vals)
                return
            if imm_o != imm_g:
                rec("prob", f"+{r:#x}: addi r{rd},r{ra} immediate {imm_o:#x} vs DOL "
                            f"{imm_g:#x}, and r{ra} is not certainly a .data base")
        if op in (36, 37, 38, 39, 44, 45) and rd in regs:      # store of an address
            for v in regs[rd]:
                rec("use", r, v)
        if op == 31 and (w >> 1) & 0x3FF in (151, 183, 215, 247, 407, 439) and rd in regs:
            for v in regs[rd]:
                rec("use", r, v)
        if op == 31 and (w >> 1) & 0x3FF == 444 and rd == (w >> 11) & 31:   # mr
            if rd in regs:
                for v in regs[rd]:
                    rec("use", r, v)
                vals = {((r, v[0]), v[1], v[2]) for v in regs[rd]}
                for v in vals:
                    rec("def", r, v)
                put(ra, vals)
            else:
                regs.pop(ra, None)
            return
        if (op == 18 and (w & 1 or r in rel)) or (op == 16 and w & 1) or \
                (op == 19 and w & 1 and (w >> 1) & 0x3FF in (16, 528)):   # calls
            for v in regs.get(3, ()):
                rec("use", r, v)                       # the first argument is always read
            for x in (0, *range(3, 13)):
                regs.pop(x, None)
            return
        for x in _gpr_dests(w):
            regs.pop(x, None)

    def join(states):
        keys = set.intersection(*(set(st) for st in states))
        out = {}
        for k in keys:
            vals = frozenset().union(*(st[k] for st in states))
            if len(vals) <= _CAP:
                out[k] = vals
        return out

    n = len(words)
    preds = [[] for _ in range(n)]
    for i in range(n):
        for j in succs(i):
            if 0 <= j < n:
                preds[j].append(i)
    out_state = [None] * n
    noop = lambda *a: None
    changed, rounds = True, 0
    while changed and rounds < 1000:
        changed, rounds = False, rounds + 1
        for i in range(n):
            ins = [out_state[p] for p in preds[i] if out_state[p] is not None]
            if i == 0:
                st = {}
            elif not ins:
                continue
            else:
                st = join(ins)
            step(i, st, noop)
            if st != out_state[i]:
                out_state[i], changed = st, True

    defs, bases, used, probs = {}, set(), set(), []
    if changed:
        probs.append("dataflow did not converge")
    def rec(kind, *a):
        if kind == "def":
            defs.setdefault(a[1][0], (a[0], a[1]))
        elif kind == "base":
            bases.add(a[1][0])
        elif kind == "use":
            used.add(a[1][0])
        else:
            probs.append(a[0])
    for i in range(n):
        ins = [out_state[p] for p in preds[i] if out_state[p] is not None]
        if i != 0 and not ins:
            continue                                   # unreachable in our code
        step(i, {} if i == 0 else join(ins), rec)

    for key, (r, (_, loc, g)) in defs.items():
        if loc is None or (key in bases and key not in used):
            continue                                   # only ever a base for addi
        if loc[0] == 0 or loc[0] >= len(secs):
            continue                                   # a named external: objdiff compares the name
        if secs[loc[0]]["ty"] == 8:
            continue                                   # .bss/.sbss: nothing to compare
        data = sbytes(loc[0])
        if not 0 <= loc[1] < len(data):
            probs.append(f"+{r:#x}: address {loc[1]:#x} is outside our .data")
            continue
        if g is UNK:
            probs.append(f"+{r:#x}: .data reference at {loc[1]:#x}: DOL address unknown")
            continue
        obj = next((s2 for s2 in syms if s2["shn"] == loc[0] and s2["type"] == 1 and
                    s2["sz"] and s2["val"] <= loc[1] < s2["val"] + s2["sz"]), None)
        if obj is not None:                            # a data object: compare all of it
            start, end = obj["val"], obj["val"] + obj["sz"]
        else:                                          # a string: up to its NUL
            end = data.find(b"\0", loc[1])
            if end < 0:
                probs.append(f"+{r:#x}: no NUL after {loc[1]:#x} in our .data")
                continue
            start, end = loc[1], end + 1
        gstart = (g - (loc[1] - start)) & 0xFFFFFFFF
        mine = bytearray(data[start:end])
        theirs = bytearray(dol_read(gstart, end - start))
        if len(theirs) != len(mine):
            probs.append(f"+{r:#x}: DOL {gstart:08X} is not mapped for {len(mine)} bytes")
            continue
        for roff, si, ty, add in relas.get(loc[0], []):
            if not start <= roff < end:
                continue
            k = roff - start
            t = syms[si]
            rt = t["val"] + add - sym["val"]
            if k + 4 > len(theirs):
                probs.append(f"+{r:#x}: relocation at {roff:#x} runs past the object")
                continue
            if ty == 1 and t["shn"] == sym["shn"] and 0 <= rt < size:   # jump table
                want = struct.unpack(">I", bytes(theirs[k:k + 4]))[0]
                if want != addr + rt:
                    probs.append(f"+{r:#x}: table entry {(roff - loc[1]) // 4} -> +{rt:#x}, "
                                 f"DOL has {want:08X} (+{want - addr:#x})")
            elif ty == 1 and local_data(t["shn"]):                   # pointer to our .data
                tdata = sbytes(t["shn"])
                to = t["val"] + add
                tend = tdata.find(b"\0", to) if 0 <= to < len(tdata) else -1
                want = struct.unpack(">I", bytes(theirs[k:k + 4]))[0]
                if tend < 0:
                    probs.append(f"+{r:#x}: pointer at {roff:#x} into our .data has no NUL")
                elif dol_read(want, tend + 1 - to) != tdata[to:tend + 1]:
                    probs.append(f"+{r:#x}: pointer at {roff:#x}: ours -> "
                                 f"{tdata[to:tend][:24]!r}, DOL -> {want:08X} "
                                 f"{dol_read(want, 24)!r}")
            width = 4 if ty == 1 else 2
            mine[k:k + width] = theirs[k:k + width]   # the pointer value itself: TU layout
        if mine != theirs:
            k = next(x for x in range(len(mine)) if mine[x] != theirs[x])
            probs.append(f"+{r:#x}: .data at {loc[1]:#x}: ours {bytes(mine[k:k + 24])!r}, "
                         f"DOL {gstart + k:08X} has {bytes(theirs[k:k + 24])!r}")
    return list(dict.fromkeys(probs))


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "match"
    {"fetch": fetch, "setup": setup, "verify": verify, "match": match, "show": show}[cmd](*sys.argv[2:])

