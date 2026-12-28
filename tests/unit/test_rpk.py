"""tools/re/rpk.py on archives built here (no game files)."""
import os
import random
import shutil
import struct
import subprocess
import sys
import zlib

import pytest

import rpk


# --- a synthetic archive ------------------------------------------------------
#
# Same chunk layout as a shipped .rpk (docs/levels.md): STRM header, ASET
# chunks naming each asset by absolute offset and size, a string chunk with
# the names, and one DATA chunk at the end holding the assets on 0x20
# boundaries.

ASET_SIZE = 0x28


def align(n, a=0x20):
    return (n + a - 1) // a * a


def make_archive(files, agrp=False):
    """files: list of (name, bytes). Returns the unpacked STRM stream. With
    agrp, the ASETs sit in an AGRP group, whose 8-byte header the readers
    step into."""
    pre = 16 if agrp else 8
    head = pre + ASET_SIZE * len(files)
    names = b"".join(n.encode("latin-1") + b"\0" for n, _ in files)
    strs_size = align(head + 8 + len(names)) - head
    data_start = head + strs_size
    p = data_start + 8
    placed = []
    for _, data in files:
        p = align(p)
        placed.append(p)
        p += len(data)
    total = align(p)
    buf = bytearray(total)
    buf[0:8] = b"STRM" + struct.pack(">I", total)
    if agrp:
        buf[8:16] = b"AGRP" + struct.pack(">I", 8 + ASET_SIZE * len(files))
    name_off = head + 8
    for k, (name, data) in enumerate(files):
        a = pre + ASET_SIZE * k
        buf[a:a + 8] = b"ASET" + struct.pack(">I", ASET_SIZE)
        struct.pack_into(">II", buf, a + 8, 0x1000 + k, 0x20)          # hash, type
        struct.pack_into(">III", buf, a + 0x18, placed[k], len(data), name_off)
        name_off += len(name) + 1
    buf[head:head + 8] = b"STRS" + struct.pack(">I", strs_size)
    buf[head + 8:head + 8 + len(names)] = names
    buf[data_start:data_start + 8] = b"DATA" + struct.pack(">I", total - data_start)
    for off, (_, data) in zip(placed, files):
        buf[off:off + len(data)] = data
    return bytes(buf)


LEVEL_A = b"level\r\n  layout\r\n    layer = \"\r\naaa\r\n\"\r\n  end\r\nend\r\n" * 3
LAB = b"lab\r\n  name = \"x\"\r\nend\r\n" * 5
LEVEL_C = b"def\r\n  name = \"Normal\"\r\nend\r\n" * 4

FILES = [
    ("levels\\a.lvl", LEVEL_A),
    ("levels\\b.compressed.lab", zlib.compress(LAB, 9)),
    ("levels\\c.lvl", LEVEL_C),
]


@pytest.fixture
def archive():
    return make_archive(FILES)


def contents(buf):
    return {nm: rpk.asset_bytes(buf, off, sz, nm) for nm, _h, _t, off, sz in rpk.assets(buf)}


# --- RefPack ------------------------------------------------------------------

def max_backref(stream):
    """Largest back-reference offset used by a RefPack stream."""
    p, _ = rpk.header_len(stream)
    best = 0
    while p < len(stream):
        b0 = stream[p]
        if b0 < 0x80:
            off = ((b0 & 0x60) << 3) + stream[p + 1] + 1
            lit, p = b0 & 3, p + 2
        elif b0 < 0xC0:
            off = ((stream[p + 1] & 0x3F) << 8) + stream[p + 2] + 1
            lit, p = stream[p + 1] >> 6, p + 3
        elif b0 < 0xE0:
            off = ((b0 & 0x10) << 12) + (stream[p + 1] << 8) + stream[p + 2] + 1
            lit, p = b0 & 3, p + 4
        elif b0 < 0xFC:
            off, lit, p = 0, ((b0 & 0x1F) + 1) * 4, p + 1
        else:
            return best
        best = max(best, off)
        p += lit
    return best


