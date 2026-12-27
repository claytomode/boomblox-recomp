"""Boot, the mod, speed, and a clean automation record.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import os
import time

import pytest


def test_boots_with_the_mod(g):
    assert g.a.status().get("game_id") == "RBKE69"
    assert any("mod loaded: pullback_throw" in l for l in g.log_lines()), \
        "the pull-back throw mod did not load"


def test_reaches_main_menu_with_cheats(g, cp):
    """Builds (or loads) the first checkpoint: title screen, both cheats,
    profile, main menu. Every later checkpoint starts from it."""
    cp.load("cheats")
    assert not g.state.in_level()


@pytest.mark.perf
def test_full_speed_in_a_busy_level(g, cp):
    """Runs at full speed while a bomb scatters blocks. Fails if this Mac is
    busy (another build, the game open twice): set TEST_SKIP_PERF=1 then."""
    if os.environ.get("TEST_SKIP_PERF") == "1":
        pytest.skip("TEST_SKIP_PERF=1")
    cp.load("bomb")
    g.aim(330, 165)
    g.hold(330, 165, 0.4)
    f0, t0 = g.a.frame(), time.time()
    g.seconds(5)
    fps = (g.a.frame() - f0) / (time.time() - t0)
    speed = float(g.a.status().get("speed", "0"))
    minimum = float(os.environ.get("TEST_MIN_SPEED", "0.9"))
    assert fps >= 60 * minimum, "%.1f frames per second while blocks fall (runner speed %.2f)" \
        % (fps, speed)

