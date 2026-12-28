#!/usr/bin/env python3
"""Map a CodeWarrior Wii DOL: functions, the strings each one uses, and library regions.

    binmap.py main.dol --map build/symbols/symbols.map --out build/binmap

Writes derived data (it quotes the game's strings) under --out, which belongs in
build/ and must not be committed:

    funcs.tsv     one row per function: address, size, tag, named-by, strings used
    regions.txt   runs of consecutive functions with the same tag
    vtables.tsv   arrays of function pointers in .data that look like vtables
    summary.txt   bytes and function counts per tag

How it works:

- Function starts: `bl` targets, the sigmatch map, words in data sections that
  point at the start of a function (vtables, callback tables), and the
  instruction after a `blr` when it opens a stack frame (`stwu r1, -N(r1)`).
- String references: lis/addi (and lis/ori, lis + displacement) pairs, and
  r13 (_SDA_BASE_) / r2 (_SDA2_BASE_) relative addresses, resolved to the
  NUL-terminated string that starts there.
- Tags: each function gets the tag of the first rule (RULES below) matching a
  string it uses or its sigmatch name. Untagged functions between two functions
  with the same tag inherit it (the linker keeps an object file's functions,
  and usually a library's objects, together).
"""
import argparse
import collections
import os
import re
import struct

SDA_BASE = 0x805E9100   # r13, set in __start
SDA2_BASE = 0x805ED800  # r2
SAVEGPR = (0x80486668, 0x80486740)   # _savegpr_14.._restgpr_31 (Metrowerks runtime)

# (tag, regex on a string or symbol name). First match wins, so order matters.
RULES = [
    ("havok", r"^hk[A-Z]|\bhk[A-Z]\w+::|\.hk\b|Havok|HK_|hkbase|^(Tt|St|Lt)[A-Z][A-Za-z0-9]+$|3AxisSweep|^Manifold$|ContactMgr|OverlapsPntr|ListnrPntr|MinumTim"),
    ("nw4hbm", r"nw4hbm|homebutton|HomeButton|\bHBM|home_button|\.brlyt|\.brlan|\.brfnt"),
    ("nw4r", r"nw4r|NW4R"),
    ("rvl_sdk", r"^(OS|GX|DVD|NAND|WPAD|KPAD|VI|AI|AX|DSP|SC|IPC|EXI|SI|PAD|CARD|WUD|WENC|NWC24|ESP|ES_|ISFS|IOS|HIO2|ENC|MEM|TPL|AXFX|MIX|SYN|SEQ|BTE?|bta_|btm_|bt[a-z]_|l2c|gap|sdp|hci|RFCOMM|USB|VF|NCD|NET|SO|WiiConnect)[A-Z][a-z]\w*(?:\(|:|$)|\b(OS|DVD|NAND|NWC24|WPAD|KPAD|SC|DSP|EXI|SI|VI|GX|AX|AI|ESP|IPC|USB|WUD|CARD)[A-Za-z]*\.c\b|<< RVL_SDK|ncdsystem\.c|dvdfs\.c|Revolution|__start|__init_|__OS|__GX|__DVD|__VI|__CARD|__PAD|__AX|__AI|__DSP|__EXI|__SI|__IPC"),
    ("msl_runtime", r"^(std::|Metrowerks::|!std::|![a-z_]+!!)|basic_string::|MSL|__va_arg|__cvt|__ptmf|__construct|__destroy|__dt__|__ct__|^(strcmp|strcpy|strlen|memcpy|memset|memmove|printf|sprintf|vsprintf|snprintf|vsnprintf|sscanf|fopen|fwrite|fread|fclose|malloc|free|qsort|atof|strtod|strtol|strtoul|tolower|toupper|fmod|sin|cos|tan|atan2?|sqrt|pow|exp|log10?|floor|ceil|ldexp|frexp|modf|abs|labs|wcslen|mbstowcs|wcstombs)$"),
    ("metrotrk", r"MetroTRK|^TRK|TRK_"),
    ("zlib", r"invalid (block type|literal|distance|window size|bit length|code lengths)|unknown compression method|incorrect (header|data|length) check|oversubscribed|incomplete (literal|distance|dynamic)|inflate |deflate "),
    ("game", r"^PQRS::|PQRS::"),
    ("lion", r"^Lion|Lion[A-Z]\w+\.cpp|^Particle\w+\.cpp|@ParticleBehaviour|ParticleBehaviour|ParticleEmitter|ParticleBucket|ParticlePalette|ParticleDescriptor|ParticleHashList|^Scubi|Scubi\.cpp|Groper|lion(bloom|gloom)tex|^LPP_|bgloom"),
    ("audio", r"^[Tt]b[A-Z]|tbsound|Tb[A-Z]\w+\.h|TbDebug|BankContainer|CCategoryContainer|categorycontainer|mp3monitor|mapstreamer|audiobody|audioplaceholder|concurrentsentence|placeholdersentence|oneshot\w*element|tbfile|tbrealfileaccess|tbsyscommand|ChannelManager::|AquireVoice|^Audio::|^SAS::|SND library|AUDIO ASSERT|placeholder with|WiiWAV|MixerFunction|^audio::"),
    ("render", r"^(ModelRender|ModelAssetManager|ModelInstanceManager|ModelPropManager|ModelSkinManager|FogMapRender|SlotAllocator|materialmanager|texturemanager|primitivemodifier|romfont|scene|screen|texture|targa)\.cpp|RenderWare|^RW[A-Z]|ModelSkinManager::|ModelInstanceManager::|RenderFramework|ShaderCore|EngineTexture|EngineMaterial|PRIMITIVE_|^fx_light$|FogMapRender"),
    ("cct", r"^CCT[: ]"),
    ("eacore", r"big_vfs|filesys\.cpp|hlafile|hlsfile|shpcreate|globalallocator|GlobalAllocator|LocalAllocator|StringPool|GCN_Mem_Alloc|shared\.cpp|heap\.cpp|memalloc\.cpp|^EA::|^EAUK::|cSubtitleArray|^RCMP::|^CLI::|^CLI|^MemCard::|RealInputSystem|TimeManager::|realfilestream|realmodule|^EMM::|^RFW|\bcGush|Gush |logs\\\\%s"),
    ("game", r"^(BallModel|BevelBlockModel\w*|WiiCursor|DynamicModel\w+|CrowdMood)::|\.rpk\b|^\$[A-Z_]+|^UI_|^editor_|^wiimote_|^FX_|^WT_|^WP_|^tf_art|^char_"),
    ("eastl", r"^EASTL"),
]
RULES = [(t, re.compile(r)) for t, r in RULES]