def samples():
    rng = random.Random(1234)
    noise = bytes(rng.randrange(256) for _ in range(5000))
    return {
        "empty": b"",
        "one byte": b"x",
        "three bytes": b"abc",
        "text": LEVEL_A * 20,
        "noise": noise,
        "long run": b"\0" * 5000,                         # matches longer than 1028
        "far repeat": noise[:200] + bytes(rng.randrange(256) for _ in range(20000)) + noise[:200],
        "mixed": (noise[:300] + b"abcd" * 100) * 30,
    }


@pytest.mark.parametrize("name", list(samples()))
def test_refpack_round_trip(name):
    data = samples()[name]
    packed = rpk.refpack_compress(data)
    assert rpk.refpack(packed) == data


@pytest.mark.parametrize("name", list(samples()))
def test_encoder_stays_inside_the_game_window(name):
    # 0x4000 is the game decoder's window (docs/levels.md), written out here so
    # that changing rpk.WINDOW cannot move the expectation with it.
    packed = rpk.refpack_compress(samples()[name])
    assert max_backref(packed) < 0x4000


def test_repeat_exactly_one_window_back_is_not_referenced():
    # A repeat exactly 0x4000 bytes back is just outside the window.
    rng = random.Random(9)
    block = bytes(rng.randrange(256) for _ in range(0x4000))
    packed = rpk.refpack_compress(block + block[:100])
    assert rpk.refpack(packed) == block + block[:100]
    assert max_backref(packed) < 0x4000


def test_far_repeat_is_not_referenced():
    # The repeat sits 20 KB back, past the 16 KiB window: it must come out as
    # literals, so the stream is at least as long as the noise it holds.
    data = samples()["far repeat"]
    assert len(rpk.refpack_compress(data)) > len(data)


def test_compresses_repetitive_data():
    data = b"\0" * 5000
    assert len(rpk.refpack_compress(data)) < 100


@pytest.mark.parametrize("flags,size_len", [(0x10, 3), (0x15, 4), (0x90, 4)])
def test_header_size_field(flags, size_len):
    packed = rpk.refpack_compress(b"hello" * 50, flags)
    assert packed[:2] == bytes([flags, 0xFB])
    assert rpk.header_len(packed) == (2 + size_len, 250)
    assert rpk.refpack(packed) == b"hello" * 50


def test_compressed_size_header_refused():
    with pytest.raises(ValueError):
        rpk.refpack_compress(b"abc", 0x11)


def test_refpack_rejects_bad_streams():
    with pytest.raises(ValueError):
        rpk.refpack(b"STRM\0\0\0\0")
    packed = bytearray(rpk.refpack_compress(b"hello world" * 10))
    packed[5] += 1                                       # wrong unpacked size
    with pytest.raises(ValueError):
        rpk.refpack(bytes(packed))


def test_refpack_decodes_an_overlapping_copy():
    # Hand-written stream: 4 literals "abcd", then copy 8 bytes from 4 back
    # (overlapping), then the end code.
    stream = bytes([0x10, 0xFB, 0, 0, 12, 0xE0]) + b"abcd" + bytes([(8 - 3) << 2, 3, 0xFC])
    assert rpk.refpack(stream) == b"abcd" * 3


def test_refpack_rejects_a_reference_before_the_start():
    stream = bytes([0x10, 0xFB, 0, 0, 3, (3 - 3) << 2 | 0, 0x10, 0xFC])
    with pytest.raises(ValueError):
        rpk.refpack(stream)


# --- in-place margin and lengthening ------------------------------------------

@pytest.mark.parametrize("name", ["text", "noise", "mixed"])
def test_margin_is_never_positive(name):
    assert rpk.in_place_margin(rpk.refpack_compress(samples()[name])) <= 0


@pytest.mark.parametrize("extra", [0, 1, 5, 20])
def test_fit_in_place_lengthens_exactly(extra):
    data = samples()["noise"]
    packed = rpk.refpack_compress(data)
    longer = rpk.fit_in_place(packed, len(packed) + extra)
    assert len(longer) == len(packed) + extra
    assert rpk.refpack(longer) == data
    # Each added byte can cost at most one byte of margin (the CLI checks the
    # result against the original's margin separately).
    assert rpk.in_place_margin(longer) >= rpk.in_place_margin(packed) - extra
    assert rpk.in_place_margin(longer) <= 0


