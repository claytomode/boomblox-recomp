#!/usr/bin/env python3
"""Match decompiled C++ against main.dol, one system at a time.

    python3 tools/decomp/match.py SYSTEM            # compile decomp/src/SYSTEM/*.cpp, objdiff every function
    python3 tools/decomp/match.py SYSTEM --show ADDR   # instruction diff for one function
    python3 tools/decomp/match.py --check-names     # names files: duplicates, bad addresses

Layout (see decomp/README.md):
    decomp/include/*.h          shared headers (class layouts)
    decomp/src/SYSTEM/*.cpp     decompiled functions
    decomp/names/SYSTEM.txt     "ADDR MANGLED_NAME  # note" for functions, vtables and
                                globals; every names file is loaded, so one system's
                                names resolve another's calls

A function is checked when its compiled object defines a mangled name that a names file
maps to an address. Each system gets its own dtk work directory under
build/decomp/work/SYSTEM, so several agents can run this at once. Needs
`tools/decomp/spike.py fetch` once (tools, compilers, the patched DOL copy).
"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import spike  # noqa: E402  (shared helpers: run, dtk paths, objdiff_match, literals)

ROOT = spike.ROOT
DECOMP = ROOT / "decomp"
B = spike.B

COMPILER = "Wii/1.0RC1"
FLAGS = spike.BASE_FLAGS + ["-O4,p", "-inline", "off", "-fp_contract", "on",
                            "-i", str(DECOMP / "include")]
# Code outside the game block may need other flags; a source file can override them with
# a first-line comment:  // match-flags: -O4,p -inline auto
FLAGS_RX = re.compile(r"^//\s*match-flags:\s*(.+)$")
COMPILER_RX = re.compile(r"^//\s*match-compiler:\s*(\S+)$", re.M)


def load_names():
    """All names files -> (addr -> (name, system)), with conflicts reported."""
    by_addr, by_name, problems = {}, {}, []
    for f in sorted((DECOMP / "names").glob("*.txt")):
        for n, line in enumerate(f.read_text().splitlines(), 1):
            body = line.split("#", 1)[0].split()
            if not body:
                continue
            if len(body) != 2:
                problems.append(f"{f.name}:{n}: expected 'ADDR NAME'")
                continue
            addr, name = int(body[0], 16), body[1]
            if addr in by_addr and by_addr[addr][0] != name:
                problems.append(f"{f.name}:{n}: {addr:08X} is {by_addr[addr][0]} in {by_addr[addr][1]}")
            if name in by_name and by_name[name] != addr:
                problems.append(f"{f.name}:{n}: {name} is also {by_name[name]:08X}")
            by_addr[addr] = (name, f.stem)
            by_name[name] = addr
    return by_addr, by_name, problems


def base_sizes():
    """Function sizes from dtk's own analysis (cached from build/decomp/cfg/symbols.txt)."""
    cache = B / "func_sizes.json"
    if cache.exists():
        return {int(k): v for k, v in json.loads(cache.read_text()).items()}
    sizes = spike.func_sizes()
    cache.write_text(json.dumps(sizes))
    return sizes


def compile_system(system, work):
    objs = {}
    srcs = sorted((DECOMP / "src" / system).glob("*.cpp"))
    if not srcs:
        sys.exit(f"no sources in decomp/src/{system}")
    (work / "objs").mkdir(parents=True, exist_ok=True)
    ok = True
    for src in srcs:
        text = src.read_text()
        first = text.splitlines()[0] if text else ""
        m = FLAGS_RX.match(first)
        flags = spike.BASE_FLAGS + m.group(1).split() + ["-i", str(DECOMP / "include")] if m else FLAGS
        cm = COMPILER_RX.search(text[:400])
        cc = cm.group(1) if cm else COMPILER
        o = work / "objs" / (src.stem + ".o")
        r = spike.run([spike.WIBO, B / "compilers" / cc / "mwcceppc.exe", *flags, "-c", src, "-o", o], cwd=ROOT)
        if r.returncode:
            print(f"--- {src.name}: compile failed\n{(r.stdout + r.stderr)[-1500:]}")
            ok = False
            continue
        objs[src] = o
    return objs, ok


def defined_functions(obj):
    s = obj.with_suffix(".s")
    spike.run([spike.DTK, "elf", "disasm", obj, s])
    return [a or b for a, b in re.findall(r'^\.fn (?:"([^"]+)"|([^,\s]+)), (?:global|weak|local)',
                                          s.read_text(), re.M)]


