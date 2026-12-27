# pullback-throw

Throw strength from the mouse instead of an emulated Wii Remote swing: point
at the target, hold left click (A), pull the mouse down to charge, release.

| Pull | Strength | Grade |
|---|---|---|
| none (plain click) | 20% | light |
| about 20 pt | 26.5% | medium |
| about 75 pt | 43.5% | heavy |
| about 155 pt | 70% | perfect |
| 250 pt or more | 100% | perfect |

The game's own thresholds turn strength into grade, speed and rumble.

## Meter

While A is held, a gauge at the right of the game image fills from the bottom
in the current grade's color (the colors the game's tutorial uses), with
notches at the grade thresholds. Above it, the grade's name is drawn the way
the game draws titles: Baveuse with its outline font underneath, using the
game's own strings ("Light Throw!", "Medium Throw!", "Strong Throw!",
"Power Throw!!"). After a throw it shows the game's grade for about a second
and fades out.

The font and strings are read at load time from `Font.rpk` and `pqrs.loc` on
the player's disc (`bbfont.c`, see `docs/fonts.md`). Set `BOOMBLOX_LANG` to
`fr-us` or `es-us` for French or Spanish labels. Drawing uses the runtime's
overlay API (`patches/*mod-overlay*.patch`).

## Cancelling

Press B (right click or X) while charging and the game drops the throw: no
ball is thrown when you let go. That is the game's own behavior; the mod
watches the Wii Remote's B button (a u16 at `+0x54` in the tool's controller
object, reached through `tool+0x44 -> +0x8 -> +0xC`) and hides the meter at
once. As a backstop, if the game never asks for the strength on release, the
mod treats it as no throw and shows no grade.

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
- `BOOMBLOX_PULL_RAMP`: with `BOOMBLOX_PULL_FIXED`, fill the meter to that strength over this many
  frames instead of at once, like a real pull (used to record the README GIF).
- `BOOMBLOX_PULL_LOG=1`: log presses, throws and grades to the terminal.

## Status

- Tested headless through automation on the first training level: a plain
  press and release throws, and fixed strengths 0.2, 0.3, 0.5 and 0.85 were
  graded light, medium, heavy and perfect.
- The meter and label were checked in window captures at several strengths.
- Played on macOS: the mouse pull, the meter and the cursor hold work as
  intended.
- Cursor access is per platform (`cursor_*.c`): Quartz on macOS, user32 on
  Windows (scaled by system DPI), X11 on Linux (libX11 loaded at run time;
  pure Wayland cannot read the global cursor, so the pull falls back to a
  light throw there). Only macOS has been run. The Windows build was
  cross-compiled with mingw-w64 without warnings and the X11 file was
  checked against Xlib headers; neither has been run.
- While charging, the cursor is held at the press point and the movement is
  added to the pull, so the pointer stays on the target.
