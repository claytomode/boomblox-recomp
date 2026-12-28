"""tools/re/dol.py on a small DOL assembled here from hand-written instructions."""
import struct

import pytest

from conftest import need  # noqa: E402

try:
    import capstone  # noqa: F401
except ImportError:
    need(False, "capstone is not installed", module=True)
import dol  # noqa: E402

TEXT = 0x80004000          # text section 0
DATA = 0x80100000          # data section 7
TARGET = 0x80105000        # the address the xref tests look for
R13, R2 = dol.SDA_BASE[13], dol.SDA_BASE[2]


# --- a tiny PowerPC assembler -----------------------------------------------------

def lis(rd, imm):
    return (15 << 26) | (rd << 21) | (imm & 0xFFFF)


def addi(rd, ra, simm):
    return (14 << 26) | (rd << 21) | (ra << 16) | (simm & 0xFFFF)


def ori(ra, rs, uimm):
    return (24 << 26) | (rs << 21) | (ra << 16) | (uimm & 0xFFFF)


def lwz(rd, d, ra):
    return (32 << 26) | (rd << 21) | (ra << 16) | (d & 0xFFFF)


def stw(rs, d, ra):
    return (36 << 26) | (rs << 21) | (ra << 16) | (d & 0xFFFF)


def b(frm, to, link=False):
    return (18 << 26) | ((to - frm) & 0x3FFFFFC) | int(link)


def bc(frm, to, link=False):
    return (16 << 26) | (12 << 21) | ((to - frm) & 0xFFFC) | int(link)   # beq-style


NOP, BLR = 0x60000000, 0x4E800020


def hi_lo(addr):
    """lis/addi halves: the high half is adjusted for a negative low half."""
    lo = addr & 0xFFFF
    return ((addr >> 16) + (1 if lo & 0x8000 else 0)) & 0xFFFF, lo - 0x10000 if lo & 0x8000 else lo


def make_dol(path, words, data=b"\0" * 0x8000):
    text = b"".join(struct.pack(">I", w) for w in words)
    offs, addrs, sizes = [0] * 18, [0] * 18, [0] * 18
    offs[0], addrs[0], sizes[0] = 0x100, TEXT, len(text)
    offs[7], addrs[7], sizes[7] = 0x100 + len(text), DATA, len(data)
    head = struct.pack(">18I18I18I", *offs, *addrs, *sizes) + struct.pack(">III", 0, 0, TEXT)
    path.write_bytes(head.ljust(0x100, b"\0") + text + data)
    return dol.Dol(str(path))


