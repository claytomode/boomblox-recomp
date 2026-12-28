"""tools/re/lvl.py: the text format and the layout rules (docs/level-format.md).

The levels here are made up; they use the format's real keys."""
from collections import defaultdict

import pytest

import lvl


def crlf(text):
    return text.replace("\n", "\r\n")


# --- the text format ------------------------------------------------------------

def test_parse_groups_keys_and_source():
    src, root = lvl.parse(crlf('#levels\\x.lvl\nlevel\n  name = "Test"\n  par = 3\nend\n'))
    assert src == "levels\\x.lvl"
    assert root == [("level", [("name", "Test"), ("par", 3)])]


@pytest.mark.parametrize("text,want", [
    ('"hello"', "hello"),
    ('""', ""),
    ("12", 12),
    ("-4", -4),
    ("0x40", 0x40),
    ("1.5", 1.5),
    ("-0.25", -0.25),
    ("true", True),
    ("false", False),
    ("1, 2, 3", [1, 2, 3]),
    ("0.5, -1, true", [0.5, -1, True]),
    ("bare_word", "bare_word"),
    ('"a, b"', "a, b"),          # a comma inside a string is not a list
])
def test_values(text, want):
    _, root = lvl.parse(f"g\nk = {text}\nend\n")
    got = root[0][1][0][1]
    assert got == want and type(got) is type(want)


def test_backslashes_are_kept_as_written():
    # Paths in the files use backslashes; the reader does not unescape them.
    src, root = lvl.parse('#.\\levels\\x.lvl\ng\n  path = "a\\b\\\\c"\nend\n')
    assert src == ".\\levels\\x.lvl"
    assert root == [("g", [("path", "a\\b\\\\c")])]


def test_repeated_keys_keep_order():
    _, root = lvl.parse("g\n  layer = \"a\"\n  layer = \"b\"\n  layer = \"c\"\nend\n")
    assert lvl.get(root[0][1], "layer") == ["a", "b", "c"]


def test_multiline_string():
    _, root = lvl.parse(crlf('layout\n  layer = "\naaa\n.b.\n"\n  default = "N"\nend\n'))
    layout = root[0][1]
    assert lvl.get(layout, "layer") == ["\naaa\n.b.\n"]
    assert lvl.get(layout, "default") == ["N"]


def test_nested_groups():
    _, root = lvl.parse("a\n  b\n    c\n      k = 1\n    end\n  end\nend\n")
    assert root == [("a", [("b", [("c", [("k", 1)])])])]


def test_empty_group_and_blank_lines():
    _, root = lvl.parse("\n\na\n\nend\n\n")
    assert root == [("a", [])]


def test_bare_cr_line_endings():
    _, root = lvl.parse("a\rk = 1\rend\r")
    assert root == [("a", [("k", 1)])]


@pytest.mark.parametrize("text,msg", [
    ("end\n", "without a group"),
    ("a\nk = 1\n", "not closed"),
    ("a\n!!\nend\n", "cannot parse"),
])
def test_parse_errors(text, msg):
    with pytest.raises(ValueError, match=msg):
        lvl.parse(text)


def test_load_reads_latin1(tmp_path):
    p = tmp_path / "x.lvl"
    p.write_bytes(crlf('g\n  name = "caf\xe9"\nend\n').encode("latin-1"))
    assert lvl.load(p)[1] == [("g", [("name", "caf\xe9")])]


def test_walk_and_kind():
    _, root = lvl.parse('g\n  s = "x"\n  t = "a\nb"\n  n = 1\n  f = 1.0\n  b = true\n  l = 1, 2\n  h\n  end\nend\n')
    out = defaultdict(set)
    lvl.walk(root, "", out)
    assert dict(out) == {"g": {"group"}, "g/s": {"string"}, "g/t": {"text"}, "g/n": {"int"},
                         "g/f": {"float"}, "g/b": {"bool"}, "g/l": {"list2"}, "g/h": {"group"}}


# --- the layout grid ----------------------------------------------------------------

def layout(*layers, legend=None, default=None):
    lines = ["layout"]
    for k, v in (legend or {}).items():
        lines.append(f'  {k} = "{v}"')
    if default is not None:
        lines.append(f'  default = "{default}"')
    for layer in layers:
        lines.append(f'  layer = "\n{layer}\n"')
    lines.append("end")
    return "\n".join(lines)


def level(layouts, defs=("Normal", "Bomb", "Wood")):
    text = "".join(f'def\n  name = "{d}"\nend\n' for d in defs)
    text += "level\n" + "\n".join(layouts) + "\nend\n"
    return lvl.parse(crlf(text))[1]


def grid(*layers):
    _, root = lvl.parse(crlf(layout(*layers)))
    return lvl.layout_grid(root[0][1])


def test_grid_axes():
    cells, mx, my, mz = grid("ab\nc.", "..\n.d")
    assert cells == {(0, 0, 0): "a", (1, 0, 0): "b", (0, 0, 1): "c", (1, 1, 1): "d"}
    assert (mx, my, mz) == (1, 1, 1)


