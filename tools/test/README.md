# Game tests

`tools/test/run.sh` runs the pytest suite in a hidden, muted test copy
(fresh user folder per run, never runtime/user). Results, failure
screenshots, game logs and a JUnit report go to `build/test-results/<time>/`.

- `harness.py`: start/stop the copy; crash and hang detection; waits in
  game frames, not seconds; input, screenshots, save states, log reading.
- `route.py`: checkpoints (save states cached per module in
  `build/test-cache/`, never committed). Every menu step must change the
  screen, retries once, and is compared with a reference picture saved on
  the first good run, so a wrong click fails at the step that went wrong.
- `test_throw.py`: the pull-back mod. Grade for each strength (set per throw
  through `BOOMBLOX_PULL_CTL`), throw counter, meter sequence, B cancel,
  bomb detonation not restarting the meter.
- `test_tools.py`: each tool against an aim-only control (bodies moved).
- `guestcall_test.py` (with `guestcall_mod/`): the guest-call API (host ABI 3) on a
  headless boot, about 25 s.
- `heldport_test.sh` (with `heldport_mod/`): `test_throw.py` with the game's
  `ThrowProjectileTool::OnActivateHeld` replaced by a port of the byte-matched decomp
  that calls the game's functions through the guest-call API. Extra mods for a run go
  in `BOOMBLOX_TEST_EXTRA_MODS`.
- `test_health.py`: boot with the mod, main menu, full speed in a busy
  level (`TEST_SKIP_PERF=1` skips it on a busy Mac).

The older shell version (`tools-smoke.sh`, below) still works and will be
removed once the pytest suite covers all of it.

# Tool smoke test (shell version)

A repeatable route from a cold boot to each hard-to-reach tool, driven
through ModernGekko's automation folder (`--automation-dir`) with pad input
only: pointer, A, B, D-pad and +. It runs a hidden, muted copy of the game
and never touches `runtime/user`. Results are in `docs/tools-status.md`.

## Files

- `tools-smoke.sh`: boots the test copy, runs the phases below and prints
  PASS or FAIL per tool; exits 1 if any failed. `--attach` uses a copy that is already running;
  `PHASES="..."` picks phases.
- `lib.sh`: automation helpers (pad, click, hold, screenshot, save/load
  state, the cheat keyboard). Source it from bash, not zsh: it relies on
  word splitting of `$PTR`.
- `imgstat.py`: mean colour of a box (used to see the cheat keyboard).
  `imgdiff.py`: percent of pixels that changed between two screenshots
  (no longer used for verdicts).
- Verdicts read the game's memory with `tools/gamestate` (`gamestate.py`,
  `bodies.py`); they need numpy (`build/venv`, or set `PY`).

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

Each tool test loads a save state, checks from memory that the level is
playing (no level card or pause menu), marks the physics bodies at rest, and
counts how many moved after the action. The control run loads the same state
and only aims; the tool run aims and uses the tool. A tool passes when it
moves at least `MIN_MOVED` (5) more bodies than the control and, where named,
the level has that tool loaded ("Laser", "Bomb", ...). Levels are started by
pressing A until memory says they are playing, not after a fixed wait.

Screenshots of both runs (`NAME_ctrl.png` / `NAME_tool.png`) and a save
state per setup (`smoke_*.sav`) go to `build/shots/smoke/` for a person to
check.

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
   Remotes can be shared" here), Play (320,295). Press A to stop the colour
   cube, then grab a block of that colour and pull it out. The cube stops on
   a random colour, so the test pulls a red block (250,215), then a blue one
   (285,215).

Other places these tools appear (found in the level files, not scripted):
Ghost Gun in Adventure → Haunted Night → Spooky Woods (first level "Tricky
Trail" tested by hand); Laser in Explore → Point Blox; Color Wheel in
Adventure → Gorilda Rescue → Rescue (e.g. "Lava Bomb", which starts with
the hand, not the wheel).

## What it has been run against

- 2026-12-26, memory verdicts, full run from a cold boot, all phases in one
  go, exit 0. Bodies moved (control → tool): Laser 0 → 19, Laser Hose
  0 → 50, Ghost Gun 0 → 11, Bomb 6 → 103, Heavy Bomb 0 → 112, Super Bomb
  0 → 119, Color Wheel 0 → 6, and each level had the named tool loaded. The
  Color Wheel's margin is thin (a pulled block knocks over only a few
  others); an earlier attached run moved 17.
- The first cold run with memory verdicts failed Bomb and Color Wheel: the
  bomb level was saved on its level card (the A press came too early) and
  the cube stopped on blue. Fixed with `start_level` and the second block.

Earlier runs, with screenshot scores:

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
