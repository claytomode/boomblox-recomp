# Unit tests

Fast tests that need no game files: layer 1 of the testing plan
(`docs/testing-plan.md`). GitHub Actions runs them on Ubuntu and macOS for every
pull request and every push to `main` (`.github/workflows/ci.yml`). There a missing
compiler, cmake, capstone or header fails the run instead of skipping
(`BOOMBLOX_TESTS_REQUIRE_ALL=1`).

    build/venv/bin/python -m pip install pytest capstone   # once
    build/venv/bin/python -m pytest tests

| File | Covers |
|---|---|
| `unit/test_rpk.py` | `tools/re/rpk.py`: the RefPack encoder and decoder, the 16 KiB window, padding to the original size, rebuilding archives (layout, alignment, name matching), the `build/` guard and the command line, all on archives built by the test |
| `unit/test_lvl.py` | `tools/re/lvl.py`: the text format and the layout rules (runs, capitals, legend, default) on made-up levels |
| `unit/test_dol.py` | `tools/re/dol.py`: section reads, every `xref` form and `disasm` on a small DOL assembled by the test |
| `unit/test_symbols.py` | the form of `symbols/RBKE69.txt`, and `tools/re/check_sdk.py` on the shipped header and on broken ones |
| `unit/test_c.py` | builds and runs `unit/c/test_pull.c` (the throw mod's maths in `mods/pullback-throw/pull.h`) and `unit/c/test_sdk.c` (the `mods/sdk/boomblox.h` accessors over a fake guest memory), and builds every mod with `-Wall -Wextra -Werror` |

The C tests need ModernGekko's `include/` folder: the checkout `tools/setup.sh`
makes, or any folder named by `MODERNGEKKO_INCLUDE` (CI fetches just the headers at
the pinned commit and applies `patches/runner-mod-overlay-api.patch`). Without it
they are skipped. Tests that write files use the repository's `build/unit-tmp/`,
because `rpk.py` only writes under `build/`.

Game files are not needed here and must not be added. Small pieces of a game file
are fine as test input when a test needs real bytes; say where each came from.