def test_grid_dot_and_space_are_empty_tilde_counts_toward_extent():
    cells, mx, my, mz = grid("a. ~")
    assert cells == {(0, 0, 0): "a"}
    assert mx == 3


def test_grid_leading_whitespace():
    # Leading whitespace is skipped up to (not past) a second newline, so one
    # leading blank line is dropped but a second one becomes row 0.
    _, root = lvl.parse('layout\n  layer = "\n\nab"\nend\n')
    cells, *_ = lvl.layout_grid(root[0][1])
    assert cells == {(0, 0, 1): "a", (1, 0, 1): "b"}
    _, root = lvl.parse('layout\n  layer = "   ab"\nend\n')
    cells, *_ = lvl.layout_grid(root[0][1])
    assert cells == {(0, 0, 0): "a", (1, 0, 0): "b"}


# --- merging cells into blocks ------------------------------------------------------

def blocks(lay, **kw):
    return lvl.layout_blocks(level([lay], **kw))[0]


def test_run_along_x_is_one_block():
    assert blocks(layout("aaa", legend={"a": "Normal"})) == [("Normal", (0, 0, 0), (3, 1, 1), "a")]


def test_lowercase_does_not_stack_across_layers():
    got = blocks(layout("a", "a", legend={"a": "Normal"}))
    assert got == [("Normal", (0, 0, 0), (1, 1, 1), "a"), ("Normal", (0, 1, 0), (1, 1, 1), "a")]


def test_capitals_stack_across_layers():
    got = blocks(layout("A", "A", "A", legend={"a": "Normal"}))
    assert got == [("Normal", (0, 0, 0), (1, 3, 1), "A")]


def test_run_along_z():
    assert blocks(layout("a\na\na", legend={"a": "Normal"})) == [("Normal", (0, 0, 0), (1, 1, 3), "a")]


def test_box_from_the_start_cell():
    # Runs are measured from the start cell only: a 2x2 square becomes one
    # 2-wide, 2-deep block.
    assert blocks(layout("aa\naa", legend={"a": "Normal"})) == [("Normal", (0, 0, 0), (2, 1, 2), "a")]


def test_l_shape_takes_the_whole_box():
    # The block at (0,0,0) takes the x run (2) and the z run from the start
    # cell (3), then clears the whole 2x3 box, empty cells included: an L of
    # four cells becomes one 2x3 block.
    got = blocks(layout("aa\na.\na.", legend={"a": "Normal"}))
    assert got == [("Normal", (0, 0, 0), (2, 1, 3), "a")]


def test_different_letters_split_runs():
    got = blocks(layout("aab", legend={"a": "Normal", "b": "Bomb"}))
    assert got == [("Normal", (0, 0, 0), (2, 1, 1), "a"), ("Bomb", (2, 0, 0), (1, 1, 1), "b")]


def test_legend_is_case_insensitive():
    got = blocks(layout("A", legend={"a": "Normal"}))
    assert got[0][0] == "Normal"


def test_unknown_letter_uses_default():
    assert blocks(layout("z", default="Wood")) == [("Wood", (0, 0, 0), (1, 1, 1), "z")]


def test_unknown_letter_without_default_makes_nothing():
    assert blocks(layout("z")) == []


def test_legend_entry_not_a_def_is_dropped():
    # "Glass" is not a def of this level, so 'g' falls back to the default.
    assert blocks(layout("g", legend={"g": "Glass"}, default="Wood"))[0][0] == "Wood"


def test_default_not_a_def_makes_nothing():
    assert blocks(layout("z", default="Glass")) == []


def test_only_letters_make_blocks():
    assert blocks(layout("1#", default="Wood")) == []


def test_every_layout_group_is_read():
    lv = level([layout("a", legend={"a": "Normal"}), layout("bb", legend={"b": "Bomb"})])
    got, ext = lvl.layout_blocks(lv)
    assert [b[0] for b in got] == ["Normal", "Bomb"]
    assert ext == (1, 0, 0)


def test_a_square_layer_and_one_on_top():
    lay = layout("aaa\naaa\naaa", "...\n.b.\n...", legend={"a": "Normal", "b": "Bomb"})
    got, ext = lvl.layout_blocks(level([lay]))
    assert [(b[0], b[2]) for b in got] == [("Normal", (3, 1, 3)), ("Bomb", (1, 1, 1))]
    assert ext == (2, 1, 2)


def test_the_guide_example(root):
    # docs/level-format.md section 8 was played in the game: 3 MobileBlocks
    # (the "Plain" slabs) and 1 GoalBlock. Read it from the guide so the two
    # cannot drift apart.
    doc = (root / "docs/level-format.md").read_text()
    section = doc[doc.index("## 8. "):]
    example = section.split("```")[1].lstrip("\n")
    _src, lv = lvl.parse(example)
    got, _ext = lvl.layout_blocks(lv)
    assert sorted(b[0] for b in got) == ["Goal", "Plain", "Plain", "Plain"]