def literal_runs(stream):
    return [((stream[q] & 0x1F) + 1) * 4 for q, _e, _w in rpk._codes(stream) if 0xE0 <= stream[q] < 0xFC]


def test_fit_in_place_splits_each_run_once_first():
    # Two runs of 16 literals separated by a copy. Each could give up three
    # bytes, but needing 2 splits each run once (as the first version of
    # fit_in_place did, so its output stays the same), not the first run twice.
    data = bytes(range(16)) + bytes(range(16)) + bytes(range(100, 116))
    packed = rpk.refpack_compress(data)
    assert literal_runs(packed) == [16, 16]
    longer = rpk.fit_in_place(packed, len(packed) + 2)
    assert rpk.refpack(longer) == data
    assert literal_runs(longer) == [4, 12, 4, 12]
    # With more runs than bytes needed, the earliest runs are split.
    three = bytes(range(16)) * 2 + bytes(range(50, 66)) * 2 + bytes(range(100, 116))
    packed3 = rpk.refpack_compress(three)
    assert literal_runs(packed3) == [16, 16, 16]
    assert literal_runs(rpk.fit_in_place(packed3, len(packed3) + 1)) == [4, 12, 16, 16]
    assert literal_runs(rpk.fit_in_place(packed3, len(packed3) + 2)) == [4, 12, 4, 12, 16]
    # Needing more than one per run goes on, earliest first.
    longest = rpk.fit_in_place(packed, len(packed) + 4)
    assert rpk.refpack(longest) == data
    assert literal_runs(longest) == [4, 4, 4, 4, 4, 12]


def test_fit_in_place_refuses_a_shorter_target():
    packed = rpk.refpack_compress(samples()["noise"])
    with pytest.raises(ValueError):
        rpk.fit_in_place(packed, len(packed) - 1)


def test_fit_in_place_needs_literal_runs():
    packed = rpk.refpack_compress(b"\0" * 5000)          # almost no literals
    with pytest.raises(ValueError):
        rpk.fit_in_place(packed, len(packed) + 50)


@pytest.mark.parametrize("name", ["noise", "mixed", "text"])
@pytest.mark.parametrize("extra", [0, 3, 200, 2000])
def test_fit_to_size(name, extra):
    data = samples()[name]
    packed = rpk.refpack_compress(data)
    if name == "noise" and extra == 2000:
        # 5000 random bytes: at most one extra byte per 4 literals, so 2000 is
        # out of reach, and the error says so.
        with pytest.raises(ValueError, match="cannot pad"):
            rpk.fit_to_size(data, 0x15, len(packed) + extra)
        return
    out = rpk.fit_to_size(data, 0x15, len(packed) + extra)
    assert len(out) == len(packed) + extra and rpk.refpack(out) == data


def test_fit_to_size_pads_data_that_compresses_well():
    # A run of zeros has almost no literal runs to split, so the start is
    # stored uncompressed instead.
    data = b"\0" * 3000
    target = len(rpk.refpack_compress(data)) + 500
    out = rpk.fit_to_size(data, 0x15, target)
    assert len(out) == target and rpk.refpack(out) == data


def test_fit_to_size_refuses_a_larger_result():
    data = samples()["noise"]
    with pytest.raises(ValueError, match="larger than the original"):
        rpk.fit_to_size(data, 0x15, len(data) // 2)


@pytest.mark.parametrize("prefix", [0, 1, 100, 4999, 10000])
def test_literal_prefix_round_trip(prefix):
    data = samples()["mixed"]
    packed = rpk.refpack_compress(data, 0x15, prefix)
    assert rpk.refpack(packed) == data


def test_cli_replace_with_a_file_that_compresses_well(root, tmp_path, workdir, archive):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(archive))
    new = tmp_path / "new.lvl"
    new.write_bytes(b"\0" * len(LEVEL_A))
    r = run_cli(root, "replace", src, workdir / "out.rpk", "a.lvl", new)
    assert r.returncode == 0, r.stderr
    packed = (workdir / "out.rpk").read_bytes()
    assert len(packed) == src.stat().st_size
    assert contents(rpk.refpack(packed))["levels\\a.lvl"] == b"\0" * len(LEVEL_A)


