# boomblox-recomp

Static recompilation of Boom Blox (Wii, 2008) into a native PC program.

This repository contains only tools and runtime code. It contains no game code or assets:
you need a dump of your own disc.

## Plan

1. Extract `main.dol` from your own disc dump into `orig/`.
2. Translate it to C with a GameCube/Wii static recompiler (DolRecomp or NWiiRecomp).
3. Runtime: system-call stubs, file I/O from the disc image, input, audio.
4. Graphics: translate GX to wgpu.
5. Playable: one level, then resolution, frame rate and mouse controls.
6. Modding: mod-folder file redirection, level format, editor saves as files.

## Layout

- `orig/`: your `main.dol` (git-ignored)
- `runtime/`: native runtime (Rust)
- `tools/`: helper scripts
- `docs/`: notes on the engine, file formats and progress
- `mods/`: replacement files loaded before the originals
