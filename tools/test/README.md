# Tool smoke test

A repeatable route from a cold boot to each hard-to-reach tool, driven
through ModernGekko's automation folder (`--automation-dir`) with pad input
only: pointer, A, B, D-pad and +. It runs a hidden, muted copy of the game
and never touches `runtime/user`. Results are in `docs/tools-status.md`.

## Files

- `tools-smoke.sh`: boots the test copy, runs the phases below and prints a
  score per tool. `--attach` uses a copy that is already running;
  `PHASES="..."` picks phases.
- `lib.sh`: automation helpers (pad, click, hold, screenshot, save/load
  state, the cheat keyboard). Source it from bash, not zsh: it relies on
  word splitting of `$PTR`.
- `imgdiff.py`: percent of pixels that changed between two screenshots,
  optionally inside a box. `imgstat.py`: mean colour of a box (used to see
  the cheat keyboard).

## Running

```sh
tools/test/tools-smoke.sh                       # about 8 minutes
PHASES="editor beams" tools/test/tools-smoke.sh # reuse build/shots/smoke/smoke_cheats.sav
```

Needs: macOS, a build from `tools/setup.sh`, the extracted game in
`orig/extracted`, Homebrew MoltenVK, and a test user folder
(`USER_DIR`, default `build/testuser`) whose save has a profile in the first
slot. The window is hidden with System Events right after launch; macOS may
ask once to let your terminal control it. Audio is off (`--mute`).
Ball throws use `BOOMBLOX_PULL_FIXED=0.75` (Perfect) so they repeat.

Output goes to `build/shots/smoke/`: a `NAME_ctrl.png` / `NAME_tool.png`
pair per tool and a save state per setup (`smoke_*.sav`). The control run
loads the same state and only aims; the tool run aims and uses the tool. The
printed "changed %" is measured inside a box around the target. Treat it as a
hint and look at the pairs: anything under about 1% is noise, and the runs
that worked scored 4% or more.

## The route

Coordinates are pixels of the 640x368 automation screenshot.

1. **Title screen.** Wait for "Press A and B to Continue" (about 35 s after
   boot; the attract demo starts about 10 s later, and A returns from it).
2. **Cheats.** Press D-pad Up, Right, Down, Left. A keyboard titled "Cheats"
   opens. Type the code and press the green check (425,289); a message box
   confirms, Ok is at (320,190). Do it twice:
   - `Pandoras Blox`: "Unlock all levels!"
   - `Tool Pool`: "Unlocked all toys in Create mode!"
   The keyboard capitalises the first letter and the letter after a space by
   itself, so type lower case. Entering a code again turns it off. Cheats are
   not saved (the game disables saving while one is on), so keep a save
   state taken after this step.
3. **Profile and main menu.** A+B, then the first profile (175,125). Main
   menu: PLAY (195,130), Party (318,120), Create (443,120).
4. **Create level.** Create (443,120), the middle cube (320,185), the first
   scene (200,120), A to skip the intro text. Left panel: Choose Blox
   (75,114), Choose Toy (75,170). Choose Toy has 3 pages; the next-page
   arrow is at (450,300).
   - Page 1, row 2: Bowling Ball, **Laser** (265,200), **Bomb** (358,200), Bouncy Ball.
   - Page 2: **Heavy Bomb** (445,110), **Super Bomb** (nuke icon, 178,200).
   - Page 3, row 2: **Ghost Gun** (178,200), **Laser Hose** (265,200).
   Play is the green arrow (349,62); A on the level card starts play.
5. **Beams.** In Play mode with a few blocks placed in front of the camera,
   point at them and hold A.
6. **Bomb balls.** PLAY, Explore (315,120), Bomb Blox (440,130),
   "Bomb Push 2" (bottom row, 2nd: 230,228), A. Throw at the Point Blox. For
   the Heavy and Super Bomb, press + on the same level in the stack instead
   of A: it opens in the editor, then Choose Toy as above.
7. **Color Wheel.** Party (318,120), Competitive (200,195), Grab (245,262),
   Dismantle (440,195), "Apprentice" (170,165), A, 2 players (227,165), join
   Player 2 (270,155) and player 1 (175,155) on the one remote ("Wii
   Remotes can be shared" here), Play (320,295). Press A to stop the wheel.

Other places these tools appear (found in the level files, not scripted):
Ghost Gun in Adventure → Haunted Night → Spooky Woods (first level "Tricky
Trail" tested by hand); Laser in Explore → Point Blox; Color Wheel in
Adventure → Gorilda Rescue → Rescue (e.g. "Lava Bomb", which starts with
the hand, not the wheel).

## What it has been run against

- 2026-12-26, macOS (Apple silicon), Vulkan/MoltenVK, the RBKE69 module
  built from this tree, `build/testuser` with one profile:
  - Full run from a cold boot (all phases): cheats, editor, bombs (Bomb ball
    only) and colorwheel passed. Beams and the Heavy/Super Bomb failed on that
    run because the Choose Toy click was 8 px too high and opened Choose
    Character; fixed.
  - Second run, `PHASES="editor beams bombs"` (from the first run's
    `smoke_cheats.sav`), after the fix: everything passed. Changed %: Laser 4.5,
    Laser Hose 7.9, Ghost Gun 4.1, Bomb 34.3, Heavy Bomb 23.7, Super Bomb 24.2.
    Color Wheel scored 26.4 on the first run.
  - So every phase has passed, but not all in a single cold-boot run.
- Not run: other window sizes (the pixel to pointer mapping in `lib.sh` is
  calibrated for the default window), a fresh user folder (the profile
  creation and first-run dialogs are not handled), OpenGL or Metal, the
  packaged release build, Windows or Linux.
