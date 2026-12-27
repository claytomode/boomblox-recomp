"""The pull-back throw mod: strength, grades, cancel, and what the meter shows.

Strength is set per throw through the mod's test control file
(BOOMBLOX_PULL_CTL), so one game session covers every grade. Verdicts come
from game memory (the throw counter, bodies that moved) and from the mod's
own log lines ([pullback] ..., [meter] ...).

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import re

import pytest

from bodies import mark, moved

TARGET = (315, 290)  # the editor level's block cluster


def throw(g, hold=0.4, after=2.0):
    g.aim(*TARGET)
    g.hold(*TARGET, hold)
    g.seconds(after)


def grades(lines, prefix):
    return [int(m.group(1)) for l in lines if l.startswith(prefix)
            for m in [re.search(r"grade=(-?\d+)", l)] if m]


# The game's grade bands start at 26.5% (medium), 43.5% (heavy) and 70%
# (perfect); test well inside each band.
@pytest.mark.parametrize("pct,grade", [(0.22, 0), (0.35, 1), (0.55, 2), (0.85, 3)],
                         ids=["light", "medium", "heavy", "perfect"])
def test_grade_matches_strength(g, cp, session, pct, grade):
    session.set_strength(pct)
    cp.load("editor_ball")
    assert g.state.playing(), "the level is not playing after loading the checkpoint"
    before = g.state.throws()
    log = g.log_mark()
    throw(g)
    lines = g.log_since(log)
    assert g.state.throws() == before + 1, "the throw counter did not go up by one"
    assert any("press at" in l and "pct=%.3f" % pct in l for l in lines), \
        "the mod did not pick up the strength from the control file: %s" % lines
    assert grades(lines, "[pullback] grade=") == [grade], lines
    assert grades(lines, "[meter] result") == [grade], "the meter showed another grade"


def test_meter_charges_then_fades(g, cp, session):
    session.set_strength(0.55)
    cp.load("editor_ball")
    log = g.log_mark()
    throw(g, after=2.5)
    meter = [l for l in g.log_since(log) if l.startswith("[meter]")]
    assert meter == ["[meter] charging", "[meter] result grade=2", "[meter] hidden: faded"], meter


def test_throw_knocks_blocks_over(g, cp, session):
    session.set_strength(0.85)
    cp.load("editor_ball")
    m = mark(g.a)
    throw(g, after=2.5)
    n = moved(g.a, m)
    assert n >= 3, "a perfect throw at the blocks moved only %d bodies" % n


def test_cancel_with_b(g, cp, session):
    """Pressing B while charging cancels: no throw, no grade, meter gone."""
    session.set_strength(0.85)
    cp.load("editor_ball")
    before = g.state.throws()
    log = g.log_mark()
    g.aim(*TARGET)
    g.pad(wii_a=1)
    g.seconds(0.4)
    g.pad(wii_a=1, wii_b=1)
    g.seconds(0.3)
    g.pad(wii_b=1)
    g.seconds(0.2)
    g.pad()
    g.seconds(2)
    lines = g.log_since(log)
    assert "[pullback] cancelled with B" in lines, lines
    assert "[meter] hidden: cancelled" in lines, lines
    assert not grades(lines, "[pullback] grade="), "a cancelled throw got a grade"
    assert g.state.throws() == before, "a cancelled throw was counted"


def test_bomb_detonation_does_not_restart_meter(g, cp, session):
    """Pressing A again to set off a bomb in flight must not bring the meter
    back (fixed in f89f203)."""
    session.set_strength(0.75)
    cp.load("bomb")
    log = g.log_mark()
    g.aim(330, 165)
    g.hold(330, 165, 0.4)
    g.seconds(0.35)
    g.press("wii_a", hold=0.1, after=2.5)     # detonate in flight
    lines = g.log_since(log)
    presses = [l for l in lines if "press at" in l]
    assert len(presses) == 2, "expected the throw and the detonation press: %s" % lines
    meter = [l for l in lines if l.startswith("[meter]")]
    assert meter.count("[meter] charging") == 1, meter
    assert meter[-1].startswith("[meter] hidden"), "the meter was left on screen: %s" % meter
