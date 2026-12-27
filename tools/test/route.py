"""Routes from a cold boot to each place the tests need, as checkpoints.

A checkpoint is a save state, built once per recompiled module and cached in
build/test-cache/<module>/ (never committed: it holds game memory). Each one
is built from an earlier checkpoint, so a fresh cache builds the chain once
and later runs start straight from the save states. Delete the folder, or set
TEST_REBUILD=1, to rebuild them.

Every menu step is checked, not just clicked:
- after the click the screen must change (or a memory condition must hold)
  within a frame budget; a click that does nothing is retried once, and a
  step that still does nothing fails with the step's name;
- the settled screen is compared with a reference fingerprint saved by the
  first good run, so a click that lands on the wrong menu fails at that step
  instead of three steps later.

Coordinates are pixels of the 640x368 automation screenshot; see README.md
for the route in words. This file is part of boomblox-recomp,
GPL-3.0-or-later.
"""

import os

import numpy as np

from harness import Timeout, box_stats, distance, fingerprint

CHANGED = 6.0      # fingerprint distance that counts as "the screen changed"
SETTLED = 2.5      # consecutive fingerprints this close: the screen is still
REFERENCE_MAX = 30.0  # further than this from the reference: wrong screen


class StepFailed(AssertionError):
    pass


class Checkpoints:
    def __init__(self, game, cache_dir, rebuild=False):
        self.g = game
        self.dir = cache_dir
        self.rebuild = rebuild
        self.built = set()
        self.log = []
        os.makedirs(cache_dir, exist_ok=True)

    def path(self, name):
        return os.path.join(self.dir, name + ".sav")

    def get(self, name):
        """Path of the checkpoint's save state, building it if needed."""
        p = self.path(name)
        if os.path.exists(p) and (not self.rebuild or name in self.built):
            return p
        build = BUILDERS[name]
        self.log.append("building checkpoint " + name)
        build(self.g, self)
        self.g.save(p)
        self.built.add(name)
        return p

    def load(self, name):
        self.g.load(self.get(name))
        self.g.seconds(0.3)

    # --- checked steps ------------------------------------------------------

    def step(self, name, act, until=None, frames=420, settle=True, optional=False):
        """Run act(); then wait for `until()` (a memory condition) or, without
        one, for the screen to change. Retry act() once if nothing happened.
        Then wait for the screen to settle and compare it with the reference.
        optional=True: a step that may legitimately change nothing (a
        one-time intro); only the reference check applies."""
        g = self.g
        before = fingerprint(g.screen())
        for attempt in (1, 2):
            act()
            try:
                if until is not None:
                    g.wait_until(until, frames=frames, what=name)
                else:
                    g.wait_until(lambda: distance(fingerprint(g.screen()), before) > CHANGED,
                                 frames=frames, what=name, step=20)
                break
            except Timeout:
                if optional:
                    break
                if attempt == 2:
                    g.shot("FAILED_" + name)
                    raise StepFailed("step '%s': nothing happened after two tries" % name)
        if settle:
            self._settle()
        self._reference(name)

    def _settle(self, frames=240):
        g = self.g
        last = fingerprint(g.screen())
        start = g.a.frame()
        while g.a.frame() - start < frames:
            g.frames(12)
            now = fingerprint(g.screen())
            if distance(now, last) < SETTLED:
                return
            last = now

    def _reference(self, name):
        g = self.g
        fp = fingerprint(g.screen())
        ref = os.path.join(self.dir, "ref_%s.npy" % name)
        if os.path.exists(ref):
            d = distance(fp, np.load(ref))
            self.log.append("step %-22s reference distance %.1f" % (name, d))
            if d > REFERENCE_MAX:
                g.shot("FAILED_" + name)
                raise StepFailed("step '%s': the screen does not look like the reference "
                                 "(distance %.1f > %.1f); see FAILED_%s.png"
                                 % (name, d, REFERENCE_MAX, name))
        else:
            np.save(ref, fp)
            g.shot("ref_" + name)
            self.log.append("step %-22s reference saved" % name)


# --- shared pieces ----------------------------------------------------------

KEYS = {}
for row, y, x0 in (("QWERTYUIOP", 134, 156), ("ASDFGHJKL", 174, 166), ("ZXCVBNM", 213, 187)):
    for i, k in enumerate(row):
        KEYS[k] = (x0 + round(i * 40.0), y)
KEYS.update({"SPACE": (286, 251), "OK": (425, 289)})


def keyboard_up(g):
    """The cheat keyboard's grey frame fills the left edge."""
    rgb, spread = box_stats(g.screen(), 80, 40, 110, 330)
    return spread < 10 and rgb[0] > 160


def type_text(g, text):
    for c in text:
        gx, gy = KEYS["SPACE" if c == " " else c.upper()]
        g.aim(gx, gy, settle=0.35)
        g.press("wii_a", hold=0.15, after=0.3)


def enter_cheat(g, code):
    """From the title screen: Up, Right, Down, Left opens the cheat keyboard."""
    for _ in range(8):
        for d in ("up", "right", "down", "left"):
            g.press("wii_dpad_" + d, hold=0.15, after=0.25)
        g.seconds(1.5)
        if keyboard_up(g):
            type_text(g, code)
            g.click(*KEYS["OK"], after=2)
            g.shot("cheat_" + code.replace(" ", "_"))
            g.click(320, 190, after=1.5)        # the message box's Ok
            return
        # Not on the title screen yet (boot, or the attract demo): A leaves
        # the demo.
        g.press("wii_a", after=3)
    raise StepFailed("the cheat keyboard never opened (cheat '%s')" % code)