# The program: each case at a known address, so xref results can be checked.
def program():
    h, l = hi_lo(TARGET)
    neg = 0x8010F000                                   # needs lis +1 and a negative addi
    nh, nl = hi_lo(neg)
    code = {}
    words = []

    def at(label, *ws):
        code[label] = TEXT + 4 * len(words)
        words.extend(ws)

    at("lis+addi", lis(3, h), addi(3, 3, l))
    at("lis+addi other reg", lis(4, h), addi(5, 4, l))
    at("lis+addi negative", lis(6, nh), addi(6, 6, nl))
    at("lis+ori", lis(7, TARGET >> 16), ori(7, 7, TARGET & 0xFFFF))
    at("lis+ori other reg", lis(8, TARGET >> 16), ori(9, 8, TARGET & 0xFFFF))
    at("lis+lwz", lis(10, h), lwz(11, l, 10))
    at("lis+stw", lis(12, h), stw(0, l, 12))
    at("blr resets", lis(3, h), BLR, addi(3, 3, l))
    at("b", 0)
    at("bl", 0)
    at("decoy", lis(3, h), addi(3, 3, l + 4))
    words[(code["b"] - TEXT) // 4] = b(code["b"], TARGET)
    words[(code["bl"] - TEXT) // 4] = b(code["bl"], TARGET, link=True)
    return words, code, neg


@pytest.fixture
def prog(tmp_path):
    words, code, neg = program()
    return make_dol(tmp_path / "t.dol", words), words, code, neg


def test_sections_and_reads(prog):
    d, words, _code, _neg = prog
    assert d.text == [(0x100, TEXT, 4 * len(words))]
    assert [s[1] for s in d.sections] == [TEXT, DATA]
    assert d.u32(TEXT) == words[0]
    assert d.u32(TEXT + 4 * len(words) - 4) == words[-1]
    assert d.read(DATA, 4) == b"\0\0\0\0"
    assert d.read(0x90000000, 4) is None and d.u32(0x90000000) is None
    assert d.u32(TEXT + 4 * len(words) - 2) is None          # runs off the section


def test_xref_finds_each_form(prog):
    d, _w, code, _neg = prog
    found = dict((site, how) for site, how in dol.xref(d, TARGET))
    want = {
        code["lis+addi"] + 4: "lis+addi",
        code["lis+addi other reg"] + 4: "lis+addi",
        code["lis+ori"] + 4: "lis+ori",
        code["lis+ori other reg"] + 4: "lis+ori",
        code["lis+lwz"] + 4: "lis+mem",
        code["lis+stw"] + 4: "lis+mem",
        code["b"]: "b",
        code["bl"]: "bl",
    }
    for site, how in want.items():
        assert found.get(site) == how, f"{site:08X}"
    assert code["blr resets"] + 8 not in found
    assert code["decoy"] + 4 not in found


def test_xref_negative_low_half(prog):
    d, _w, code, neg = prog
    assert (code["lis+addi negative"] + 4, "lis+addi") in list(dol.xref(d, neg))


def test_xref_small_data(tmp_path):
    t13, t2 = R13 - 0x20, R2 + 0x7FF0
    d = make_dol(tmp_path / "s.dol", [lwz(3, -0x20, 13), addi(4, 2, 0x7FF0), stw(5, -0x20, 13), BLR])
    assert list(dol.xref(d, t13)) == [(TEXT, "r13 small data"), (TEXT + 8, "r13 small data")]
    assert list(dol.xref(d, t2)) == [(TEXT + 4, "r2 small data")]


def test_xref_conditional_branches(tmp_path):
    tgt = TEXT + 0x40
    d = make_dol(tmp_path / "c.dol", [bc(TEXT, tgt), bc(TEXT + 4, tgt, link=True), b(TEXT + 8, tgt), BLR])
    assert list(dol.xref(d, tgt)) == [(TEXT, "bc"), (TEXT + 4, "bcl"), (TEXT + 8, "b")]


def test_xref_absolute_branch(tmp_path):
    # ba/bla: absolute targets reach only the low and high 32 MB.
    d = make_dol(tmp_path / "abs.dol", [(18 << 26) | 0x100 | 2 | 1, BLR])
    assert list(dol.xref(d, 0x100)) == [(TEXT, "bl")]


def test_xref_li_after_lis_r0(tmp_path):
    # addi rd, 0, simm is li (ra = 0 means the value 0, not r0), and so is a
    # load with ra = 0: neither completes a lis r0.
    h, l = hi_lo(TARGET)
    d = make_dol(tmp_path / "li.dol", [lis(0, h), addi(3, 0, l), lwz(4, l, 0), BLR])
    assert list(dol.xref(d, TARGET)) == []


def test_xref_backward_branch(tmp_path):
    d = make_dol(tmp_path / "back.dol", [NOP, NOP, b(TEXT + 8, TEXT, link=True), BLR])
    assert list(dol.xref(d, TEXT)) == [(TEXT + 8, "bl")]


# --- symbols ------------------------------------------------------------------------

def test_symbols(tmp_path):
    p = tmp_path / "syms.txt"
    p.write_text(
        "# a comment line\n"
        "\n"
        "80004000 00000010 FuncA  # V  a note\n"
        "80004010 00000000 FuncB\n"
        "80004020 00000008 FuncC\textra\n"
    )
    s = dol.Symbols(str(p))
    assert s.name(0x80004000) == "FuncA"
    assert s.name(0x80004008) == "FuncA+0x8"
    assert s.name(0x80004010) == "FuncB"
    assert s.name(0x80004014) is None                 # size 0: only the start
    assert s.name(0x80004020) == "FuncC"
    assert s.name(0x80004028) is None                 # past FuncC's size
    assert s.name(0x80000000) is None
    assert dol.Symbols(None).name(0x80004000) is None


def test_disasm_labels_and_branch_targets(tmp_path, capsys):
    d = make_dol(tmp_path / "d.dol", [addi(3, 0, 1), b(TEXT + 4, TEXT + 0xC, link=True), BLR, BLR])
    p = tmp_path / "syms.txt"
    p.write_text("80004000 0000000C Start\n8000400C 00000004 Callee\n")
    dol.disasm(d, dol.Symbols(str(p)), TEXT, 10, stop_at_blr=True)
    out = capsys.readouterr().out
    assert "Start:" in out
    assert "-> Callee" in out
    assert out.count("blr") == 1                      # stopped at the first blr
    assert "8000400C" not in out


def test_cli_xref(tmp_path, root):
    import subprocess
    import sys
    words, code, _neg = program()
    make_dol(tmp_path / "t.dol", words)
    r = subprocess.run([sys.executable, str(root / "tools/re/dol.py"), "xref", str(tmp_path / "t.dol"),
                        f"0x{TARGET:08X}"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    assert f"{code['bl']:08X}  bl" in r.stdout
