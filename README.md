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

Requirements (macOS): Homebrew, Xcode command line tools, Rust (`cargo`). Setup installs
MoltenVK so the game renders with Vulkan.

```sh
tools/setup.sh path/to/your/BoomBlox.rvz   # once: toolchain + disc extraction
tools/run.sh                                # recompile (cached) and play
```

Controls (mouse and keyboard, see `runtime/user/Config/WiimoteNew.ini`):

| Action | Input |
|---|---|
| Point | Mouse |
| Throw | Hold left click to lock the target, release to throw |
| A (select, grab) | Left click or Z |
| B | Right click or X |
| A + B (title screen) | Left and right click, or Z + X |
| Shake / swing | Shift / Space |
| D-pad | Arrow keys |
| − / + / Home | Q / E / Return |
| 1 / 2 | 1 / 2 |

Releasing the click plays a short emulated shake while A is still held, which is how the
game detects a throw. Throws currently always have the same strength; variable power is
planned (see Status).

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
- [x] Throwing works with mouse release (fixed strength)
- [ ] Variable throw power: mouse drag mod, motion-controller profile
- [ ] One level playable
- [x] Widescreen (native) and HD rendering
- [ ] Above 60 FPS (needs a patch to the game loop; being investigated)
- [ ] Pull-back throw with a strength meter (mod; being designed)
- [ ] Modding: file redirection from `mods/`, level format, editor saves as files

## Layout

- `orig/`: your disc extraction (git-ignored)
- `tools/`: setup and run scripts
- `runtime/user/`: runner configuration (controller bindings, settings)
- `mods/`: mods and patches
- `docs/`: notes on the engine, file formats and progress
- `third_party/`: fetched toolchain (git-ignored)

## License

GPL-3.0, see `LICENSE`. Boom Blox is a trademark of its owners; this project is not affiliated with them.
