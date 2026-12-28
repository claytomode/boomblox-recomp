#!/usr/bin/env python3
r"""List or extract the assets of a Boom Blox .rpk archive (docs/fonts.md, docs/levels.md).

    rpk.py list FILE.rpk
    rpk.py extract FILE.rpk OUTDIR      (OUTDIR must be in the repo's build/)
    rpk.py replace FILE.rpk OUT.rpk NAME NEWFILE [NAME NEWFILE ...]
                                        (OUT.rpk must be in the repo's build/)

replace swaps the bytes of the one asset whose name ends with NAME (as `list`
prints it; / may stand for \) for NEWFILE
(zlib-compressed first when the asset name has .compressed.), keeps every
other asset where it was, moved only by multiples of 0x20 so alignments and
the original padding survive, fixes the ASET offsets and sizes and the chunk
sizes, and RefPack-compresses the result with the original's header flags.

The output is exactly the original's size. If the file sat exactly at the end
of the output buffer, every shipped stream's writer would run 2 to 26 bytes
past its unread input (in_place_margin is -2 to -26; it can never be above 0,
since the end code makes it 0). So if the game decompresses in place, it
leaves some slack, and the shipped streams sit close to that limit; a stream
that compressed better would use more of it. That is inferred, not tested.
So the stream is lengthened to the original's size by splitting literal runs
(storing the start of the data uncompressed first if there are too few), and
its margin is checked against the original's. A result
larger than the original is refused: it would need a new size in the disc's
file table (sys/fst.bin) and a check that the game's buffer still fits.

An .rpk is one EA RefPack stream holding big-endian chunks (STRM, AGRP, GHDR,
ASET, STRS). Each ASET names an asset by an absolute offset and size in the
unpacked stream. Assets whose names end in .compressed.* are zlib streams and
are inflated on extract.
"""
import os
import struct
import sys
import zlib


def refpack(src):
    if len(src) < 5 or src[1] != 0xFB:
        raise ValueError("not a RefPack stream")
    flags = src[0]
    n = 4 if flags & 0x84 else 3
    p = 2 + (n if flags & 0x01 and not flags & 0x04 else 0)
    size = int.from_bytes(src[p:p + n], "big")
    p += n
    dst = bytearray()
    while p < len(src):
        b0 = src[p]
        cpy = off = 0
        if b0 < 0x80:
            b1 = src[p + 1]; p += 2
            lit = b0 & 3; cpy = ((b0 >> 2) & 7) + 3; off = ((b0 & 0x60) << 3) + b1 + 1
        elif b0 < 0xC0:
            b1, b2 = src[p + 1], src[p + 2]; p += 3
            lit = b1 >> 6; cpy = (b0 & 0x3F) + 4; off = ((b1 & 0x3F) << 8) + b2 + 1
        elif b0 < 0xE0:
            b1, b2, b3 = src[p + 1], src[p + 2], src[p + 3]; p += 4
            lit = b0 & 3; cpy = ((b0 & 0x0C) << 6) + b3 + 5
            off = ((b0 & 0x10) << 12) + (b1 << 8) + b2 + 1
        elif b0 < 0xFC:
            p += 1; lit = ((b0 & 0x1F) + 1) * 4
        else:
            p += 1; lit = b0 & 3
            dst += src[p:p + lit]
            break
        dst += src[p:p + lit]; p += lit
        if cpy:
            if off > len(dst):
                raise ValueError("bad back-reference")
            if off >= cpy:
                dst += dst[-off:len(dst) - off + cpy]
            else:
                for _ in range(cpy):
                    dst.append(dst[-off])
    if len(dst) != size:
        raise ValueError(f"unpacked {len(dst)} bytes, header says {size}")
    return bytes(dst)


def header_len(src):
    """Length of a RefPack header (flags, FB, sizes) and the unpacked size."""
    flags = src[0]
    n = 4 if flags & 0x84 else 3
    p = 2 + (n if flags & 0x01 and not flags & 0x04 else 0)
    return p + n, int.from_bytes(src[p:p + n], "big")


def _codes(src):
    """Yield (start, end, unpacked bytes after the code) for each RefPack code."""
    p, _ = header_len(src)
    w = 0
    while p < len(src):
        b0, q = src[p], p
        if b0 < 0x80:
            lit, cpy, p = b0 & 3, ((b0 >> 2) & 7) + 3, p + 2
        elif b0 < 0xC0:
            lit, cpy, p = src[p + 1] >> 6, (b0 & 0x3F) + 4, p + 3
        elif b0 < 0xE0:
            lit, cpy, p = b0 & 3, ((b0 & 0x0C) << 6) + src[p + 3] + 5, p + 4
        elif b0 < 0xFC:
            lit, cpy, p = ((b0 & 0x1F) + 1) * 4, 0, p + 1
        else:
            lit, cpy, p = b0 & 3, 0, p + 1
        p += lit
        w += lit + cpy
        yield q, p, w
        if b0 >= 0xFC:
            return


