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
  build/auto` prints them; `python3 gamestate.py build/auto playing` prints
  one.
- `bodies.py`: counts physics bodies that moved (below). Needs numpy.
- `scan.py`: memory scanner. Snapshot, change something in the game, keep
  the addresses whose value matches what the HUD shows; repeat.
- `pointers.py`: pointer scanner. Finds chains from the game's static data to
  a heap address, so a value can be found again after a restart or level load.
  Needs numpy.

## Fields

| Field | Where | Checked on |
|---|---|---|
| In a level | `u32[0x805E40F4] != 0` (also `0x805E40F8`); 0 on menus, the title screen, level select and the editor | 9 states: menus, title, editor, 4 levels |
| Menu panel up | `u8[0x805E4120]`: 1 while a level card or the pause menu covers the level | level card (2 levels), pause menu, 6 gameplay and menu states |
| Playing | in a level and no menu panel | 10 states |
| Tools loaded | objects with a tool vtable (`0x80583890` ThrowProjectileTool, `0x80583F70` BeamTool); `[[tool + 0x60] + 0x8]` is the tool's name: `Normal` (the ball), `Bomb`, `Heavy Bomb`, `Super Bomb`, `Laser`, `Laser Hose`, `Ghost Gun`; `[[tool + 0x60] + 0x1C]` its class name | 8 levels, one per tool |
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

## Bodies that moved

`bodies.py` finds Havok's rigid body transforms by their shape (three unit,
perpendicular rotation columns and a translation, 16-byte aligned) in a
snapshot, with no pointer chain. `mark` keeps the ones that do not change at
all over half a second, which leaves out animated characters and the
camera; `moved` counts how many of those have since moved more than a
quarter of a block. Two runs from the same save state have their bodies at
the same addresses, so a tool test compares a run that uses the tool with
one that only aims. On "Bomb Push 2" the control moves 3 bodies and a bomb
about 100; `moving` counts transforms changing right now. Each call takes
about a second.

## Not found yet

- **Level name.** Level configs are in memory as text (`name =
  "$LEVELNAME_MED_FLOATING_CASTLE"` for Hover Manor, `$LEVELNAME_TUTORIAL_GOAL`
  for the gem-towers level), but no short pointer chain from the level objects
  reaches a copy of the name.
- **A pointer chain to the equipped tool.** Tool objects are created when
  play starts (none while the level card is up) and hang off different
  structures in different modes: `[[[0x805E3DE8] + 0x10] + 0x34]` reaches the
  tool in Adventure, training and editor test levels but not in Explore, so
  `tools()` scans for tool vtables instead. Levels with several tools list
  all of them. Tool classes other than the two above (the Party grab hand,
  the Color Wheel) are not identified yet.
