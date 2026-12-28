#!/usr/bin/env python3
"""Pair vtables with constructors and allocation tags (step 2 of docs/decomp-plan.md).

    classes.py main.dol --map build/symbols/symbols.map --out build/classes

Boom Blox allocates with `operator new(size, tag)`, where the tag is a string such
as "PQRS::Game::ProjectileTool::ThrowProcessor::HeapMem". A typical site is

    li   r3, 0x340          # size
    addi r4, rN, tag        # tag string
    bl   operator_new
    ...  (r3 = object; null check)
    bl   Class::Class       # r3 = object

and the constructor stores the class's vtable at offset 0 of `this` (after its
base class constructor has stored the base's). This script walks every function
with a small constant tracker for r0-r31 and records:

- allocation sites: allocator, size, tag, and the first call that receives the
  new object in r3 (the constructor);
- vtable stores: a known vtable address stored at an offset from `this`;
- base calls: calls a constructor makes with `this` in r3 before it stores its own
  vtable.

From those it writes, under --out (derived data, keep it in build/):

    allocs.tsv    site, allocator, size, tag, constructor
    classes.tsv   vtable, slots, class name (from the tag), size, constructor,
                  base vtable, evidence
    symbols.txt   [I] lines for symbols/RBKE69.txt (constructors, vtables)

Names here are [I]: the tag names what was allocated at the site, which is the
class itself in nearly every case, but a tag can also name a variable or a scope.
"""
import argparse
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import binmap  # noqa: E402

NEW_MIN_SITES = 10       # a callee counts as an allocator with this many tagged calls


def s16(imm):
    return imm - 0x10000 if imm & 0x8000 else imm


def walk(words, start, end):
    """Yield (addr, word, regs-before) along the fall-through path of a function.

    regs maps a register to a value: an int (a constant), ("this",) for the r3
    the function was called with, ("ret", site) for a call's result.
    """
    regs = {3: ("this",), 1: ("sp",)}
    for a in range(start, end, 4):
        w = words.get(a)
        if w is None:
            return
        yield a, w, regs
        op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        if op == 15 and ra == 0:                                  # lis
            regs[rd] = (imm << 16) & 0xFFFFFFFF
        elif op == 15:                                            # addis rd, ra, imm
            if isinstance(regs.get(ra), int):
                regs[rd] = (regs[ra] + (s16(imm) << 16)) & 0xFFFFFFFF
            else:
                regs.pop(rd, None)
        elif op == 14:                                            # addi / li
            if ra == 0:
                regs[rd] = s16(imm) & 0xFFFFFFFF
            elif ra == 13:
                regs[rd] = (binmap.SDA_BASE + s16(imm)) & 0xFFFFFFFF
            elif ra == 2:
                regs[rd] = (binmap.SDA2_BASE + s16(imm)) & 0xFFFFFFFF
            elif isinstance(regs.get(ra), int):
                regs[rd] = (regs[ra] + s16(imm)) & 0xFFFFFFFF
            else:
                regs.pop(rd, None)
        elif op == 24 and isinstance(regs.get(rd), int):          # ori ra, rs, imm
            regs[ra] = regs[rd] | imm
        elif op == 31 and (w >> 1) & 0x3FF == 444 and rd == (w >> 11) & 31:   # mr ra, rs
            if rd in regs:
                regs[ra] = regs[rd]
            else:
                regs.pop(ra, None)
        elif w & 0xFC000003 == 0x48000001:                        # bl
            for r in range(0, 13):
                if r != 1:
                    regs.pop(r, None)
            regs[3] = ("ret", a)
        elif op in (36, 37, 38, 39, 44, 45, 52, 53, 54, 55):      # stores
            pass
        elif op == 31 and (w >> 1) & 0x3FF in (151, 183, 215, 247, 407, 439, 663, 695, 727, 759):
            pass                                                  # indexed stores
        elif op in (16, 18, 19, 11, 10):                          # branches, compares
            pass
        elif op in (20, 21, 23, 24, 25, 26, 27, 28, 29, 30) or (
                op == 31 and (w >> 1) & 0x3FF in (24, 26, 28, 60, 124, 284, 316, 412, 444, 476,
                                                  536, 792, 824, 922, 954)):
            regs.pop(ra, None)                                    # rotates and logical ops write ra
        else:
            regs.pop(rd, None)                                    # anything else writes rd


