# boomblox-recomp

Static recompilation of Boom Blox (Wii, 2008) into a native PC program.

This repository contains only scripts, configuration and mod code. It contains no game
code or assets, and never will: you need a dump of your own disc. Everything made from
the game (the extracted files, the generated C, the compiled module) stays on your
machine and is git-ignored.

## How it works

1. [nodtool](https://github.com/encounter/nod) extracts `main.dol` and the game files
   from your disc dump (RVZ, ISO or WBFS).
2. [DolRecomp](https://github.com/ExpansionPak/DolRecomp) translates the PowerPC code
   in `main.dol` to C.
3. [ModernGekko](https://github.com/ExpansionPak/ModernGekko), a runtime built on a
   Dolphin-derived core, provides graphics, audio, input and the Wii system services
   the recompiled code calls into.

Both are fetched by the setup script through
[ModernGekko-Template](https://github.com/ExpansionPak/ModernGekko-Template).

## Usage

You need:

- A Mac with the Xcode command line tools (`xcode-select --install`) and [Homebrew](https://brew.sh).
- Your own dump of the USA disc (`RBKE69`), as `.rvz`, `.iso` or `.wbfs`.

```sh
tools/setup.sh path/to/your/BoomBlox.rvz   # once, about 30-50 minutes
tools/run.sh                                # play
```

Setup checks what's missing and tells you, installs the rest through Homebrew, extracts the
disc, builds the toolchain and recompiles the game. Logs go to `build/logs/`. It can be
re-run safely: finished steps are skipped.

Controls (mouse and keyboard, see `runtime/user/Config/WiimoteNew.ini`):

| Action | Input |
|---|---|
| Point | Mouse |
| Throw | Point at the target, hold left click, pull the mouse down to charge, release |
| Cancel a throw | Right click (or X) while charging |
| A (select, grab) | Left click or Z |
| B | Right click or X |
| A + B (title screen) | Left and right click, or Z + X |
| Shake / swing | Shift / Space |
| D-pad | Arrow keys |
| − / + / Home | Q / E / Return |
| 1 / 2 | 1 / 2 |

Throw strength comes from the `pullback-throw` mod (`mods/pullback-throw/`), which
`tools/run.sh` builds and installs. A plain click and release is a light throw; pulling the
mouse about 250 points down before releasing is full power. The game grades throws as
light, medium, heavy or perfect from that strength. While you pull, a gauge at the right of
the screen fills in the grade's color and shows the game's own grade name ("Strong Throw!")
in its Baveuse font, read from your disc. The mod has cursor code for macOS, Windows and
X11 (Linux); only macOS has been played so far.

## Display

- **Widescreen:** Boom Blox renders native 16:9; the emulated console is set to
  widescreen by default.
- **Resolution:** rendered at 3x the Wii's resolution (about 1080p) by default.
  Change `resolution=` in `runtime/user/config.ini` (created on first run) to
  `1280x720`, `1920x1080`, `2560x1440`, `3840x2160`, `5120x2880` or `7680x4320`.
- **Renderer:** Vulkan through MoltenVK on macOS (steady 60 FPS). Override with
  `GRAPHICS=OGL tools/run.sh` or `GRAPHICS=Metal tools/run.sh`.
- **Frame rate:** capped at 60, the game's own rate. Going higher needs a game
  patch; see the status list.

## Status

- [x] Disc extraction
- [x] Full DOL translated to C (1.39M instructions, none unknown)
- [x] Boots to the title screen, no interpreter fallback
- [x] Full speed: steady 60 FPS on macOS with Vulkan (MoltenVK); OpenGL drops to 30-45
- [x] Throwing with the mouse, with pull-back strength (mod)
- [x] Playable: the throwing tutorial and the first real levels played through on macOS
- [x] Tools checked with mouse and keyboard: ball throw, camera, hose, grab, build and the
  Six Shooter work; laser, ghost gun and color wheel not reached yet (see `docs/tools-status.md`)
- [x] Widescreen (native) and HD rendering
- [ ] Above 60 FPS (needs a patch to the game loop; see `docs/framerate.md`)
- [x] Strength meter for the pull-back throw, in the game's font and colors
- [ ] Modding: file redirection from `mods/`, level format, editor saves as files

## Layout

- `orig/`: your disc extraction (git-ignored)
- `mods/`: mods built and installed by `tools/run.sh`
- `tools/`: setup and run scripts
- `runtime/user/`: runner configuration (controller bindings, settings)
- `patches/`: fixes to the fetched toolchain, applied by `tools/setup.sh`
- `docs/`: notes on the engine, file formats and progress
- `third_party/`: fetched toolchain (git-ignored)

## License

GPL-3.0, see `LICENSE`. Boom Blox is a trademark of its owners; this project is not affiliated with them.
