# Project goals

What boomblox-recomp is for, what it is not, and how the pieces (recomp, mods, decomp)
fit together. Other docs go into detail; this one says why.

## The goal

Boom Blox, running natively on a PC, in four parts:

1. **It runs natively.** The game runs from its own code, translated from `main.dol` by
   DolRecomp, so it behaves the way the Wii version did. Widescreen and HD come with it.
2. **Quality-of-life mods out of the box.** These are changes that make it better on a
   PC.
   - Already done: mouse controls built for the game (the pull-back throw with its
     strength meter).
   - Planned: frame rates above 60 (`docs/framerate.md`), and other fixes in the same
     spirit. Each one is opt-in on top of the original game, not a rewrite of it.
3. **A platform for your own mods and features.** Anyone can write a mod in native C
   that hooks or replaces game functions through ModernGekko's mod system.
   - The project supplies the pieces that make that practical:
     - `mods/sdk/boomblox.h`, with named fields and functions;
     - the symbol map;
     - the docs;
     - verified, readable C++ for the systems mods touch.
   - Mods can call the game's own functions (the guest-call API, host ABI 3, `bb_call*`
     in the SDK). That turns "poke a field" mods into "add a tool or a block type" mods.
   - Wanted later: file redirection from `mods/`, custom levels (the level format is
     documented) and Create-mode saves as files.
4. **Easy to install.** You download it, point it at your own disc dump once, and play:
   no compiling and no setup. The launcher checks the disc and extracts it.
   - macOS first; Windows and Linux after.

Each player supplies their own disc. The project ships code and tools, never the
game's assets.

## How the decomp fits

The decomp serves the mods. It is not a goal of its own
(`docs/decomp-feasibility.md`).

- **What it is:** a targeted, functional decomp of the systems mods touch. It covers
  their names, struct layouts and readable C++, and where it is cheap, each function is
  checked by byte-matching against the original compiler.
- **What it is not:** a full matching decomp that rebuilds `main.dol`. For the game's
  own code that is about 6-8 person-years, and it would give mods little that the recomp
  does not already run.
- **Out of scope:** Havok, the Wii SDK, NintendoWare and EA's shared libraries. They
  stay as recompiled code.
- **What it is for:** the decomp feeds `symbols/RBKE69.txt`, `mods/sdk/boomblox.h` and
  the docs. Since mods can call game functions (the guest-call API), matched functions
  can also be replaced from a mod.

## Rules that follow from the goal

- **No game assets in the repository or the downloads.** That covers textures, models,
  sounds, levels, fonts, text, the disc image and copies of `main.dol`.
  - Game code is fine: recompiled C, disassembly, decompiled code, small excerpts.
- **No proprietary toolchains or SDKs in the repository.** Compilers and SDK libraries
  live under `build/` or other git-ignored folders.
- **Claims are tagged.** [V] means verified (built and compared, read in the disassembly,
  or seen in the running game). [I] means inferred.

## Non-goals

- A general Wii emulator, or support for other games.
- Running without the player's own disc.
- Shipping or recreating the game's content.
- A byte-identical rebuild of the game.
