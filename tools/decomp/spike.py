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


def objdiff_match(target, base, symbol, lits=None):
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
                    row[addr] = objdiff_match(B / f"out/obj/spike/f_{addr:08X}.o", o, names[addr], lits)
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


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "match"
    {"fetch": fetch, "setup": setup, "verify": verify, "match": match, "show": show}[cmd](*sys.argv[2:])
