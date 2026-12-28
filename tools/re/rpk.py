#!/usr/bin/env python3
"""List or extract the assets of a Boom Blox .rpk archive (docs/fonts.md, docs/levels.md).

    rpk.py list FILE.rpk
    rpk.py extract FILE.rpk OUTDIR      (OUTDIR must be under build/: game data)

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
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "extract"):
        sys.exit(__doc__)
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
