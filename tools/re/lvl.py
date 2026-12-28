#!/usr/bin/env python3
"""Parse Boom Blox text data files (.lvl, .stack, .lab, .header, .config, .tools).

    lvl.py dump FILE            print the parsed tree as JSON
    lvl.py schema FILE...       every key path, how many files use it, value kinds
    lvl.py blocks FILE.lvl      archetypes and per-archetype block counts from the layout

The files come out of Levels.rpk (tools/re/rpk.py extract ... build/levels/raw).
They are game data: read them from build/, never commit them. See docs/levels.md.

Format [V]: line based, CRLF. A first line starting with '#' is the source path.
"name" alone opens a group, "end" closes it, "key = value" sets a field. A value
is a quoted string (may span lines, as layout layers do), a number, true/false,
or a comma-separated list of those. Keys repeat (one entry per repeat).
"""
import json
import re
import sys
from collections import Counter, defaultdict

KEY_VALUE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*)$")


def scalar(tok):
    tok = tok.strip()
    if tok.startswith('"') and tok.endswith('"') and len(tok) >= 2:
        return tok[1:-1]
    if tok in ("true", "false"):
        return tok == "true"
    try:
        return int(tok, 0)
    except ValueError:
        pass
    try:
        return float(tok)
    except ValueError:
        return tok


def value(text):
    if text.startswith('"'):
        return scalar(text)
    parts = [p for p in text.split(",")]
    return scalar(parts[0]) if len(parts) == 1 else [scalar(p) for p in parts]


def parse(text):
    """Return (source, root) where a group is a list of (key, value-or-group)."""
    lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    source = None
    if lines and lines[0].startswith("#"):
        source = lines.pop(0)[1:]
    root = []
    stack = [root]
    i = 0
    while i < len(lines):
        raw = lines[i]
        line = raw.strip()
        i += 1
        if not line:
            continue
        if line == "end":
            if len(stack) == 1:
                raise ValueError(f"line {i}: 'end' without a group")
            stack.pop()
            continue
        m = KEY_VALUE.match(line)
        if m:
            key, rest = m.group(1), m.group(2)
            if rest.startswith('"') and (rest.count('"') % 2 == 1):
                buf = [rest]
                while i < len(lines):
                    buf.append(lines[i])
                    i += 1
                    if lines[i - 1].count('"') % 2 == 1:
                        break
                rest = "\n".join(buf)
            stack[-1].append((key, value(rest)))
            continue
        if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", line):
            g = []
            stack[-1].append((line, g))
            stack.append(g)
            continue
        raise ValueError(f"line {i}: cannot parse {line[:40]!r}")
    if len(stack) != 1:
        raise ValueError(f"{len(stack) - 1} group(s) not closed")
    return source, root


def load(path):
    return parse(open(path, "rb").read().decode("latin-1"))


def get(group, key):
    return [v for k, v in group if k == key]


def kind(v):
    if isinstance(v, bool):
        return "bool"
    if isinstance(v, int):
        return "int"
    if isinstance(v, float):
        return "float"
    if isinstance(v, str):
        return "text" if "\n" in v else "string"
    if isinstance(v, list):
        return "list" + str(len(v))
    return "?"


def walk(group, prefix, out):
    for k, v in group:
        path = f"{prefix}/{k}" if prefix else k
        if isinstance(v, list) and (not v or isinstance(v[0], tuple)):
            out[path].add("group")
            walk(v, path, out)
        else:
            out[path].add(kind(v))


def layout_grid(layout):
    """Read the layer strings as the game does (0x801133D0) [V].

    Returns (cells, max_x, max_y, max_z): cells[(x, y, z)] = char, where x is the
    column, y the layer (the first layer is y = 0) and z the row. '.' and ' ' are
    empty; '~' is empty but still counts toward the extent; CR is ignored.
    Leading whitespace of a layer is skipped, up to a second newline.
    """
    cells = {}
    mx = my = mz = 0
    for y, layer in enumerate(get(layout, "layer")):
        # Leading whitespace is skipped up to (not past) a second newline.
        i = newlines = 0
        while i < len(layer) and layer[i].isspace():
            if layer[i] == "\n":
                newlines += 1
                if newlines > 1:
                    break
            i += 1
        text = layer[i:]
        x = z = 0
        for ch in text:
            if ch == "\n":
                z += 1
                x = 0
                continue
            if ch == "\r":
                continue
            if ch in ". ":
                x += 1
                continue
            if ch != "~":
                cells[(x, y, z)] = ch
            mx, my, mz = max(mx, x), max(my, y), max(mz, z)
            x += 1
    return cells, mx, my, mz