def split_scope(name):
    """Split "A::B<C::D>::E" at top-level "::" separators."""
    parts, depth, cur, i = [], 0, "", 0
    while i < len(name):
        c = name[i]
        if c == "<":
            depth += 1
        elif c == ">":
            depth -= 1
        if depth == 0 and name.startswith("::", i):
            parts.append(cur)
            cur, i = "", i + 2
            continue
        cur += c
        i += 1
    parts.append(cur)
    return parts


def class_of_tag(tag):
    """The allocated type in a tag. Tags are "<allocating scope>::<what>::HeapMem",
    and some stringify the whole new-expression: "<scope>::Type(args)::HeapMem"."""
    t = tag[: -len("::HeapMem")] if tag.endswith("::HeapMem") else tag
    depth = 0
    for i, c in enumerate(t):                 # cut constructor arguments
        depth += c == "<"
        depth -= c == ">"
        if c == "(" and depth == 0:
            t = t[:i]
            break
    last = split_scope(t)[-1].strip()
    return last if last and " " not in last else None


def bl_target(a, w):
    disp = w & 0x03FFFFFC
    if disp & 0x02000000:
        disp -= 0x04000000
    return (a + disp) & 0xFFFFFFFF


def main():
    p = argparse.ArgumentParser()
    p.add_argument("dol")
    p.add_argument("--map")
    p.add_argument("--out", default="build/classes")
    args = p.parse_args()
    os.makedirs(args.out, exist_ok=True)

    dol = binmap.Dol(args.dol)
    syms = binmap.load_map(args.map)
    strings = binmap.find_strings(dol)
    starts, words, _, jt = binmap.find_functions(dol, syms)
    fset = set(starts)
    vtables = {a: n for a, n, _ in binmap.find_vtables(dol, fset, jt, strings)}
    bounds = []
    for n, a in enumerate(starts):
        end = starts[n + 1] if n + 1 < len(starts) else a + 4
        for _, b, s in dol.text:
            if b <= a < b + s:
                end = min(end, b + s)
        bounds.append((a, end))

    def is_tag(v):
        return isinstance(v, int) and strings.get(v, "").endswith("::HeapMem")

    # Pass 1: calls with a tag string in r4, to find the allocators.
    calls = []          # (func, site, target, r3, r4)
    vstores = collections.defaultdict(list)    # func -> [(site, vtable, offset)]
    thiscalls = collections.defaultdict(list)  # func -> [(site, target)] with this in r3
    for fa, fe in bounds:
        for a, w, regs in walk(words, fa, fe):
            if w & 0xFC000003 == 0x48000001:
                t = bl_target(a, w)
                calls.append((fa, a, t, regs.get(3), regs.get(4)))
                if regs.get(3) == ("this",):
                    thiscalls[fa].append((a, t))
            elif w >> 26 == 36:                                    # stw rs, d(ra)
                rs, ra = (w >> 21) & 31, (w >> 16) & 31
                v = regs.get(rs)
                if isinstance(v, int) and v in vtables and regs.get(ra) == ("this",):
                    vstores[fa].append((a, v, s16(w & 0xFFFF)))
    tagged = collections.Counter(t for _, _, t, _, r4 in calls if is_tag(r4))
    allocators = {t for t, n in tagged.items() if n >= NEW_MIN_SITES}

    # Pass 2: allocation sites and the call that receives the new object.
    allocs = []
    by_func = collections.defaultdict(list)
    for c in calls:
        by_func[c[0]].append(c)
    for fa, fe in bounds:
        site_of = {}
        for a, w, regs in walk(words, fa, fe):
            if w & 0xFC000003 != 0x48000001:
                continue
            t = bl_target(a, w)
            r3 = regs.get(3)
            if t in allocators:
                size = regs.get(3) if isinstance(regs.get(3), int) else None
                tag = strings[regs[4]] if is_tag(regs.get(4)) else None
                site_of[a] = [a, t, size, tag, None]
                allocs.append(site_of[a])
            elif isinstance(r3, tuple) and r3[0] == "ret" and r3[1] in site_of and site_of[r3[1]][4] is None:
                site_of[r3[1]][4] = t

    # Classes: a constructor's own vtable is the last one it stores at offset 0.
    def own_vtable(f):
        at0 = [(s, v) for s, v, off in vstores.get(f, []) if off == 0]
        return at0[-1] if at0 else None

    def base_ctor(f):
        own = own_vtable(f)
        if not own:
            return None
        for site, t in thiscalls.get(f, []):
            if site < own[0] and own_vtable(t):
                return t
        return None

    classes = {}
    for site, alloc, size, tag, ctor in allocs:
        if not ctor or not tag:
            continue
        own = own_vtable(ctor)
        if not own:
            continue
        e = classes.setdefault(own[1], {"names": collections.Counter(), "tags": collections.Counter(),
                                        "sizes": set(), "ctors": set()})
        e["tags"][tag[: -len("::HeapMem")]] += 1
        name = class_of_tag(tag)
        if name:
            e["names"][name] += 1
        if size:
            e["sizes"].add(size)
        e["ctors"].add(ctor)

    def class_name(e):
        """The most common allocated type, if at least 60% of the sites agree."""
        if not e or not e["names"]:
            return ""
        name, n = e["names"].most_common(1)[0]
        return name if n * 5 >= 3 * sum(e["names"].values()) else ""

    with open(os.path.join(args.out, "allocs.tsv"), "w") as f:
        for site, alloc, size, tag, ctor in sorted(allocs):
            f.write(f"{site:08X}\t{alloc:08X}\t{size or 0:X}\t{tag or ''}\t{ctor or 0:08X}\n")

    vt_of_ctor = {}
    for v, e in classes.items():
        for c in e["ctors"]:
            vt_of_ctor[c] = v
    # Resolve names: a type name that more than one vtable claims (a template's
    # "new T", or nested types such as FSM states named "Init") is qualified with
    # the scope of its most common tag, as few components as keep it unique.
    def cut_args(tag):
        return split_scope(tag.split("(")[0])

    names = {v: class_name(classes.get(v)) for v in vtables}
    claims = collections.Counter(n for n in names.values() if n)
    for depth in (2, 3, 4):
        quals = {}
        for v, n in names.items():
            if n and claims[n] > 1:
                parts = cut_args(classes[v]["tags"].most_common(1)[0][0])
                quals[v] = "::".join(parts[-depth:]) if len(parts) >= depth else None
        qcount = collections.Counter(q for q in quals.values() if q)
        for v, q in quals.items():
            if q and qcount[q] == 1 and q not in claims:
                names[v] = q
        claims = collections.Counter(n for n in names.values() if n)
    for v, n in names.items():
        if n and claims[n] > 1:
            names[v] = ""                     # still ambiguous: leave unnamed

    out_syms = []
    with open(os.path.join(args.out, "classes.tsv"), "w") as f:
        f.write("vtable\tslots\tclass\tsize\tconstructors\tbase_vtable\tbase_class\ttags\n")
        for v in sorted(vtables):
            e = classes.get(v)
            ctors = sorted(e["ctors"]) if e else []
            base = 0
            for c in ctors:
                b = base_ctor(c)
                if b:
                    base = own_vtable(b)[1]
            name = names[v]
            base_name = names.get(base, "") if base else ""
            tags = ",".join(t for t, _ in e["tags"].most_common()) if e else ""
            sizes = ",".join(f"{x:X}" for x in sorted(e["sizes"])) if e else ""
            f.write(f"{v:08X}\t{vtables[v]}\t{name}\t{sizes}\t{','.join(f'{c:08X}' for c in ctors)}"
                    f"\t{base:08X}\t{base_name}\t{tags}\n")
            if not name:
                continue
            note = f"I vt {vtables[v]} slots"
            if len(e["sizes"]) == 1:
                note += f"; object size 0x{sizes}"
            if base_name:
                note += f"; base {base_name}"
            if "::" in name:
                note += "; named after its allocation scope, class name unknown"
            out_syms.append((v, f"{name}::vtable", note))
            short = split_scope(name)[-1].split("<")[0]
            for c in ctors:
                out_syms.append((c, f"{name}::{short}", "I vt constructor (stores the vtable; called on new)"))
    # A constructor shared by several vtables (rare) keeps only its first name.
    with open(os.path.join(args.out, "symbols.txt"), "w") as f:
        done = set()
        for a, n, note in sorted(set(out_syms)):
            if a in done:
                continue
            done.add(a)
            f.write(f"{a:08X} 00000000 {n}  # {note}\n")

    named = sum(1 for v in vtables if v in classes)
    unique = sum(1 for v in vtables if names[v])
    print(f"allocators: {', '.join(f'{a:08X}({tagged[a]})' for a in sorted(allocators))}")
    print(f"allocation sites {len(allocs)}, with tag {sum(1 for x in allocs if x[3])}, "
          f"with constructor {sum(1 for x in allocs if x[4])}")
    print(f"vtables {len(vtables)}, paired with an allocation {named}, named {unique}")


if __name__ == "__main__":
    main()
