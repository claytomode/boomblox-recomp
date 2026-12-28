# Targeted decomp: plan and brief

A brief for starting the decomp work, written to be handed to a fresh session (on macOS).
The goal is not a full or matching decomp. It is to understand and name the systems that
mods touch, one at a time, and turn each one into something mods can use: names, struct
layouts and readable C.

## Why targeted

DolRecomp already translates every instruction of `main.dol` to C, so the game runs. That C
is mechanical (`ctx->gpr[3] = mem_read32(ctx, ctx->gpr[31] + 0x2FC)`); the missing part is
meaning (`tool->grade`). A full matching decomp of a C++ CodeWarrior game this size
(1.39M instructions, about 5.5 MB of code) is a multi-year community project, like the
Melee, Twilight Princess and Mario Galaxy decomps that are still in progress. Understanding
the few systems mods need is weeks, and each one pays off on its own.

What not to decomp: Havok (middleware; it works as recompiled code), the Wii SDK and
NintendoWare (others have decompiled much of them), EA's shared libraries unless a system
below needs them. Do not use or commit leaked source of any of these.

## Order of work

1. **Map the binary (do first; about a day).** Before decompiling anything:
   - Scan `main.dol` for C++ RTTI and class names, assert strings, source file names and
     namespaces. Strings like `PQRS::Data::ToolData::ThrowParams` are already known, so
     names are in there.
   - Label the large libraries (Havok, RVL SDK, NW4R, EA core) by their strings and
     address ranges.
   - Estimate how much of the code is Boom Blox's own.
   - Write the results to a symbols file (see "Outputs") and revise the time estimates
     below in this file.
2. **Throwing and tools.** Partly done in `docs/throwing.md` and
   `mods/pullback-throw/mod.c` (GetPercent `0x8015A6A8`, IsValidThrow `0x80158ACC`,
   press/held/release `0x80159370` / `0x8015969C` / `0x80159920`, grade at tool `+0x2FC`).
   Finish the tool object's layout and rewrite the throw mod against named types: the
   first real use of the SDK header.
3. **Blocks.** Block types and properties (mass, bomb, chemical, vanish, score value),
   their class hierarchy and how the game creates them. Most gameplay mods start here.
4. **Levels.** How a level is loaded from `Levels.rpk` (and the other `.rpk` archives in
   `orig/extracted/files/`): archive format, level layout, block placement, goals. Leads
   to custom levels.
5. **Create mode saves.** The level editor's save format, to export, share and import
   player-made levels as files.
6. **Game loop and timing.** Mostly mapped in `docs/framerate.md` (scheduler, `g_refreshHz`
   at `0x805E4D64`, `Tick(1)`). Needed for anything above 60 FPS.

## Outputs

- `symbols/RBKE69.txt` (or similar): one line per known function or global (address, name,
  confidence tag). Tools and docs read names from it; `tools/re/dol.py` already takes
  `--map`.
- `mods/sdk/boomblox.h`: named addresses, struct layouts and typed accessors, generated from
  or checked against the symbols file. Mods include it instead of hard-coding addresses.
- Readable C for understood functions, installed as mod patches (`RECOMP_PATCH`), the way
  Zelda 64 Recompiled mods work. Patches run on macOS (recompiled code) and on Windows (JIT
  mode), so work done on the Mac carries over.
- A doc per system in `docs/`, in the style of `docs/throwing.md` and `docs/framerate.md`.

## Rules

- **Tag every claim** as in `docs/framerate.md`: **[V]** verified (read from the disassembly,
  or measured in a running game) or **[I]** inferred. AI-written decompilation is often
  plausible and wrong; nothing becomes [V] without a check.
- **Verify in the game.** Use the headless runner with automation (`--automation-dir`,
  `read_memory` / `write_memory`) and the pytest suite in `tools/test/` (checkpoints, save
  states, input, screenshots). When a struct field is named, change it in a running game and
  watch the effect.
- **No game data in the repo:** no extracted files, no disassembly dumps of large ranges, no
  generated C. Addresses, names, layouts and hand-written C only.
- Addresses are for RBKE69 revision 0.

## Tools at hand

- `tools/re/dol.py`: disassemble, find cross-references (lis/addi pairs, r13/r2 small data),
  and dump a function to its `blr`, with an optional symbol map. Needs `capstone`.
- Ghidra (with a Wii/GameCube loader) for the larger picture: call graphs, decompiler view,
  vtables.
- The generated C in the module build folder, useful for following data flow, since it
  names every guest address.
- `STATICRECOMP_DISPATCH_SAMPLES=1` prints the most-dispatched guest addresses at
  shutdown: a quick way to find what runs during a given activity.

## Starting prompt for the session

> Read `docs/decomp-plan.md`, then do step 1 (map the binary). Put the results in a symbols
> file and a short `docs/binary-map.md`, and update the estimates in the plan. Tag claims [V]
> or [I]. Don't start step 2 until I've read the map.
