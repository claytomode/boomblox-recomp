# Game state from memory

Tests read what the game is doing straight from its memory instead of
looking at screenshots. A full 88 MB snapshot takes about 0.4 s, a single
value a few milliseconds, and nothing depends on rendering, so this also
works with a hidden window.

All addresses are for Boom Blox USA, revision 0 (`RBKE69`).

## Files

- `automation.py`: drive a running game through its automation folder
  (`--automation-dir`): input, save states, screenshots, memory reads and
  pointer chains. Standard library only.
- `gamestate.py`: named game state fields (below). `python3 gamestate.py
  build/auto` prints them.
- `scan.py`: memory scanner. Snapshot, change something in the game, keep
  the addresses whose value matches what the HUD shows; repeat.
- `pointers.py`: pointer scanner. Finds chains from the game's static data to
  a heap address, so a value can be found again after a restart or level load.
  Needs numpy.

## Fields

| Field | Where | Checked on |
|---|---|---|
| In a level | `u32[0x805E40F4] != 0` (also `0x805E40F8`); 0 on menus, the title screen, level select and the editor | 9 states: menus, title, editor, 4 levels |
| Throws used | `u32[[0x805E40F4] + 0x50]` | Hover Manor (0 → 1 → 2 → 5), Tutorial Goal (1 → 2), matched to the HUD |
| Gems collected | `u32[[[0x805E40F4] + 0x134] + 0x20]` | Hover Manor, Tutorial Goal, matched to the HUD |
| Gems in the level | `... + 0x24` | 8 on Hover Manor, 32 on Tutorial Goal |
| Gems left | `... + 0x28` | 3/8 and 23/32 |
| Gems on the HUD | `u32[[0x805E40E4] + 0x4]` | same as gems collected |

Levels without gems (editor test levels) have no goal record; the gem fields
return `None` there.

## How they were found

1. `scan.py`: on Hover Manor, take a snapshot with 0 throws, throw, keep the
   addresses holding 1, throw again, keep those holding 2: two addresses left.
   Gems the same way, against the HUD's counter.
2. `pointers.py`: trace each address back to `main.dol`'s bss. Every field
   leads to the globals at `0x805E40E0`–`0x805E40FF`.
3. Load another level (the gem-towers training level) and check that the same
   chains read the right values there.

## Not found yet

- **Level name.** Level configs are in memory as text (`name =
  "$LEVELNAME_MED_FLOATING_CASTLE"` for Hover Manor, `$LEVELNAME_TUTORIAL_GOAL`
  for the gem-towers level), but no short pointer chain from the level objects
  reaches a copy of the name.
- **Active tool.** `[[[0x805E40F8] + 0xA4] + 0x24] + 0xD0` pointed at the throw
  tool right after a throw (vtable `0x80583890`, the ThrowProjectileTool) but
  is 0 in freshly loaded levels, so it looks like "tool in use" rather than
  "tool equipped". The throw mod logs the tool's address with
  `BOOMBLOX_PULL_LOG=1`, which helps trace others.
