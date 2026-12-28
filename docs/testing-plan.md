# Testing plan

A plan for tests that catch regressions in the tools, the SDK header and the mods
without a 40-minute game run. It is a plan: nothing here is built yet. Adjust it before
work starts.

## Where we are

- **The game suite** (`tools/test/`, pytest) boots the real game. It checks the throw mod
  (grades, meter, cancel, bomb), each tool against an aim-only control, boot and full
  speed. It is thorough but slow: a full run took over 40 minutes and was stopped. It
  also has flaky steps: once, a mistyped cheat code left levels locked and the run
  failed far from the cause.
- **The tools added in the decomp work** (`tools/re/rpk.py`, `lvl.py`, `dol.py`,
  `check_sdk.py`, `classes.py`, `binmap.py`) have no tests at all. They were checked by
  hand and by audits, once.
- **There is no CI.**

The aim is a fast check on every push, a short local check before merging, and the full
suite only now and then.

## What may go into the repo

- **Allowed:** hand-written snippets and made-up files. Examples: a few PowerPC
  instructions written for a test, a tiny `.rpk` built by the test, a short level written
  for a test, a fake DOL header.
- **Allowed:** facts about the game files, such as hashes, sizes, counts and addresses
  (`Levels.rpk` unpacks to 1,118,064 bytes; Bomb Push 2 has 84 + 6 blocks).
- **Allowed:** code and data copied from the game when a test needs real input, such as
  instructions from `main.dol` or a level file. Say in the test where it came from.
- **Not allowed:** assets (textures, models, audio, movies, fonts) and copies of the
  disc's files (`main.dol`, the `.rpk` archives, disc images), as in
  [decomp-plan.md](decomp-plan.md).

Tests that need the disc's files find them in `orig/extracted` and skip when they are
missing, so CI never has them.

## The layers

| Layer | Runs where | Needs | Time | When |
|---|---|---|---|---|
| 1. Unit | CI and local | nothing from the game | seconds | every push |
| 2. Real files | local | `orig/extracted` | under a minute | before merging tool changes |
| 3. Short game check | local | the game | about 10 minutes | before merging; replaces the full suite there |
| 4. Full suite | local | the game | 40+ minutes | before a release or a toolchain bump |

### Layer 1: unit tests (CI)

Plain pytest in a new `tests/unit/` folder, so it stays apart from the game suite. No
numpy and no game. Planned tests:

- **`rpk.py`:**
  - The encoder round-trips random and repetitive data, never refers back 0x4000 bytes
    or more, and uses each code form within its limits.
  - `refpack` decodes hand-made streams, including the end code and long copies.
  - `fit_in_place` lengthens a stream to an exact size and still decodes the same.
  - `rebuild` on a made-up archive (STRM, AGRP, ASET, STRS and DATA chunks built by the
    test):
    - a no-change rebuild is identical;
    - growing, shrinking and replacing the last asset keep every later offset's
      alignment mod 0x20;
    - several replacements in one call work;
    - an ambiguous name, a missing name and two names for one asset are refused.
  - The `build/` guard refuses paths outside the repository's `build/` folder, symlinks
    out and `..`.
