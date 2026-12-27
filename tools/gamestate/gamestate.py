"""Read Boom Blox (USA, RBKE69) game state from memory, for tests that need
to know what the game is doing without looking at screenshots.

    python3 gamestate.py build/auto2          # print the current state
    python3 gamestate.py build/auto2 playing  # print one field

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

import struct
import sys

from automation import Automation, valid

# Globals in main.dol's bss.
LEVEL = 0x805E40F4      # the running level's session object; 0 outside gameplay
LEVEL_2 = 0x805E40F8    # a second per-level object; 0 outside gameplay
GEM_HUD = 0x805E40E4    # the gem counter shown on the HUD (always allocated)
MENU_PANEL = 0x805E4120  # u8: 1 while a level card or the pause menu covers the level

# Offsets.
LEVEL_THROWS = 0x50     # u32 at [LEVEL]+0x50: throws (shots) used this level
LEVEL_GOALS = 0x134     # [LEVEL]+0x134 -> goal record:
GOAL_GEMS = 0x20        #   +0x20 gems collected
GOAL_GEMS_TOTAL = 0x24  #   +0x24 gems in the level
GOAL_GEMS_LEFT = 0x28   #   +0x28 gems still to collect
GEM_HUD_VALUE = 0x4     # u32 at [GEM_HUD]+0x4: gems the HUD shows

# Tools. The objects hang off different structures in different game modes,
# so they are found by their vtable instead of a pointer chain.
TOOL_CLASSES = {
    0x80583890: "ThrowProjectileTool",  # balls and bombs
    0x80583F70: "BeamTool",             # Laser, Laser Hose, Ghost Gun
}
TOOL_DEF = 0x60         # [tool]+0x60 -> the tool's definition:
TOOL_DEF_NAME = 0x8     #   +0x8 -> its name: "Normal" (ball), "Bomb", "Laser", ...
TOOL_DEF_CLASS = 0x1C   #   +0x1C -> its class name, e.g. "BeamTool"


class GameState:
    def __init__(self, auto):
        self.a = auto

    def in_level(self):
        """True while a level is loaded (not on menus, the title screen or the
        editor). Also true while its level card or the pause menu is up."""
        return self.a.u32(LEVEL) != 0

    def menu_panel(self):
        """True while a level card or the pause menu covers the level."""
        return self.a.read(MENU_PANEL, 1)[0] != 0

    def playing(self):
        """In a level with nothing covering it: input goes to the game."""
        return self.in_level() and not self.menu_panel()

    def tools(self):
        """Names of the tools loaded in this level, e.g. ["Normal"] or
        ["Laser"]. Scans memory (one snapshot, about half a second)."""
        names = []
        for base, buf in self.a.snapshot().items():
            for vt in TOOL_CLASSES:
                pat = struct.pack(">I", vt)
                i = buf.find(pat)
                while i >= 0:
                    if i % 4 == 0:
                        name = self._tool_name(buf, base, base + i)
                        if name and name not in names:
                            names.append(name)
                    i = buf.find(pat, i + 4)
        return names

    def _tool_name(self, buf, base, obj):
        def u32(addr):
            o = addr - base
            if not valid(addr, 4) or not 0 <= o <= len(buf) - 4:
                return self.a.u32(addr) if valid(addr, 4) else 0
            return struct.unpack(">I", buf[o:o + 4])[0]
        d = u32(obj + TOOL_DEF)
        if not valid(d + TOOL_DEF_NAME, 4):
            return None
        p = u32(d + TOOL_DEF_NAME)
        if not valid(p, 32):
            return None
        raw = self.a.read(p, 32).split(b"\0")[0]
        try:
            name = raw.decode("ascii")
        except UnicodeDecodeError:
            return None
        return name if name and name.isprintable() else None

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
            return {"in_level": False, "playing": False}
        return {
            "in_level": True,
            "playing": self.playing(),
            "throws": self.throws(),
            "gems": self.gems(),
            "gems_total": self.gems_total(),
            "gems_left": self.gems_left(),
            "gems_hud": self.gems_hud(),
        }


if __name__ == "__main__":
    g = GameState(Automation(sys.argv[1] if len(sys.argv) > 1 else "build/auto"))
    if len(sys.argv) > 2:
        v = getattr(g, sys.argv[2])()
        print("\n".join(v) if isinstance(v, list) else v)
    else:
        for k, v in g.summary().items():
            print("%s=%s" % (k, v))