def in_place_margin(src, file_size=None):
    """Smallest (unpacked size - file size) + read - written over the stream.

    With the file at the very end of an output buffer of the unpacked size,
    this is how far ahead of the writer the unread input stays; negative
    means the writer would pass it. It is never above 0 (the end code makes
    it 0). The shipped archives give -2 to -26."""
    _, size = header_len(src)
    c = len(src) if file_size is None else file_size
    return min(size - c + end - w for _, end, w in _codes(src))


def fit_in_place(packed, size):
    """Lengthen a RefPack stream to exactly `size` bytes by splitting literal
    runs (each split adds one byte). First each run of 8+ literals, earliest
    first, gives up its first 4 as a run of their own; if that is not enough,
    runs are then cut into more runs of 4, again earliest first."""
    need = size - len(packed)
    if need < 0:
        raise ValueError("stream is longer than the target")
    runs = [(q, ((packed[q] & 0x1F) + 1) * 4) for q, _e, _w in _codes(packed)
            if 0xE1 <= packed[q] < 0xFC]
    splits = {}
    for q, _run in runs:                             # one split per run
        if need:
            splits[q], need = 1, need - 1
    for q, run in runs:                              # then as many as fit
        more = min(need, run // 4 - 1 - splits.get(q, 0))
        if more > 0:
            splits[q] += more
            need -= more
    if need:
        raise ValueError("not enough literal runs to lengthen the stream")
    h, _ = header_len(packed)
    out = bytearray(packed[:h])
    last = h
    for q, end, _ in _codes(packed):
        out += packed[last:q]
        if q in splits:
            run, p = ((packed[q] & 0x1F) + 1) * 4, q + 1
            for _ in range(splits[q]):               # peel off runs of 4
                out.append(0xE0)
                out += packed[p:p + 4]
                p, run = p + 4, run - 4
            out.append(0xE0 | (run // 4 - 1))
            out += packed[p:end]
        else:
            out += packed[q:end]
        last = end
    out += packed[last:]
    return bytes(out)


# The game's decoder (0x802F4D54) stages output in a 16 KiB buffer, and no
# shipped stream refers back 0x4000 bytes or more, so neither does this encoder.
# A stream with longer back-references hangs the game.
WINDOW = 0x4000
CHAIN = 256   # match candidates tried per position

def refpack_compress(data, flags=0x15, literal_prefix=0):
    """RefPack encoder (hash chains, one-step lazy matching); the inverse of refpack().

    The first `literal_prefix` bytes are stored as literals (no matches start
    there), which makes the stream longer: fit_to_size uses it for padding."""
    n = len(data)
    size_len = 4 if flags & 0x84 else 3
    if flags & 0x01 and not flags & 0x04:
        raise ValueError("header with a compressed-size field is not supported")
    out = bytearray([flags, 0xFB]) + n.to_bytes(size_len, "big")
    heads = {}
    lit_start = 0
    i = 0

    def flush_literals(upto, keep):
        # emit literal runs (multiples of 4) until at most `keep` bytes remain
        nonlocal lit_start
        while upto - lit_start > keep:
            run = min((upto - lit_start) & ~3, 112)
            if run < 4:
                break
            out.append(0xE0 | (run // 4 - 1))
            out.extend(data[lit_start:lit_start + run])
            lit_start += run

    def find(i):
        # longest match at i within the window: (length, offset)
        best_len = best_off = 0
        chain = heads.get(data[i:i + 3])
        if chain:
            limit = min(1028, n - i)
            for j in reversed(chain[-CHAIN:]):
                off = i - j
                if off >= WINDOW:
                    break
                if data[j + best_len] != data[i + best_len] if best_len < limit else True:
                    continue
                ln = 3
                while ln < limit and data[j + ln] == data[i + ln]:
                    ln += 1
                if ln > best_len and (ln >= 4 or off <= 1024):
                    best_len, best_off = ln, off
                    if ln == limit:
                        break
        return best_len, best_off

    while i + 3 <= n:
        key = data[i:i + 3]
        best_len, best_off = find(i) if i >= literal_prefix else (0, 0)
        if best_len >= 3 and i + 4 <= n:
            # lazy matching: take a literal if the next position matches longer
            heads.setdefault(key, []).append(i)
            nxt, _ = find(i + 1)
            heads[key].pop()
            if nxt > best_len + 1:
                best_len = 0
        heads.setdefault(key, []).append(i)
        if best_len < 3:
            i += 1
            continue
        flush_literals(i, 3)
        lit = i - lit_start
        o = best_off - 1
        c = best_len
        if c <= 10 and best_off <= 1024:
            out += bytes([((o >> 3) & 0x60) | ((c - 3) << 2) | lit, o & 0xFF])
        elif c <= 67 and best_off <= 16384:
            out += bytes([0x80 | (c - 4), (lit << 6) | (o >> 8), o & 0xFF])
        else:
            out += bytes([0xC0 | ((o >> 16) << 4) | (((c - 5) >> 8) << 2) | lit,
                          (o >> 8) & 0xFF, o & 0xFF, (c - 5) & 0xFF])
        out += data[lit_start:i]
        for k in range(i + 1, min(i + c, n - 2)):
            heads.setdefault(data[k:k + 3], []).append(k)
        i += c
        lit_start = i
    flush_literals(n, 3)
    out.append(0xFC | (n - lit_start))
    out += data[lit_start:n]
    return bytes(out)


def fit_to_size(data, flags, size):
    """RefPack-compress data into a stream of exactly `size` bytes.

    Literal runs are split to lengthen the stream (fit_in_place). If there are
    too few, which happens when the data compresses much better than what it
    replaces, the start of the data is stored uncompressed: a prefix length
    whose stream still fits is found by bisection (stream length is not
    strictly monotonic in it, so not always the longest), then split as before.
    Raises ValueError if even the plain encoding is longer than `size`."""
    packed = refpack_compress(data, flags)
    if len(packed) > size:
        raise ValueError(f"the result is {len(packed) - size} bytes larger than the original, "
                         "and the disc's file table (sys/fst.bin) would need the new size")
    try:
        return fit_in_place(packed, size)
    except ValueError:
        pass
    lo, hi = 0, len(data)              # longest prefix whose stream still fits
    best = packed
    while lo < hi:
        mid = (lo + hi + 1) // 2
        trial = refpack_compress(data, flags, mid)
        if len(trial) <= size:
            lo, best = mid, trial
        else:
            hi = mid - 1
    try:
        return fit_in_place(best, size)
    except ValueError:
        raise ValueError(f"cannot pad the archive to its original size ({size} bytes): "
                         "the new data compresses too well") from None


def rebuild(buf, replacements):
    """Return a new unpacked stream with assets replaced: {asset name: bytes}."""
    buf = bytearray(buf)
    asets = []
    p, end = 8, be32(buf, 4)
    data_chunk = None
    while p + 8 <= end:
        tag, sz = bytes(buf[p:p + 4]), be32(buf, p + 4)
        if tag == b"AGRP":
            p += 8
            continue
        if tag == b"ASET":
            asets.append(p)
        if tag == b"DATA":
            data_chunk = p
        p += sz
    if data_chunk is None or data_chunk + be32(buf, data_chunk + 4) != end:
        raise ValueError("expected one DATA chunk at the end of the stream")
    # Keep the original layout: each asset stays where it was, plus the total
    # change in size of the assets before it, rounded to a multiple of 0x20.
    # Shifting by multiples of 0x20 keeps every asset's alignment (textures
    # and models sit on 32-byte boundaries) and the original end padding.
    order = sorted(asets, key=lambda a: be32(buf, a + 0x18))
    names = [bytes(buf[be32(buf, a + 0x20):buf.index(0, be32(buf, a + 0x20))]).decode("latin-1")
             for a in order]
    for key in replacements:
        hits = [n for n in names if n.endswith(key)]
        if len(hits) > 1:
            raise ValueError(f"{key} matches {len(hits)} assets ({', '.join(hits[:3])}); "
                             "give more of the name")
    first = be32(buf, order[0] + 0x18)
    out = bytearray(buf[:first])
    done = set()
    shift = 0
    for k, a in enumerate(order):
        off, sz, nm_off = be32(buf, a + 0x18), be32(buf, a + 0x1C), be32(buf, a + 0x20)
        nxt = be32(buf, order[k + 1] + 0x18) if k + 1 < len(order) else end
        name = bytes(buf[nm_off:buf.index(0, nm_off)]).decode("latin-1")
        data, pad = bytes(buf[off:off + sz]), bytes(buf[off + sz:nxt])
        hits = [key for key in replacements if name.endswith(key)]
        if len(hits) > 1:
            raise ValueError(f"{', '.join(hits)} all name the same asset ({name})")
        for key in hits:
            new = replacements[key]
            data = zlib.compress(new, 9) if ".compressed." in name.lower() else new
            done.add(key)
        new_off = off + shift
        if len(out) != new_off:
            raise AssertionError("layout out of step")
        struct.pack_into(">II", out, a + 0x18, new_off, len(data))
        out += data
        if len(data) == sz:
            out += pad                              # untouched: copy the original gap
        else:
            room = nxt - off                         # original space for this asset
            grow = len(data) - room
            step = -((-grow) // 0x20) * 0x20 if grow > 0 else -((-grow) // 0x20 * 0x20)
            shift += step
            out += bytes(nxt + shift - len(out))
    missing = set(replacements) - done
    if missing:
        raise ValueError("no asset ends with " + ", ".join(sorted(missing)))
    total = end + shift
    struct.pack_into(">I", out, 4, total)                           # STRM size
    struct.pack_into(">I", out, data_chunk + 4, total - data_chunk)  # DATA size
    return bytes(out)


def be32(b, o):
    return struct.unpack_from(">I", b, o)[0]


def assets(buf):
    """Yield (name, hash, type, offset, size) for every ASET chunk."""
    if buf[:4] != b"STRM":
        raise ValueError("no STRM chunk")
    end = min(be32(buf, 4), len(buf))
    p = 8
    while p + 8 <= end:
        tag, sz = buf[p:p + 4], be32(buf, p + 4)
        if tag == b"AGRP":
            p += 8
            continue
        if sz < 8:
            raise ValueError(f"bad chunk at {p:#x}")
        if tag == b"ASET":
            off, asz, name = be32(buf, p + 0x18), be32(buf, p + 0x1C), be32(buf, p + 0x20)
            nm = buf[name:buf.index(b"\0", name)].decode("latin-1")
            yield nm, be32(buf, p + 8), be32(buf, p + 0xC), off, asz
        p += sz


def load(path):
    raw = open(path, "rb").read()
    return raw if raw[:4] == b"STRM" else refpack(raw)


def asset_bytes(buf, off, size, name):
    data = buf[off:off + size]
    if ".compressed." in name.lower():
        try:
            data = zlib.decompress(data)
        except zlib.error:
            pass
    return data


BUILD_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.realpath(__file__)))), "build")


def under_build(path):
    """True if path resolves to somewhere inside the repository's build/ folder."""
    p = os.path.realpath(path)
    return os.path.commonpath([p, BUILD_DIR]) == BUILD_DIR and p != BUILD_DIR


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "extract", "replace"):
        sys.exit(__doc__)
    if sys.argv[1] == "replace":
        src, out, pairs = sys.argv[2], sys.argv[3], sys.argv[4:]
        if not pairs or len(pairs) % 2:
            sys.exit(__doc__)
        if not under_build(out):
            sys.exit(f"write to a file under {BUILD_DIR}: the archive holds game assets")
        try:
            raw = open(src, "rb").read()
        except OSError as e:
            sys.exit(str(e))
        if len(raw) < 6 or raw[1] != 0xFB:
            sys.exit(f"{src} is not a RefPack-compressed archive; only those are supported")
        keys = [pairs[k].replace("/", "\\") for k in range(0, len(pairs), 2)]
        if len(set(keys)) != len(keys):
            sys.exit("the same NAME is given twice")
        try:
            new = rebuild(load(src), {key: open(pairs[k * 2 + 1], "rb").read()
                                      for k, key in enumerate(keys)})
        except (ValueError, OSError) as e:
            sys.exit(str(e))
        try:
            packed = fit_to_size(new, raw[0], len(raw))
        except ValueError as e:
            sys.exit(str(e))
        if refpack(packed) != new:
            sys.exit("internal error: lengthened stream does not unpack the same")
        margin, orig_margin = in_place_margin(packed), in_place_margin(raw)
        if margin < orig_margin:
            sys.exit(f"the stream's in-place margin is {margin}, worse than the original's "
                     f"{orig_margin}; the game may decompress in place, so this is refused")
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        with open(out, "wb") as f:
            f.write(packed)
        print(f"{out}: {len(packed)} bytes (original {len(raw)}), unpacked {len(new)}")
        return
    try:
        buf = load(sys.argv[2])
    except (OSError, ValueError) as e:
        sys.exit(str(e))
    if sys.argv[1] == "list":
        for nm, h, t, off, sz in assets(buf):
            print(f"{h:08X} {t:04X} {off:08X} {sz:8d} {nm}")
        return
    out = sys.argv[3]
    if not under_build(out):
        sys.exit(f"extract to a folder under {BUILD_DIR}: the archive holds game assets")
    for nm, h, t, off, sz in assets(buf):
        rel = nm.replace("\\", "/").lstrip("./")
        dest = os.path.join(out, rel)
        if not under_build(dest):
            sys.exit(f"asset name {nm} would be written outside {BUILD_DIR}")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(asset_bytes(buf, off, sz, nm))


if __name__ == "__main__":
    main()