def start_level(g, cp, name):
    """Press A on the level card until memory says the level is playing."""
    for _ in range(8):
        try:
            g.wait_until(g.state.playing, frames=90, what="level start")
            return
        except Timeout:
            g.press("wii_a")
    g.shot("FAILED_" + name)
    raise StepFailed("step '%s': the level never started" % name)


def pick_toy(g, cp, page, gx, gy, name):
    """Editor with the toy box: Choose Toy, page, pick, Play, start."""
    cp.step(name + ":choose_toy", lambda: g.click(75, 170))
    for i in range(1, page):
        cp.step("%s:page%d" % (name, i + 1), lambda: g.click(450, 300))
    cp.step(name + ":pick", lambda: g.click(gx, gy))
    cp.step(name + ":play", lambda: g.click(349, 62), until=g.state.in_level, frames=900)
    start_level(g, cp, name)
    g.aim(320, 200)
    g.seconds(3)


# --- checkpoints ------------------------------------------------------------

def build_cheats(g, cp):
    """Cold boot -> both unlock cheats -> first profile -> main menu."""
    g.wait_until(lambda: g.a.frame() > 2000, frames=4000, what="the title screen")
    enter_cheat(g, "pandoras blox")
    enter_cheat(g, "tool pool")
    cp.step("profile_select", lambda: g.press("wii_a", "wii_b", hold=0.3, after=1))
    cp.step("main_menu", lambda: g.click(175, 125))


def build_editor(g, cp):
    """Main menu -> Create -> first scene with five plain blocks."""
    cp.load("cheats")
    cp.step("create_menu", lambda: g.click(443, 120))
    cp.step("create_level", lambda: g.click(320, 185))
    cp.step("scene", lambda: g.click(200, 120), frames=900)
    cp.step("editor", lambda: g.press("wii_a"), frames=120, optional=True)  # intro text
    cp.step("choose_blox", lambda: g.click(75, 114))
    cp.step("plain_block", lambda: g.click(228, 225))
    # Blocks 40 px apart so a click never stacks onto the last one.
    for x, y in ((275, 305), (315, 305), (355, 305), (295, 285), (335, 285)):
        g.click(x, y, after=1.2)
    g.shot("editor")


def build_editor_ball(g, cp):
    """The editor level played with its default toy, the plain ball."""
    cp.load("editor")
    cp.step("ball:play", lambda: g.click(349, 62), until=g.state.in_level, frames=900)
    start_level(g, cp, "ball")
    g.aim(320, 200)
    g.seconds(3)


def editor_tool(page, gx, gy, name):
    def build(g, cp):
        cp.load("editor")
        pick_toy(g, cp, page, gx, gy, name)
    return build


def build_bombblox(g, cp):
    cp.load("cheats")
    cp.step("play_menu", lambda: g.click(195, 130))
    cp.step("explore", lambda: g.click(315, 120))
    cp.step("bomb_blox", lambda: g.click(440, 130))


def build_bomb(g, cp):
    cp.load("bombblox")
    cp.step("bomb_push_2", lambda: g.click(230, 228), until=g.state.in_level, frames=900)
    start_level(g, cp, "bomb")
    g.aim(320, 200)
    g.seconds(3)


def bomb_tool(page, gx, gy, name):
    """Heavy and Super Bomb: + (Edit) on Bomb Push 2, then Choose Toy."""
    def build(g, cp):
        cp.load("bombblox")
        g.aim(230, 228, settle=0.5)
        cp.step(name + ":edit", lambda: g.press("wii_plus"), frames=900)
        cp.step(name + ":intro", lambda: g.press("wii_a"), frames=120, optional=True)
        pick_toy(g, cp, page, gx, gy, name)
    return build


def build_colorwheel(g, cp):
    cp.load("cheats")
    cp.step("party", lambda: g.click(318, 120))
    cp.step("competitive", lambda: g.click(200, 195))
    cp.step("grab", lambda: g.click(245, 262))
    cp.step("dismantle", lambda: g.click(440, 195))
    cp.step("apprentice", lambda: g.click(170, 165), frames=900)
    cp.step("apprentice_card", lambda: g.press("wii_a"))
    cp.step("two_players", lambda: g.click(227, 165))
    g.click(270, 155, after=1)      # join Player 2
    g.click(175, 155, after=1)      # join player 1 (the remote is shared)
    cp.step("colorwheel:play", lambda: g.click(320, 295), until=g.state.in_level, frames=900)
    g.seconds(4)


BUILDERS = {
    "cheats": build_cheats,
    "editor": build_editor,
    "editor_ball": build_editor_ball,
    "laser": editor_tool(1, 265, 200, "laser"),
    "laserhose": editor_tool(3, 265, 200, "laserhose"),
    "ghostgun": editor_tool(3, 178, 200, "ghostgun"),
    "bombblox": build_bombblox,
    "bomb": build_bomb,
    "heavybomb": bomb_tool(2, 445, 110, "heavybomb"),
    "superbomb": bomb_tool(2, 178, 200, "superbomb"),
    "colorwheel": build_colorwheel,
}