def setup_work(system, units, by_addr):
    """dtk split of the patched DOL into a per-system work dir with one unit per function."""
    work = B / "work" / system
    cfg = work / "cfg"
    cfg.mkdir(parents=True, exist_ok=True)
    orig = work / "orig"
    if not orig.exists():
        orig.symlink_to(B / "orig")
    shutil.copy(spike.REPO_CFG / "config.yml", cfg / "config.yml")
    renames = cfg / "renames.txt"
    renames.write_text("".join(f"{a:08X} {n}\n" for a, (n, _) in sorted(by_addr.items())))
    r = spike.run([sys.executable, ROOT / "tools/decomp/symbols2dtk.py", ROOT / "symbols/RBKE69.txt",
                   "--rename", renames])
    (cfg / "symbols.txt").write_text(r.stdout + "lbl_805E3160 = .sdata:0x805E3160; // type:object size:0x4\n")
    header = (spike.REPO_CFG / "splits_header.txt").read_text().rstrip("\n") + "\n"
    body = "".join(f"\nunits/f_{a:08X}.cpp:\n\t.text       start:0x{a:08X} end:0x{a + n:08X}\n"
                   for a, n in sorted(units.items()))
    (cfg / "splits.txt").write_text(header + body)
    r = spike.run([spike.DTK, "dol", "split", "cfg/config.yml", "out"], cwd=work)
    if r.returncode:
        sys.exit("dtk split failed:\n" + (r.stdout + r.stderr)[-2000:])
    return work


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("system", nargs="?")
    ap.add_argument("--show", help="address of one function to diff")
    ap.add_argument("--check-names", action="store_true")
    args = ap.parse_args()

    by_addr, by_name, problems = load_names()
    sizes = base_sizes()
    for a, (n, s) in by_addr.items():
        if n.startswith("__vt__") or not (0x80004000 <= a < 0x80556480):
            continue
        if a not in sizes and "__" in n and not n.startswith("@"):
            problems.append(f"{s}.txt: {a:08X} {n}: not a function start in dtk's analysis")
    if problems:
        print("names problems:\n  " + "\n  ".join(problems))
        if args.check_names:
            sys.exit(1)
    if args.check_names:
        print(f"{len(by_addr)} names OK")
        return
    if not args.system:
        ap.error("system required")

    work = B / "work" / args.system
    objs, ok = compile_system(args.system, work)
    funcs = {}   # addr -> (name, obj)
    unknown = []
    for src, o in objs.items():
        for name in defined_functions(o):
            if name in by_name and by_name[name] in sizes:
                funcs[by_name[name]] = (name, o)
            elif not name.startswith("@"):
                unknown.append((src.name, name))
    if not funcs:
        sys.exit("no compiled function has an address in decomp/names/*.txt")
    work = setup_work(args.system, {a: sizes[a] for a in funcs}, by_addr)

    if args.show:
        a = int(args.show, 16)
        name, o = funcs[a]
        spike.show_pair(work / f"out/obj/units/f_{a:08X}.o", o, name)
        return

    rows, lits_cache = [], {}
    for a, (name, o) in sorted(funcs.items()):
        lits = lits_cache.setdefault(o, spike.literals(o))
        pct, verdict = spike.objdiff_match(work / f"out/obj/units/f_{a:08X}.o", o, name, lits, a)
        if verdict == "ctx rejected":
            for p in spike.ctx_problems(o, name, a):
                print(f"  {a:08X} ctx rejected: {p}")
        rows.append((a, name, sizes[a], pct, verdict))
    matched = sum(1 for r in rows if r[4] == "match")
    ctx = sum(1 for r in rows if r[4] == "ctx")
    print(f"{args.system}: {matched}/{len(rows)} match, {ctx} match in TU context  ({COMPILER} {' '.join(FLAGS[len(spike.BASE_FLAGS):-2])})")
    for a, name, size, pct, verdict in rows:
        mark = {"match": "M ", "ctx": "ctx"}.get(verdict) or (f"{pct:5.1f}%" if pct is not None else verdict)
        print(f"  {a:08X} {size:#6x} {mark:>7}  {name}")
    if unknown:
        print("defined but not in any names file (not checked):")
        for src, name in unknown:
            print(f"  {src}: {name}")
    if not ok:
        sys.exit(1)


if __name__ == "__main__":
    main()