# --- reading archives -----------------------------------------------------------

def test_assets_lists_every_asset(archive):
    listed = list(rpk.assets(archive))
    assert [n for n, *_ in listed] == [n for n, _ in FILES]
    for (name, h, t, off, sz), (_, data) in zip(listed, FILES):
        assert off % 0x20 == 0 and archive[off:off + sz] == data and t == 0x20


def test_asset_bytes_inflates_compressed_assets(archive):
    assert contents(archive) == {"levels\\a.lvl": LEVEL_A, "levels\\b.compressed.lab": LAB,
                                 "levels\\c.lvl": LEVEL_C}


def test_assets_needs_a_strm_chunk():
    with pytest.raises(ValueError):
        list(rpk.assets(b"JUNK\0\0\0\x08"))


def test_load_reads_packed_and_unpacked(tmp_path, archive):
    (tmp_path / "plain.rpk").write_bytes(archive)
    (tmp_path / "packed.rpk").write_bytes(rpk.refpack_compress(archive))
    assert rpk.load(tmp_path / "plain.rpk") == archive
    assert rpk.load(tmp_path / "packed.rpk") == archive


# --- rebuilding -------------------------------------------------------------------

def test_rebuild_without_changes_is_identical(archive):
    assert rpk.rebuild(archive, {}) == archive


def test_rebuild_same_size_changes_only_that_asset(archive):
    new = LEVEL_A.replace(b"aaa", b"bbb")
    out = rpk.rebuild(archive, {"a.lvl": new})
    assert len(out) == len(archive)
    assert contents(out)["levels\\a.lvl"] == new
    diff = [i for i in range(len(out)) if out[i] != archive[i]]
    off = list(rpk.assets(archive))[0][3]
    assert diff and all(off <= i < off + len(new) for i in diff)


@pytest.mark.parametrize("delta", [1, 0x1F, 0x20, 0x21, 300, -1, -0x20, -0x21, -60])
def test_rebuild_keeps_layout_and_alignment(archive, delta):
    new = (LEVEL_A + b"#" * delta) if delta > 0 else LEVEL_A[:delta]
    out = rpk.rebuild(archive, {"a.lvl": new})
    before = list(rpk.assets(archive))
    after = list(rpk.assets(out))
    assert contents(out) == {**contents(archive), "levels\\a.lvl": new}
    assert rpk.be32(out, 4) == len(out)                          # STRM size
    shifts = {a[3] - b[3] for a, b in zip(after[1:], before[1:])}
    assert len(shifts) == 1                                      # later assets move together
    shift = shifts.pop()
    assert shift % 0x20 == 0
    assert len(out) == len(archive) + shift
    for _n, _h, _t, off, _sz in after:
        assert off % 0x20 == 0
    # DATA chunk size follows the stream size.
    data = next(p for p in range(8, len(out) - 4) if out[p:p + 4] == b"DATA")
    assert data + rpk.be32(out, data + 4) == len(out)


def test_rebuild_several_at_once(archive):
    new_a, new_c = LEVEL_A + b"#" * 50, LEVEL_C[:-10]
    out = rpk.rebuild(archive, {"a.lvl": new_a, "c.lvl": new_c})
    assert contents(out) == {**contents(archive), "levels\\a.lvl": new_a, "levels\\c.lvl": new_c}
    assert all(off % 0x20 == 0 for *_x, off, _sz in rpk.assets(out))
    assert rpk.be32(out, 4) == len(out)


@pytest.mark.parametrize("delta", [100, -20])
def test_rebuild_the_last_asset(archive, delta):
    new = (LEVEL_C + b"#" * delta) if delta > 0 else LEVEL_C[:delta]
    out = rpk.rebuild(archive, {"c.lvl": new})
    assert contents(out) == {**contents(archive), "levels\\c.lvl": new}
    assert len(out) % 0x20 == 0 and rpk.be32(out, 4) == len(out)
    assert len(out) >= list(rpk.assets(out))[-1][3] + len(new)