DATA_KINDS = {7: "extab", 8: "extabindex", 9: ".ctors", 10: ".dtors", 11: ".rodata",
              12: ".data", 13: ".sdata", 14: ".sdata2"}


class Dol:
    def __init__(self, path):
        d = self.data = open(path, "rb").read()
        offs = struct.unpack(">18I", d[0:72])
        addrs = struct.unpack(">18I", d[72:144])
        sizes = struct.unpack(">18I", d[144:216])
        self.sections = [(i, o, a, s) for i, (o, a, s) in enumerate(zip(offs, addrs, sizes)) if s]
        self.text = [(o, a, s) for i, o, a, s in self.sections if i < 7]
        self.datas = [(i, o, a, s) for i, o, a, s in self.sections if i >= 7]

    def in_text(self, a):
        return any(b <= a < b + s for _, b, s in self.text)

    def off(self, a):
        for _, o, b, s in self.sections:
            if b <= a < b + s:
                return o + a - b
        return None

    def u32(self, a):
        o = self.off(a)
        return struct.unpack_from(">I", self.data, o)[0] if o is not None else None

    def words(self):
        for o, b, s in self.text:
            for k in range(0, s, 4):
                yield b + k, struct.unpack_from(">I", self.data, o + k)[0]


def load_map(path):
    rows = {}
    if path:
        for raw in open(path):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            lib = raw.split("#", 1)[1].strip() if "#" in raw else ""
            a, s, n = line.split(None, 2)
            rows[int(a, 16)] = (int(s, 16), n.split()[0], lib)
    return rows


def find_strings(dol, minlen=4):
    """Map address -> string for printable NUL-terminated runs in data sections."""
    out = {}
    ok = set(range(0x20, 0x7F)) | {9, 10, 13}
    for i, o, b, s in dol.datas:
        if i in (7, 8, 9, 10):
            continue
        buf = dol.data[o:o + s]
        start = None
        for k, c in enumerate(buf):
            if c in ok:
                if start is None:
                    start = k
            else:
                if start is not None and c == 0 and k - start >= minlen:
                    out[b + start] = buf[start:k].decode("ascii")
                start = None
    return out