- **`lvl.py`:**
  - The parser handles groups, `key = value`, CRLF and the bare-LF first line, doubled
    backslashes and quoted multi-line layers.
  - The layout pass, on hand-written levels:
    - runs along x;
    - lowercase letters joining along z;
    - capitals stacking across layers;
    - `.`, space and `~`;
    - a letter with no def falling back to `default`;
    - the grid limits.
  - The example level in [level-format.md](level-format.md) section 8 gives 3 Plain and
    1 Goal (the test reads the block from the doc, so the doc and the test can't drift).
- **`dol.py`:**
  - A fake DOL (header plus a few hand-written instructions) checks disassembly and
    every `xref` kind: lis/addi, lis/ori, lis plus a load, r13 and r2 small data, b, bl,
    bc and absolute branches.
- **`check_sdk.py`:**
  - A small symbols file and header with planted errors: wrong address, unknown name,
    duplicate name, [V] in the header against [I] in the symbols file. It passes on the
    real `mods/sdk/boomblox.h` and `symbols/RBKE69.txt`, which are ours and in the repo.
- **The throw mod's logic:**
  - Move the pure parts of `mods/pullback-throw/mod.c` (pull to percent, the latch,
    NaN and clamp handling) into a small header that a C test program can include. The
    tested code is then the code that ships.
  - The SDK accessors are tested against a fake memory read.
- **Build checks:**
  - The mods build with clang (macOS, Linux) and mingw (Windows cross-compile), with
    warnings as errors.
  - The symbols file parses: one token per name, tags present, no duplicate addresses.

CI: GitHub Actions on Ubuntu and macOS, running pytest and the mod build. A Windows job
is added once the `windows-port` branch is merged (see "Order of work").

**Status: built** (`tests/`, see [tests/README.md](../tests/README.md)). Left out, on
purpose or for later:
- The grid limits: `lvl.py` doesn't apply the game's 101 × 31 × 201 limit, so there is
  nothing to test until it does.
- The latch: the press/release state in `mod.c` calls the game and the cursor, so it
  stays there. `pull.h` holds the maths (pull to percent, the clamps, whole-point pull
  tracking); the NaN case is tested in the SDK's `bb_tracker_percent`.
- The mingw build: waits for the Windows job.

### Layer 2: tests on the real files (local)

Same `tests/` tree, marked `needs_game_files` and skipped when `orig/extracted` is
missing. They check facts the docs already state:

- `main.dol` has the expected SHA-1, so a different revision is caught first.
- `Levels.rpk` unpacks to 1,118,064 bytes with 521 assets; no-change rebuilds of
  `Levels.rpk` and `Shell.rpk` unpack identically.
- All 521 files parse; the layout pass gives 28,738 blocks over 377 layouts; Bomb Push 2
  gives 80 + 4 moving and 6 fixed.
- `check_sdk.py` passes, and every SDK address is the start of a function in `main.dol`.
- `classes.py` and `binmap.py` reproduce the counts in the docs, such as 295 named
  vtables.

The expected values live in the test files as plain numbers.

### Layer 3: short game check (local)

A new pytest marker (`-m quick`) picks a few game tests:

- boot with the mod;
- one throw with a fixed strength (the grade and the throw counter);
- B cancels a throw;
- an edited level: build an archive from a hand-written level with `rpk.py replace`,
  cold boot, and check the block counts;
- the section 8 example level: three missed throws lose and one hit wins.

Target: about 10 minutes. This replaces the full suite as the check before a merge.

Harness changes this needs:
- **Cheat entry:** check the "Unlock all levels!" message and retype on failure,
  instead of failing later at a locked level.
- **Edited archives:** a `custom_game` fixture builds the edited archive into a copied
  disc folder (a real copy; the runtime does not read symlinked folders) and uses a
  fresh checkpoint folder, because a save state holds the archive already unpacked.
- **Logs:** a failure prints the step that went wrong and keeps its screenshot (already
  done for menu steps).

### Layer 4: full suite (local)

Unchanged. Run it before releases, after toolchain or runtime bumps, and after changes to
the mod's hooks. A self-hosted runner on the Mac could run it nightly later; not part of
this plan.

## What tests don't cover

- **RE findings.** Claims in the docs are checked once, in the disassembly or in a
  running game, and audited. Tests only guard the tools and the facts that tools depend
  on.
- **How the game feels** (throw feel, frame pacing). That needs a person.

## Order of work

1. **Layer 1 tests and CI on Ubuntu and macOS.** These don't depend on the Windows
   work: `windows-port` changes PowerShell scripts, runtime patches and the README, not
   `tools/re/`, `tools/test/` or the mod code. About one session.
2. **Layer 2.** About half a session.
3. **Layer 3 and the harness changes.** About one session; most of the time is game
   runs.
4. **The Windows CI job**, after `windows-port` is merged: the mingw mod build and
   layer 1 on a Windows runner.

Each step is a separate PR and gets the usual audit by a fresh agent.

## Open questions

- Should CI also run on pull requests from forks? It needs no secrets, so this is safe.
- Is `tests/` at the top level right, or should everything live under `tools/test/`?
- Should the throw mod's logic move into a header (a small refactor of shipping code)?
  The alternative is testing only through the game, in layers 3 and 4.