def layout_blocks(lvl_root):
    """Merge cells into blocks as the game does (0x801133D0) [V].

    Cells are visited x, then y, then z. A block starts at an unvisited cell and
    takes the run of the same character along +x; capital letters also take the
    run along +y (up through the layers); then the run along +z. Runs are measured
    from the start cell only. All cells of the box are then cleared. The legend
    maps a letter, either case, to an archetype name; a letter with no legend
    entry gets the "default" archetype. Names must be archetypes ("def" groups)
    of the file: a legend entry that is not one is dropped, and a "default" that
    is not one makes no block (0x801132A0, 0x801046A0). Only letters make blocks.
    Every "layout" group of the level is read.

    Returns a list of (archetype, (x, y, z), (w, h, d), char) and the largest
    extents. Block centres in world units are
    (x + w/2 - max_x/2, y + h/2, z + d/2 - max_z/2) for that layout's max_x, max_z.
    """
    defs = {v for d in get(lvl_root, "def") for k, v in d if k == "name"}
    level = get(lvl_root, "level")[0]
    blocks = []
    ext = (0, 0, 0)
    for layout in get(level, "layout"):
        b, e = _one_layout(layout, defs)
        blocks += b
        ext = tuple(max(a, c) for a, c in zip(ext, e))
    return blocks, ext


def _one_layout(layout, defs):
    legend = {}
    default = ""
    for k, v in layout:
        if k == "default":
            default = v if v in defs else ""
        elif len(k) == 1 and k.isalpha() and isinstance(v, str) and v in defs:
            legend[k.lower()] = legend[k.upper()] = v
    cells, mx, my, mz = layout_grid(layout)
    blocks = []
    for x in range(mx + 1):
        for y in range(my + 1):
            for z in range(mz + 1):
                c = cells.get((x, y, z))
                if not c:
                    continue
                name = legend.get(c, default if c.isalpha() else "")
                if not name:
                    continue
                w = 1
                while cells.get((x + w, y, z)) == c:
                    w += 1
                h = 1
                if "A" <= c <= "Z":
                    while cells.get((x, y + h, z)) == c:
                        h += 1
                d = 1
                while cells.get((x, y, z + d)) == c:
                    d += 1
                for i in range(w):
                    for j in range(h):
                        for k in range(d):
                            cells.pop((x + i, y + j, z + k), None)
                blocks.append((name, (x, y, z), (w, h, d), c))
    return blocks, (mx, my, mz)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    cmd, files = sys.argv[1], sys.argv[2:]
    if cmd == "dump":
        src, root = load(files[0])

        def conv(g):
            return [[k, conv(v) if isinstance(v, list) and (not v or isinstance(v[0], tuple)) else v] for k, v in g]

        print(json.dumps({"source": src, "root": conv(root)}, indent=1))
    elif cmd == "schema":
        use = Counter()
        kinds = defaultdict(set)
        bad = 0
        for f in files:
            try:
                _, root = load(f)
            except ValueError as e:
                print(f"# {f}: {e}", file=sys.stderr)
                bad += 1
                continue
            one = defaultdict(set)
            walk(root, "", one)
            for p, ks in one.items():
                use[p] += 1
                kinds[p] |= ks
        for p in sorted(use):
            print(f"{use[p]:5d}  {p}  {','.join(sorted(kinds[p]))}")
        print(f"# {len(files) - bad} files parsed, {bad} failed", file=sys.stderr)
    elif cmd == "blocks":
        _, root = load(files[0])
        blocks, ext = layout_blocks(root)
        defs = {}
        for d in get(root, "def"):
            defs[next((v for k, v in d if k == "name"), "?")] = dict(d)
        counts = Counter(b[0] for b in blocks)
        print(f"extent (max x, y, z): {ext}")
        for name, n in counts.most_common():
            print(f"{n:5d}  {name}  subtype={defs.get(name, {}).get('subtype')}")
        print(f"{len(blocks):5d}  total")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