def test_agrp_groups_are_read(archive):
    grouped = make_archive(FILES, agrp=True)
    assert grouped[8:12] == b"AGRP"
    assert contents(grouped) == contents(archive)
    out = rpk.rebuild(grouped, {"a.lvl": LEVEL_A + b"!" * 40})
    assert contents(out)["levels\\a.lvl"] == LEVEL_A + b"!" * 40
    assert contents(out)["levels\\c.lvl"] == LEVEL_C


def test_rebuild_deflates_compressed_assets(archive):
    out = rpk.rebuild(archive, {"b.compressed.lab": b"lab\r\nend\r\n"})
    entry = [a for a in rpk.assets(out) if a[0].endswith(".lab")][0]
    raw = out[entry[3]:entry[3] + entry[4]]
    assert zlib.decompress(raw) == b"lab\r\nend\r\n"


def test_rebuild_refuses_an_ambiguous_name():
    buf = make_archive([("x\\confirmation.screen", b"a" * 10), ("x\\rulesconfirmation.screen", b"b" * 10)])
    with pytest.raises(ValueError, match="matches 2 assets"):
        rpk.rebuild(buf, {"confirmation.screen": b"c"})
    out = rpk.rebuild(buf, {"\\confirmation.screen": b"c"})        # more of the name
    assert contents(out)["x\\confirmation.screen"] == b"c"


def test_rebuild_refuses_two_names_for_one_asset(archive):
    with pytest.raises(ValueError, match="same asset"):
        rpk.rebuild(archive, {"a.lvl": b"1", "\\a.lvl": b"2"})


def test_rebuild_refuses_a_missing_name(archive):
    with pytest.raises(ValueError, match="no asset ends with"):
        rpk.rebuild(archive, {"zzz.lvl": b"1"})


def test_rebuild_needs_data_at_the_end(archive):
    broken = bytearray(archive)
    data = broken.index(b"DATA")
    struct.pack_into(">I", broken, data + 4, rpk.be32(broken, data + 4) - 0x20)
    with pytest.raises(ValueError, match="DATA"):
        rpk.rebuild(bytes(broken), {})


# --- the build/ guard ---------------------------------------------------------------

def test_under_build(root):
    b = root / "build"
    assert rpk.under_build(str(b / "x.rpk"))
    assert rpk.under_build(str(b / "a" / "b" / "c"))
    assert not rpk.under_build(str(b))
    assert not rpk.under_build(str(root / "docs" / "build" / "x"))
    assert not rpk.under_build(str(b / ".." / "docs" / "x"))
    assert not rpk.under_build(os.path.join(os.sep, "tmp", "build", "x"))


def test_under_build_follows_symlinks(root, tmp_path):
    d = root / "build" / "unit-tmp" / f"link-{os.getpid()}"
    d.mkdir(parents=True, exist_ok=True)
    link = d / "outside"
    try:
        if link.is_symlink():
            link.unlink()
        link.symlink_to(tmp_path, target_is_directory=True)
        assert not rpk.under_build(str(link / "x.rpk"))
    finally:
        shutil.rmtree(d, ignore_errors=True)


# --- the command line ---------------------------------------------------------------

def run_cli(root, *args):
    return subprocess.run([sys.executable, str(root / "tools/re/rpk.py"), *map(str, args)],
                          capture_output=True, text=True)


@pytest.fixture
def workdir(root):
    d = root / "build" / "unit-tmp" / f"rpk-{os.getpid()}"
    d.mkdir(parents=True, exist_ok=True)
    yield d
    shutil.rmtree(d, ignore_errors=True)


def test_cli_replace(root, tmp_path, workdir, archive):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(archive))
    new = tmp_path / "new.lvl"
    new.write_bytes(LEVEL_A[:-20])                          # smaller: compresses no worse
    out = workdir / "out.rpk"
    r = run_cli(root, "replace", src, out, "levels/a.lvl", new)
    assert r.returncode == 0, r.stderr
    packed = out.read_bytes()
    assert len(packed) == src.stat().st_size
    assert rpk.in_place_margin(packed) >= rpk.in_place_margin(src.read_bytes())
    assert contents(rpk.refpack(packed))["levels\\a.lvl"] == LEVEL_A[:-20]