# Instructions after which a new function may begin.
ENDERS = {0x4E800020, 0x4E800420, 0x4C000064, 0}   # blr, bctr, rfi, padding


def ends_function(w):
    return w is not None and (w in ENDERS or w & 0xFC000003 == 0x48000000)   # or b


def find_jump_tables(dol, words):
    """Targets of switch jump tables: lis/addi base ... lwzx; mtctr; bctr."""
    targets = set()
    for a, w in words.items():
        if w != 0x4E800420:
            continue
        window = [(x, words.get(x, 0)) for x in range(a - 64, a, 4)]
        if not any(v & 0xFC0007FE == 0x7C00002E for _, v in window):   # lwzx
            continue
        hi = {}
        base = None
        for x, v in window:
            op, rd, ra, imm = v >> 26, (v >> 21) & 31, (v >> 16) & 31, v & 0xFFFF
            if op == 15 and ra == 0:
                hi[rd] = imm << 16
            elif op == 14 and ra in hi:
                base = (hi[ra] + (imm - 0x10000 if imm & 0x8000 else imm)) & 0xFFFFFFFF
        if base is None or dol.off(base) is None or dol.in_text(base):
            continue
        k = base
        while True:
            t = dol.u32(k)
            if t is None or not dol.in_text(t) or abs(t - a) > 0x10000:
                break
            targets.add(t)
            k += 4
    return targets


def find_functions(dol, syms):
    starts = set(syms)
    words = dict(dol.words())
    called = set()
    for a, w in words.items():
        if w & 0xFC000003 == 0x48000001:          # bl
            disp = w & 0x03FFFFFC
            if disp & 0x02000000:
                disp -= 0x04000000
            t = (a + disp) & 0xFFFFFFFF
            if dol.in_text(t):
                called.add(t)
    starts |= called
    # Frame-opening instruction after the end of the previous function.
    for a, w in words.items():
        prev = words.get(a - 4)
        if w & 0xFFFF8000 == 0x94218000 and (prev is None or ends_function(prev)):   # stwu r1, -N(r1)
            starts.add(a)
        if w & 0xFFFFFF00 == 0x542B0700 and ends_function(prev):   # clrlwi r11, r1, N: aligned stack
            starts.add(a)
        if w == 0x7C0802A6 and ends_function(prev) and words.get(a + 4, 0) & 0xFFFF8000 == 0x94218000:
            starts.add(a)                         # mflr r0; stwu
    # Code pointers in data that land just after the end of a function
    # (vtables, callbacks), except switch-table case labels.
    jt = find_jump_tables(dol, words)
    ptrs = collections.Counter()
    for i, o, b, s in dol.datas:
        for k in range(0, s - 3, 4):
            v = struct.unpack_from(">I", dol.data, o + k)[0]
            if v & 3 == 0 and dol.in_text(v):
                ptrs[v] += 1
    for v in ptrs:
        if v in jt:
            continue
        if v in starts or ends_function(words.get(v - 4)):
            starts.add(v)
    starts -= {t for t in jt if t not in called and t not in syms}
    return sorted(starts), words, ptrs, jt


