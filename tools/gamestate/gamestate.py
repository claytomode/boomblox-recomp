"""Read Boom Blox (USA, RBKE69) game state from memory, for tests that need
to know what the game is doing without looking at screenshots.

    python3 gamestate.py build/auto2          # print the current state

    from automation import Automation
    from gamestate import GameState
    g = GameState(Automation("build/auto2"))
    if g.in_level():
        print(g.gems(), g.gems_total(), g.throws())

Every field below was found by memory scanning and pointer scanning (see
README.md) and checked on at least two levels. Addresses are for RBKE69
revision 0 only.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import sys

from automation import Automation

# Globals in main.dol's bss.
LEVEL = 0x805E40F4      # the running level's session object; 0 outside gameplay
LEVEL_2 = 0x805E40F8    # a second per-level object; 0 outside gameplay
GEM_HUD = 0x805E40E4    # the gem counter shown on the HUD (always allocated)

# Offsets.
LEVEL_THROWS = 0x50     # u32 at [LEVEL]+0x50: throws (shots) used this level
LEVEL_GOALS = 0x134     # [LEVEL]+0x134 -> goal record:
GOAL_GEMS = 0x20        #   +0x20 gems collected
GOAL_GEMS_TOTAL = 0x24  #   +0x24 gems in the level
GOAL_GEMS_LEFT = 0x28   #   +0x28 gems still to collect
GEM_HUD_VALUE = 0x4     # u32 at [GEM_HUD]+0x4: gems the HUD shows


class GameState:
    def __init__(self, auto):
        self.a = auto

    def in_level(self):
        """True during gameplay (not on menus, the title screen or the editor)."""
        return self.a.u32(LEVEL) != 0

    def throws(self):
        p = self.a.u32(LEVEL)
        return self.a.u32(p + LEVEL_THROWS) if p else None

    def _goal(self, off):
        rec = self.a.chain(LEVEL, [LEVEL_GOALS])
        return self.a.u32(rec + off) if rec else None

    def gems(self):
        return self._goal(GOAL_GEMS)

    def gems_total(self):
        return self._goal(GOAL_GEMS_TOTAL)

    def gems_left(self):
        return self._goal(GOAL_GEMS_LEFT)

    def gems_hud(self):
        p = self.a.u32(GEM_HUD)
        return self.a.u32(p + GEM_HUD_VALUE) if p else None

    def summary(self):
        if not self.in_level():
            return {"in_level": False}
        return {
            "in_level": True,
            "throws": self.throws(),
            "gems": self.gems(),
            "gems_total": self.gems_total(),
            "gems_left": self.gems_left(),
            "gems_hud": self.gems_hud(),
        }


if __name__ == "__main__":
    g = GameState(Automation(sys.argv[1] if len(sys.argv) > 1 else "build/auto"))
    for k, v in g.summary().items():
        print("%s=%s" % (k, v))
