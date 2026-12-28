# boomblox-recomp

![Boom Blox's title screen, running natively on macOS](docs/media/title-screen.jpg)

Static recompilation of Boom Blox (Wii, 2008) into a native PC program, with mouse
controls built for it: pull back to charge a throw, with a strength meter in the game's
own style.

![A Strong Throw at a bomb block in Hover Manor brings the towers down](docs/media/strong-throw-hover-manor.gif)

You need a dump of your own disc. No game files (textures, models, sounds, levels,
fonts, text, the disc image) are in this repository or in the downloads: the game reads
them from your disc. The download does include the recompiled game code (see below).

## Play (macOS, Apple silicon)

1. Download the latest `boomblox-recomp-…-macos-arm64.zip` from
   [Releases](https://github.com/claytomode/boomblox-recomp/releases) and unzip it.
2. In Terminal, from the unzipped `boomblox` folder, run once with your disc dump
   (USA, `RBKE69`, as `.rvz`, `.iso` or `.wbfs`):

   ```sh
   ./boomblox path/to/your-disc.rvz
   ```

   This extracts your disc into `game/` (about a minute) and starts the game.
3. After that, just run `./boomblox`.

The download contains the runtime, the recompiled game code (translated from `main.dol`),
the mods, the controller profile, MoltenVK and nodtool. Settings and saves are kept in
`user/` inside the folder. The programs are open source and unsigned, so macOS quarantines
them after download; the launcher clears that quarantine for its own folder on first run.
On first run it also checks that your disc is the exact release the build was made from.

## Play (Windows, x86-64)

1. Download the latest `boomblox-recomp-…-windows-x86_64.zip` from
   [Releases](https://github.com/claytomode/boomblox-recomp/releases) and unzip it.
2. From the unzipped `boomblox` folder, run once with your disc dump (USA, `RBKE69`):

   ```
   boomblox.bat path\to\your-disc.rvz
   ```

3. After that, just run `boomblox.bat` (or double-click it).

Needs a GPU with Vulkan drivers (`set GRAPHICS=D3D` uses Direct3D 11 instead). The download
contains the same parts as the macOS one, plus the Visual C++ runtime. Settings and saves are
kept in `user/` inside the folder.

On Windows the game code runs on Dolphin's JIT rather than the recompiled module; see
[Windows: JIT mode](#windows-jit-mode).

## How it works

1. [nodtool](https://github.com/encounter/nod) extracts `main.dol` and the game files
   from your disc dump (RVZ, ISO or WBFS).
2. [DolRecomp](https://github.com/ExpansionPak/DolRecomp) translates the PowerPC code
   in `main.dol` to C.
   The C is compiled into a native module for your machine.
3. [ModernGekko](https://github.com/ExpansionPak/ModernGekko), a runtime built on a
   Dolphin-derived core, provides graphics, audio, input and the Wii system services
   the recompiled code calls into. Its mod system lets native code replace or hook
   individual game functions; the throw controls are a mod.

DolRecomp and ModernGekko are fetched by the setup script through
[ModernGekko-Template](https://github.com/ExpansionPak/ModernGekko-Template), and our
fixes to them are applied from `patches/`.

### Windows: JIT mode

On macOS the game runs as recompiled native code. On Windows the recompiled code currently
runs at about half speed in gameplay (30 to 39 FPS on a Ryzen 7 5800X3D, after the fixes in
`patches/`), while Dolphin's JIT, which translates the PowerPC code while the game runs,
holds a steady 60. So the Windows scripts and download set `STATICRECOMP_JIT=1`: the runtime
runs all game code on Dolphin's JIT, and the mods' patches and hooks are compiled into the
JIT's code, so the throw controls work unchanged
(`patches/moderngekko-jit-mode-with-mods.patch`). Other ModernGekko ports (SpongeBob, Rocket
Power) also ship the JIT core by default. `STATICRECOMP_JIT=0` runs the recompiled module
instead. Making the recompiled code full speed on Windows is open work: see
[`docs/windows-performance.md`](docs/windows-performance.md) for what was measured and what to
try next.

## Build from source

You need your own dump of the USA disc (`RBKE69`), as `.rvz`, `.iso` or `.wbfs`.

### macOS (Apple silicon)

Also needs the Xcode command line tools (`xcode-select --install`) and [Homebrew](https://brew.sh).

```sh
tools/setup.sh path/to/your/BoomBlox.rvz   # once, about 30-50 minutes
tools/run.sh                                # play
tools/package.sh [version]                  # optional: build a release zip
```

### Windows (x86-64)

Also needs [Visual Studio 2022](https://visualstudio.microsoft.com/downloads/) (or the
standalone Build Tools) with the **Desktop development with C++** workload and the
**C++ Clang Compiler for Windows** component (the game module is compiled with Clang), plus
CMake 4.2 or newer and Ninja on PATH:

```
winget install Kitware.CMake Ninja-build.Ninja
```

```powershell
tools\setup.ps1 path\to\your\BoomBlox.rvz  # once, about 30-50 minutes
tools\run.ps1                               # play
tools\package.ps1 [version]                 # optional: build a release zip
```

The game module is built in `%LOCALAPPDATA%\boomblox-recomp\` because its object paths
would pass Windows' 260-character limit inside the repository. `tools\package.ps1` ends by
unzipping the package and starting it with only Windows on PATH, to catch missing files.

### Notes

Setup checks what's missing and tells you, installs the rest, extracts the disc, builds
the toolchain and recompiles the game. It can be re-run safely: finished steps are
skipped. Everything made from the game here (the extracted files, the generated C, the
compiled module) is git-ignored.

## Controls

Mouse and keyboard (see `runtime/user/Config/WiimoteNew.ini`):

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
| Quit / fast-forward (Windows) | Esc / hold Tab |

Throw strength comes from the `pullback-throw` mod (`mods/pullback-throw/`), which
`tools/run.sh` builds and installs and the release includes. The cursor stays on the
target while you pull. A plain click and release is a light throw; the grade rises with
the pull (medium from about 20 points, strong from about 75, power from about 155) up to
full strength at 250. While you pull, a gauge at the right of the screen fills in the
grade's color and shows the game's own grade name ("Strong Throw!") in its Baveuse font,
read from your disc. Change the full-pull distance with `BOOMBLOX_PULL_FULL=150` (shorter)
or `=400` (longer). Details in [`mods/pullback-throw/README.md`](mods/pullback-throw/README.md).

## Display

- **Widescreen:** Boom Blox renders native 16:9; the emulated console is set to
  widescreen by default.
- **Resolution:** 1920x1080 by default. Change `resolution=` in `config.ini` (in
  `user/` for the download, `runtime/user/` when built from source; created on first
  run) to `1280x720`, `1920x1080`, `2560x1440`, `3840x2160`, `5120x2880` or `7680x4320`.
- **Renderer:** Vulkan through MoltenVK on macOS (steady 60 FPS). `GRAPHICS=OGL` switches
  to OpenGL (works, but drops to 30-45 FPS). `GRAPHICS=Metal` exists but is untested.
- **Frame rate:** capped at 60, the game's own rate. Going higher needs a game
  patch; see the status list.

## Status

- [x] Disc extraction
- [x] Full DOL translated to C (1.39M instructions, none unknown)
- [x] Boots and runs as recompiled native code (a few small blocks around the mod's hooks
  take a slower checked path, about 9% of spare speed)
- [x] Full speed: steady 60 FPS on macOS with Vulkan (MoltenVK); OpenGL drops to 30-45
- [x] Throwing with the mouse, with pull-back strength and a strength meter (mod)
- [x] Playable on macOS: the throwing tutorial and three regular levels played through;
  Adventure checked on its first level (Hover Manor)
- [x] Tools checked with mouse and keyboard: ball throw, bombs, camera, hose, grab, build,
  Six Shooter, laser, laser hose, ghost gun and color wheel all work (see `docs/tools-status.md`;
  `tools/test/` replays the route)
- [x] Widescreen (native) and HD rendering
- [ ] Above 60 FPS (needs a patch to the game loop; see `docs/framerate.md`)
- [x] Downloadable build for macOS (no compiling): [v0.1.1](https://github.com/claytomode/boomblox-recomp/releases/tag/v0.1.1)
- [x] Windows: builds and plays at a steady 60 FPS with the throw mod, on Dolphin's JIT
  ([JIT mode](#windows-jit-mode)); package tested by unzipping and launching
- [ ] Windows running the recompiled code at full speed (30-39 FPS so far)
- [ ] Linux (setup, runtime build and packaging are macOS-only so far)
- [ ] Modding: file redirection from `mods/`, level format, editor saves as files

## Layout

- `orig/`: your disc extraction (git-ignored)
- `mods/`: mods built and installed by `tools/run.sh` / `tools/run.ps1`
- `tools/`: setup, run and packaging scripts (`tools/package/` holds the release launcher;
  `.sh` for macOS, `.ps1` for Windows)
- `runtime/user/`: runner configuration (controller bindings, settings)
- `patches/`: fixes to the fetched toolchain, applied by `tools/setup.sh` / `tools/setup.ps1`
- `docs/`: notes on [throwing](docs/throwing.md), the [throw mod design](docs/throw-mod-design.md),
  [fonts](docs/fonts.md), [tool status](docs/tools-status.md), [frame rate](docs/framerate.md),
  [Windows performance](docs/windows-performance.md) and the
  [binary map](docs/binary-map.md), [classes](docs/classes.md), [tools](docs/tools.md), [blocks](docs/blocks.md), [levels](docs/levels.md) and the [level format guide](docs/level-format.md) (names in
  `symbols/RBKE69.txt`, mod SDK header in `mods/sdk/`)
- `third_party/`: fetched toolchain (git-ignored)

## License

GPL-3.0, see `LICENSE`. Boom Blox is a trademark of its owners; this project is not affiliated with them.
