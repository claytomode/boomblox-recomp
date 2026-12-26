# pullback-throw

Throw strength from the mouse instead of an emulated Wii Remote swing: point
at the target, hold left click (A), pull the mouse down to charge, release.

| Pull | Strength | Grade |
|---|---|---|
| none (plain click) | 20% | light |
| about 40 pt | 26.5% | medium |
| about 75 pt | 43.5% | heavy |
| about 155 pt | 70% | perfect |
| 250 pt or more | 100% | perfect |

The game's own thresholds turn strength into grade, speed and rumble.

## How it works

See `docs/throw-mod-design.md`. In short, for RBKE69 revision 0:

- `0x8015A6A8` GetPercent and `0x80158ACC` IsValidThrow are replaced. After a
  release they return the mod's strength and "valid"; otherwise they run the
  original logic.
- Entry hooks on the throw tool's press (`0x80159370`), held (`0x8015969C`) and
  release (`0x80159920`) handlers record the mouse position and latch the
  strength. A return hook on release logs the grade.

The patches only run because of `patches/moderngekko-mod-chunk-fallback.patch`:
without it, calls inside the same recompiled chunk skip mod patches.

## Settings

Environment variables read when the game starts:

- `BOOMBLOX_PULL_FULL`: pull in screen points for full strength (default 250).
- `BOOMBLOX_PULL_FIXED`: force a strength from 0 to 1, for testing.
- `BOOMBLOX_PULL_LOG=1`: log presses, throws and grades to the terminal.

## Status

- Tested headless through automation on the first training level: a plain
  press and release throws, and fixed strengths 0.2, 0.3, 0.5 and 0.85 were
  graded light, medium, heavy and perfect.
- The mouse pull itself has not been tested in play yet.
- macOS only (reads the cursor with `CGEventGetLocation`).
- Pulling down also moves the pointer. Throws with a locked target are not
  affected; a throw without a lock aims where the pointer is at release.
