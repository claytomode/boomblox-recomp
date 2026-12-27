"""Every tool works with the emulated remote: each one, used on its level,
moves clearly more physics bodies than a control run from the same save
state that only aims, and the level has that tool loaded.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import pytest

from bodies import mark, moved

MIN_MOVED = 5


def beam(g):
    g.aim(315, 290)
    g.hold(315, 290, 2.5)


def ball(g):
    g.aim(330, 165)
    g.hold(330, 165, 0.4)


def grab_pull(g, gx, gy):
    """Hold A on a block and drag it down-left, then let go."""
    g.aim(gx, gy, settle=0.6)
    g.pad(wii_a=1)
    g.seconds(0.4)
    for i in range(10):
        g._ptr = g.ir(gx - 12 * i, gy + 4 * i)
        g.pad(wii_a=1)
        g.seconds(0.1)
    g.seconds(0.5)
    g.aim(gx - 120, gy + 40)


def colorwheel(g):
    """Stop the colour cube with A, then pull a red block and a blue one (the
    cube stops on a random colour; one of them is allowed)."""
    g.seconds(2)
    g.press("wii_a", after=2)
    grab_pull(g, 250, 215)
    g.seconds(1)
    grab_pull(g, 285, 215)


TOOLS = [
    # checkpoint, action, seconds to let things fall, tool name in memory
    ("laser", beam, 2, "Laser"),
    ("laserhose", beam, 2, "Laser Hose"),
    ("ghostgun", beam, 2, "Ghost Gun"),
    ("bomb", ball, 3, "Bomb"),
    ("heavybomb", ball, 3, "Heavy Bomb"),
    ("superbomb", ball, 3, "Super Bomb"),
    ("colorwheel", colorwheel, 1.5, None),
]


def bodies_moved(g, cp, checkpoint, action, wait):
    cp.load(checkpoint)
    assert g.state.playing(), "no level playing after loading " + checkpoint
    m = mark(g.a)
    action(g)
    g.seconds(wait)
    return moved(g.a, m)


@pytest.mark.parametrize("checkpoint,action,wait,tool", TOOLS, ids=[t[0] for t in TOOLS])
def test_tool_moves_bodies(g, cp, checkpoint, action, wait, tool):
    if tool:
        cp.load(checkpoint)
        loaded = g.state.tools()
        assert tool in loaded, "the level has %s loaded, not %s" % (loaded, tool)
    control = bodies_moved(g, cp, checkpoint, lambda g: g.aim(320, 200), wait + 1)
    # The Color Wheel stops on a random colour: allow three attempts.
    tries = 3 if checkpoint == "colorwheel" else 1
    used = []
    for _ in range(tries):
        used.append(bodies_moved(g, cp, checkpoint, action, wait))
        if used[-1] >= control + MIN_MOVED:
            break
    g.shot(checkpoint + "_after")
    assert used[-1] >= control + MIN_MOVED, \
        "bodies moved: control %d, with the tool %s (need %d more)" % (control, used, MIN_MOVED)
