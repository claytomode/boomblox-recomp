"""symbols/RBKE69.txt and mods/sdk/boomblox.h: format checks and tools/re/check_sdk.py.

These read only repository files, so they run in CI. Checks against main.dol
itself are layer 2 (docs/testing-plan.md)."""
import re
import subprocess
import sys

import pytest

LINE = re.compile(r"^([0-9A-F]{8}) ([0-9A-F]{8}) (\S+)  # ([VI]) (.+)$")


def symbol_lines(root):
    for n, line in enumerate((root / "symbols/RBKE69.txt").read_text().splitlines(), 1):
        if line.strip() and not line.startswith("#"):
            yield n, line


def test_every_line_has_the_documented_form(root):
    bad = [f"{n}: {line}" for n, line in symbol_lines(root) if not LINE.match(line)]
    assert not bad, "\n".join(bad[:10])


def test_addresses_are_in_main_memory_and_unique(root):
    seen = {}
    for n, line in symbol_lines(root):
        addr = int(line.split()[0], 16)
        assert 0x80000000 <= addr < 0x81800000, f"line {n}"
        assert addr not in seen, f"line {n} repeats line {seen.get(addr)}"
        seen[addr] = n


def test_repeated_names_are_constructors(root):
    # The header allows a name twice only for overloaded constructors.
    names = {}
    for n, line in symbol_lines(root):
        names.setdefault(line.split()[2], []).append(n)
    for name, lines in names.items():
        if len(lines) > 1:
            parts = name.split("::")
            assert len(parts) >= 2 and parts[-1] == parts[-2], f"{name} on lines {lines}"


def test_dol_symbols_reads_the_file(root):
    from conftest import need
    try:
        import dol
    except ImportError:
        need(False, "capstone is not installed")
    s = dol.Symbols(str(root / "symbols/RBKE69.txt"))
    assert len(s.rows) == sum(1 for _ in symbol_lines(root))
    assert s.name(0x80583890) == "PQRS::ThrowProjectileTool::vtable"


# --- check_sdk ------------------------------------------------------------------------

def check_sdk(root, header, symbols):
    return subprocess.run([sys.executable, str(root / "tools/re/check_sdk.py"), str(header), str(symbols)],
                          capture_output=True, text=True)


def test_the_shipped_header_passes(root):
    r = check_sdk(root, root / "mods/sdk/boomblox.h", root / "symbols/RBKE69.txt")
    assert r.returncode == 0, r.stdout
    assert re.search(r"[1-9]\d* addresses checked, 0 problems", r.stdout)


SYMS = """\
# test symbols
80001000 00000010 Good  # V doc
80002000 00000010 Inferred  # I doc
80003000 00000010 Twice  # V doc
80004000 00000010 Twice  # V doc
"""


@pytest.mark.parametrize("line,problem", [
    ("#define BB_FN_GOOD 0x80001000u /* sym: Good [V] */", None),
    ("#define BB_FN_GOOD 0x80001000u /* sym: Good */", None),
    ("#define BB_FN_INF 0x80002000u /* sym: Inferred [I] */", None),
    ("#define BB_FN_WRONG 0x80001004u /* sym: Good [V] */", "but"),
    ("#define BB_FN_MISSING 0x80005000u /* sym: Nowhere */", "is not in"),
    ("#define BB_FN_TWICE 0x80003000u /* sym: Twice */", "names 2 addresses"),
    ("#define BB_FN_TAG 0x80002000u /* sym: Inferred [V] */", "tagged [V]"),
    ("#define BB_FN_BARE 0x80001000u", "without a sym: comment"),
])
def test_check_sdk_cases(root, tmp_path, line, problem):
    (tmp_path / "syms.txt").write_text(SYMS)
    (tmp_path / "h.h").write_text(line + "\n#define BB_FIELD 0x10u /* offsets are not addresses */\n")
    r = check_sdk(root, tmp_path / "h.h", tmp_path / "syms.txt")
    if problem is None:
        assert r.returncode == 0, r.stdout
    else:
        assert r.returncode == 1 and problem in r.stdout, r.stdout
