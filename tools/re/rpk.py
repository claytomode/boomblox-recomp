#!/usr/bin/env python3
"""List or extract the assets of a Boom Blox .rpk archive (docs/fonts.md, docs/levels.md).

    rpk.py list FILE.rpk
    rpk.py extract FILE.rpk OUTDIR      (OUTDIR must be under build/: game data)
    rpk.py replace FILE.rpk OUT.rpk NAME NEWFILE [NAME NEWFILE ...]
                                        (OUT.rpk must be under build/)

replace swaps the bytes of each asset whose name ends with NAME for NEWFILE
(zlib-compressed first when the asset name has .compressed.), lays the DATA
chunk out again (assets and the stream's end 16-byte aligned, original
order), fixes the ASET offsets and sizes and the chunk sizes, and
RefPack-compresses the result with the original's header flags.

The output is exactly the original's size. Every shipped stream keeps the
writer within a few bytes of its unread input if the file sits at the end of
the output buffer (in_place_margin), which suggests the game decompresses in
place; a stream that compressed better would then overwrite input it has not
read yet. That is inferred, not tested on its own. So the stream is
lengthened to the original's size by splitting literal runs at its start, and
its margin is checked against the original's. A result larger than the original is
refused: it would need a new size in the disc's file table (sys/fst.bin) and
a check that the game's buffer still fits.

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


def _codes(src):
    """Yield (start, end, unpacked bytes after the code) for each RefPack code."""
    flags = src[0]
    n = 4 if flags & 0x84 else 3
    p = 2 + (n if flags & 0x01 and not flags & 0x04 else 0) + n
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

    The game decompresses an archive in place: the file sits at the end of
    the output buffer and the output grows towards it, so the writer must not
    pass unread input. The shipped archives stay within a few bytes of 0."""
    size = int.from_bytes(src[2:6], "big")
    c = len(src) if file_size is None else file_size
    return min(size - c + end - w for _, end, w in _codes(src))


def fit_in_place(packed, size):
    """Lengthen a RefPack stream to exactly `size` bytes by splitting literal
    runs at its start (each split adds one byte and moves later input earlier)."""
    need = size - len(packed)
    if need < 0:
        raise ValueError("stream is longer than the target")
    out = bytearray(packed[:6])
    last = 6
    for q, end, _ in _codes(packed):
        b0 = packed[q]
        out += packed[last:q]
        if need and 0xE1 <= b0 < 0xFC:              # a run of 8+ literals: 4, then the rest
            out.append(0xE0)
            out += packed[q + 1:q + 5]
            out.append(b0 - 1)
            out += packed[q + 5:end]
            need -= 1
        else:
            out += packed[q:end]
        last = end
    out += packed[last:]
    if need:
        raise ValueError("not enough literal runs to lengthen the stream")
    return bytes(out)


# The game's decoder (0x802F4D54) stages output in a 16 KiB buffer, and no
# shipped stream refers back further than that, so neither does this encoder.
# A stream with longer back-references hangs the game.
WINDOW = 0x4000
CHAIN = 256   # match candidates tried per position

def refpack_compress(data, flags=0x15):
    """RefPack encoder (hash chains, one-step lazy matching); the inverse of refpack()."""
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
                if off > WINDOW:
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
        best_len, best_off = find(i)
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
    first = min(be32(buf, a + 0x18) for a in asets)
    head = bytes(buf[:first])                       # everything before the asset data
    order = sorted(asets, key=lambda a: be32(buf, a + 0x18))
    body = bytearray()
    done = set()
    for a in order:
        off, sz, nm_off = be32(buf, a + 0x18), be32(buf, a + 0x1C), be32(buf, a + 0x20)
        name = bytes(buf[nm_off:buf.index(0, nm_off)]).decode("latin-1")
        data = bytes(buf[off:off + sz])
        for key, new in replacements.items():
            if name.endswith(key):
                data = zlib.compress(new, 9) if ".compressed." in name.lower() else new
                done.add(key)
        while (first + len(body)) % 0x10:
            body.append(0)
        struct.pack_into(">II", buf, a + 0x18, first + len(body), len(data))
        body += data
    missing = set(replacements) - done
    if missing:
        raise ValueError(f"no asset ends with {sorted(missing)}")
    while (first + len(body)) % 0x10:               # the stream ends 16-byte aligned too
        body.append(0)
    head = bytearray(buf[:first])                   # with the updated ASET entries
    total = first + len(body)
    struct.pack_into(">I", head, 4, total)                          # STRM size
    struct.pack_into(">I", head, data_chunk + 4, total - data_chunk)  # DATA size
    return bytes(head + body)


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


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "extract", "replace"):
        sys.exit(__doc__)
    if sys.argv[1] == "replace":
        src, out, pairs = sys.argv[2], sys.argv[3], sys.argv[4:]
        if not pairs or len(pairs) % 2:
            sys.exit(__doc__)
        if "build" not in os.path.normpath(out).split(os.sep):
            sys.exit("write to a folder under build/: the archive is game data")
        raw = open(src, "rb").read()
        new = rebuild(load(src), {pairs[k]: open(pairs[k + 1], "rb").read()
                                  for k in range(0, len(pairs), 2)})
        packed = refpack_compress(new, raw[0] if raw[1] == 0xFB else 0x15)
        if refpack(packed) != new:
            sys.exit("internal error: RefPack round trip failed")
        if len(packed) > len(raw):
            sys.exit(f"the result is {len(packed) - len(raw)} bytes larger than the original, "
                     "and the disc's file table (sys/fst.bin) would need the new size")
        packed = fit_in_place(packed, len(raw))
        if refpack(packed) != new:
            sys.exit("internal error: lengthened stream does not unpack the same")
        margin, orig_margin = in_place_margin(packed), in_place_margin(raw)
        if margin < orig_margin:
            sys.exit(f"the game decompresses in place and this stream would overrun its input "
                     f"(margin {margin}, the original's {orig_margin})")
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        with open(out, "wb") as f:
            f.write(packed)
        print(f"{out}: {len(packed)} bytes (original {len(raw)}), unpacked {len(new)}")
        return
    buf = load(sys.argv[2])
    if sys.argv[1] == "list":
        for nm, h, t, off, sz in assets(buf):
            print(f"{h:08X} {t:04X} {off:08X} {sz:8d} {nm}")
        return
    out = sys.argv[3]
    if "build" not in os.path.normpath(out).split(os.sep):
        sys.exit("extract to a folder under build/: the assets are game data")
    for nm, h, t, off, sz in assets(buf):
        rel = nm.replace("\\", "/").lstrip("./")
        dest = os.path.join(out, rel)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(asset_bytes(buf, off, sz, nm))


if __name__ == "__main__":
    main()