def test_cli_refuses_a_worse_margin(root, tmp_path, workdir):
    # The original holds random data first and zeros last, so its stream ends
    # in a few short codes and its margin is good. Swapping the two (zeros
    # first, random last) packs to about the same size but leaves the random
    # literals to the end, where the writer would overrun them: refused.
    rng = random.Random(7)
    noise = bytes(rng.randrange(256) for _ in range(3000))
    zeros = b"\0" * 3000
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(make_archive([("a.bin", noise), ("c.bin", zeros)])))
    (tmp_path / "z").write_bytes(zeros)
    (tmp_path / "n").write_bytes(noise)
    r = run_cli(root, "replace", src, workdir / "out.rpk", "a.bin", tmp_path / "z", "c.bin", tmp_path / "n")
    assert r.returncode != 0 and "in-place margin" in r.stderr, r.stderr
    assert not (workdir / "out.rpk").exists()


def test_cli_refuses_a_larger_result(root, tmp_path, workdir, archive):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(archive))
    new = tmp_path / "new.lvl"
    rng = random.Random(5)
    new.write_bytes(bytes(rng.randrange(256) for _ in range(4000)))
    r = run_cli(root, "replace", src, workdir / "out.rpk", "a.lvl", new)
    assert r.returncode != 0 and "larger than the original" in r.stderr
    assert not (workdir / "out.rpk").exists()


@pytest.mark.parametrize("case", ["outside build", "missing source", "not refpack",
                                  "odd pairs", "same name twice", "unknown name"])
def test_cli_errors_are_one_line(root, tmp_path, workdir, archive, case):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(archive))
    new = tmp_path / "new.lvl"
    new.write_bytes(b"x")
    out = workdir / "out.rpk"
    args = {
        "outside build": ("replace", src, tmp_path / "out.rpk", "a.lvl", new),
        "missing source": ("replace", tmp_path / "nope.rpk", out, "a.lvl", new),
        "not refpack": ("replace", new, out, "a.lvl", new),
        "odd pairs": ("replace", src, out, "a.lvl"),
        "same name twice": ("replace", src, out, "a.lvl", new, "a.lvl", new),
        "unknown name": ("replace", src, out, "zzz.lvl", new),
    }[case]
    r = run_cli(root, *args)
    assert r.returncode != 0
    assert "Traceback" not in r.stderr


def test_cli_extract(root, tmp_path, workdir, archive):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(rpk.refpack_compress(archive))
    r = run_cli(root, "extract", src, workdir / "x")
    assert r.returncode == 0, r.stderr
    assert (workdir / "x/levels/a.lvl").read_bytes() == LEVEL_A
    assert (workdir / "x/levels/b.compressed.lab").read_bytes() == LAB
    r = run_cli(root, "extract", src, tmp_path / "x")
    assert r.returncode != 0 and not (tmp_path / "x").exists()


def test_cli_extract_strips_leading_dots(root, tmp_path, workdir):
    src = tmp_path / "dots.rpk"
    src.write_bytes(make_archive([("..\\..\\..\\escaped.txt", b"x")]))
    r = run_cli(root, "extract", src, workdir / "x")
    assert r.returncode == 0, r.stderr
    assert (workdir / "x" / "escaped.txt").read_bytes() == b"x"


def test_cli_extract_refuses_names_leaving_build(root, tmp_path, workdir):
    src = tmp_path / "evil.rpk"
    name = "a" + "\\.." * 8 + "\\escaped.txt"
    src.write_bytes(make_archive([(name, b"x")]))
    r = run_cli(root, "extract", src, workdir / "x")
    assert r.returncode != 0 and "outside" in r.stderr
    assert not (root / "escaped.txt").exists() and not (root.parent / "escaped.txt").exists()


def test_cli_list(root, tmp_path, archive):
    src = tmp_path / "Levels.rpk"
    src.write_bytes(archive)
    r = run_cli(root, "list", src)
    assert r.returncode == 0
    assert [line.split()[-1] for line in r.stdout.splitlines()] == [n for n, _ in FILES]