def scan_refs(words, fstart, fend, strings):
    """Data addresses built in [fstart, fend), resolved to strings."""
    hi = {}
    refs = []

    def hit(v):
        if v in strings:
            refs.append(v)

    for a in range(fstart, fend, 4):
        w = words.get(a)
        if w is None:
            break
        op = w >> 26
        rd, ra, imm = (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 15 and ra == 0:                  # lis
            hi[rd] = (imm << 16) & 0xFFFFFFFF
            continue
        if op == 14:                              # addi / li
            if ra == 13:
                hit((SDA_BASE + simm) & 0xFFFFFFFF)
            elif ra == 2:
                hit((SDA2_BASE + simm) & 0xFFFFFFFF)
            elif ra in hi:
                v = (hi[ra] + simm) & 0xFFFFFFFF
                hit(v)
                hi[rd] = v                        # keep: base + offset chains
                continue
        elif op == 24 and ra in hi:               # ori (rs is field 21, ra is dest)
            hit((hi[ra] | imm) & 0xFFFFFFFF)
        elif op in (32, 34, 36, 38, 40, 44, 48, 50, 52, 54):
            if ra in hi:
                hit((hi[ra] + simm) & 0xFFFFFFFF)
        if op not in (24, 36, 37, 38, 39, 44, 45, 52, 53, 54, 55):   # stores and ori don't write rd
            hi.pop(rd, None)
    return refs


def find_vtables(dol, fset, jt, strings):
    """CodeWarrior vtables in .data: a (rtti, offset) header, then >= 2 code pointers.

    rtti is 0 (RTTI off, as for the game's classes) or points at a type_info whose
    first word is a name string. offset is 0, or minus the subobject offset for a
    secondary vtable. The run starts at a known function and continues over any
    aligned code pointer that is not a switch case label.
    """
    out = []
    for i, o, b, s in dol.datas:
        if i != 12:
            continue
        k = 8
        while k < s:
            v = struct.unpack_from(">I", dol.data, o + k)[0]
            if v not in fset:
                k += 4
                continue
            j = k
            while j < s:
                t = struct.unpack_from(">I", dol.data, o + j)[0]
                if t & 3 or not dol.in_text(t) or t in jt:
                    break
                j += 4
            n = (j - k) // 4
            rtti, offset = struct.unpack_from(">II", dol.data, o + k - 8)
            rtti_ok = rtti == 0 or (dol.off(rtti) is not None and not dol.in_text(rtti)
                                    and dol.u32(rtti) in strings)
            if n >= 2 and rtti_ok and (offset == 0 or offset >= 0xFFFF0000):
                out.append((b + k - 8, n, rtti))
            k = max(j, k + 4)
    return out


SIG_LIBS = (("MSL_", "msl_runtime"), ("Runtime.", "msl_runtime"), ("TRK", "metrotrk"),
            ("homebutton", "nw4hbm"))


def classify(name, texts, lib=""):
    """A signature name decides alone: by its library, else by the rules, else Wii SDK.
    Otherwise the tag most of the function's strings agree on wins; ties go to
    the string used first."""
    if name:
        for prefix, tag in SIG_LIBS:
            if lib.startswith(prefix):
                return tag
        for tag, rx in RULES:
            if rx.search(name):
                return tag
        return "rvl_sdk"
    votes = collections.Counter()
    first = {}
    for n, t in enumerate(texts):
        for tag, rx in RULES:
            if rx.search(t):
                votes[tag] += 1
                first.setdefault(tag, n)
                break
    if not votes:
        return None
    return max(votes, key=lambda tag: (votes[tag], -first[tag]))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("dol")
    p.add_argument("--map")
    p.add_argument("--out", default="build/binmap")
    args = p.parse_args()
    os.makedirs(args.out, exist_ok=True)

    dol = Dol(args.dol)
    syms = load_map(args.map)
    strings = find_strings(dol)
    starts, words, ptrs, jt = find_functions(dol, syms)
    text_end = {b: b + s for _, b, s in dol.text}

    funcs = []
    for n, a in enumerate(starts):
        end = starts[n + 1] if n + 1 < len(starts) else None
        for b, e in text_end.items():
            if b <= a < e and (end is None or end > e):
                end = e
        refs = scan_refs(words, a, end, strings)
        texts = [strings[r] for r in refs]
        name = syms[a][1] if a in syms else None
        tag = classify(name, texts, syms[a][2] if a in syms else "")
        if a < dol.text[1][1]:                   # text0 is .init: startup code
            tag = "init"
        funcs.append([a, end - a, tag, "sig" if name else ("str" if tag else ""), name, texts])

    # EASTL template code is emitted into whichever object uses it, so an
    # EASTL-only function says nothing about its library: treat it as untagged.
    for f in funcs:
        if f[2] == "eastl":
            f[2], f[3] = None, "eastl"

    def fill(how):
        """An untagged run between two functions with the same tag takes that tag."""
        i = 0
        while i < len(funcs):
            if funcs[i][2] is None:
                j = i
                while j < len(funcs) and funcs[j][2] is None:
                    j += 1
                left = funcs[i - 1][2] if i else None
                right = funcs[j][2] if j < len(funcs) else None
                if left and left == right:
                    for k in range(i, j):
                        funcs[k][2] = left
                        funcs[k][3] = how
                i = j
            else:
                i += 1

    # Everything calls the SDK and the C runtime, so calls into them say nothing.
    BASE = {"rvl_sdk", "msl_runtime"}
    # Call graph (callees only: a library calls into its own code and the
    # libraries below it, while anything may call it). Hub functions called from
    # many places (memcpy, allocators) are not evidence.
    index = {f[0]: k for k, f in enumerate(funcs)}
    callees = collections.defaultdict(set)
    ncallers = collections.Counter()
    for k, f in enumerate(funcs):
        a, size = f[0], f[1]
        for x in range(a, a + size, 4):
            w = words.get(x, 0)
            if w & 0xFC000001 == 0x48000001 or w & 0xFC000003 == 0x48000000:
                disp = w & 0x03FFFFFC
                if disp & 0x02000000:
                    disp -= 0x04000000
                j = index.get((x + disp) & 0xFFFFFFFF)
                if j is not None and j != k and j not in callees[k]:
                    callees[k].add(j)
                    ncallers[j] += 1
    hubs = {j for j, n in ncallers.items() if n > 40}
    # _savegpr_N / _restgpr_N: every entry is its own call target, few callers each.
    hubs |= {k for k, f in enumerate(funcs) if SAVEGPR[0] <= f[0] < SAVEGPR[1]}

    def nearest_tags(k):
        """Tags of the closest tagged functions before and after k."""
        out = set()
        for step in (-1, 1):
            j = k + step
            while 0 <= j < len(funcs) and funcs[j][2] is None:
                j += step
            if 0 <= j < len(funcs):
                out.add(funcs[j][2])
        return out

    def propagate(allow_base):
        for _ in range(6):
            changed = 0
            for k, f in enumerate(funcs):
                if f[2] is not None:
                    continue
                votes = collections.Counter(funcs[j][2] for j in callees[k]
                                            if j not in hubs and funcs[j][2])
                if not allow_base:
                    votes = collections.Counter({t: n for t, n in votes.items() if t not in BASE})
                if len(votes) != 1 or sum(votes.values()) < 2:
                    continue
                tag = next(iter(votes))
                # A call into the SDK or runtime only counts inside an SDK or runtime stretch.
                if tag in BASE and tag not in nearest_tags(k):
                    continue
                f[2], f[3] = tag, "call"
                changed += 1
            if not changed:
                break

    fill("fill")
    propagate(allow_base=False)
    fill("fill")
    propagate(allow_base=True)
    fill("fill")
    for f in funcs:
        if f[2] is None and f[3] == "eastl":
            f[2] = "eastl"


    with open(os.path.join(args.out, "funcs.tsv"), "w") as f:
        for a, size, tag, how, name, texts in funcs:
            shown = " | ".join(t.replace("\t", " ").replace("\r", "\\r").replace("\n", "\\n")[:80] for t in texts[:6])
            f.write(f"{a:08X}\t{size:X}\t{tag or '-'}\t{how}\t{name or ''}\t{shown}\n")

    # Regions: merge runs; tiny untagged gaps (< 4 funcs) inside a run are absorbed.
    regions = []
    for a, size, tag, *_ in funcs:
        t = tag or "?"
        if regions and regions[-1][2] == t:
            regions[-1][1] = a + size
            regions[-1][3] += 1
        else:
            regions.append([a, a + size, t, 1])
    with open(os.path.join(args.out, "regions.txt"), "w") as f:
        for a, e, t, n in regions:
            f.write(f"{a:08X}-{e:08X}  {e - a:8X}  {n:5d}  {t}\n")

    fset = set(starts)
    vts = find_vtables(dol, fset, jt, strings)
    with open(os.path.join(args.out, "vtables.tsv"), "w") as f:
        for a, n, rtti in vts:
            name = ""
            if rtti and dol.off(rtti) is not None:
                sp = dol.u32(rtti)
                name = strings.get(sp, "") if sp else ""
            f.write(f"{a:08X}\t{n}\t{rtti:08X}\t{name}\n")

    by_tag = collections.defaultdict(lambda: [0, 0, 0])
    for a, size, tag, how, *_ in funcs:
        t = tag or "?"
        by_tag[t][0] += 1
        by_tag[t][1] += size
        by_tag[t][2] += how in ("sig", "str")
    total = sum(v[1] for v in by_tag.values())
    with open(os.path.join(args.out, "summary.txt"), "w") as f:
        f.write(f"functions {len(funcs)}  code bytes {total:#x}  strings {len(strings)}  vtables {len(vts)}\n")
        for t, (n, size, direct) in sorted(by_tag.items(), key=lambda kv: -kv[1][1]):
            f.write(f"{t:12s} {n:6d} funcs ({direct:5d} direct)  {size:#9x} bytes  {100 * size / total:5.1f}%\n")
    print(open(os.path.join(args.out, "summary.txt")).read())


if __name__ == "__main__":
    main()
