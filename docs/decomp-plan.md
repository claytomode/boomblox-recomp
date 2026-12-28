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

1. **Map the binary. Done:** see [`docs/binary-map.md`](binary-map.md),
   [`symbols/RBKE69.txt`](../symbols/RBKE69.txt) and `tools/re/binmap.py`.
   - The game code (`PQRS::`, Boom Blox's codename) is one block, from 0x80008720 to
     about 0x80250000: 2.28 MiB, about 43% of the code and about 22,000 functions,
     including the EASTL template code it instantiates.
   - EA's shared libraries are 27% of the code: Lion effects, the ShaderCore renderer,
     audio, CCT animation and the EA Wii framework. The Wii SDK, the home button menu and
     the Metrowerks libraries are 17%. Havok is 13%.
   - The game classes have no RTTI. Their names come from the ~740 allocation tags
     (`PQRS::...::HeapMem`) passed to `new`.
2. **Naming pass. Done:** see [`docs/classes.md`](classes.md) and `tools/re/classes.py`.
   - Pairing vtables with constructors and the tags passed to `operator new`
     (0x802E8848) names 295 of the 1,239 vtables and about 290 constructors, with object
     sizes and some base classes.
   - Eleven classes were checked against live objects in a running game
     (`tools/re/livevt.py`).
   - Blocks, props, entity markers and projectiles share one entity base class.
     `Block` is vtable 0x80584FF8, size 0x110.
3. **Throwing and tools. Done:** see [`docs/tools.md`](tools.md) and
   [`mods/sdk/boomblox.h`](../mods/sdk/boomblox.h).
   - `ToolData::CreateTool` (0x80126878) builds one of eight tool classes (nine tool class names; the lob tool reuses the throw tool's class) from the tool
     definition's class name. The table of sizes, constructors and vtables is read from
     the disassembly.
   - The tool hierarchy is `Tool` → `ProjectileTool` → `ThrowProjectileTool` / `HoseTool`
     / `HammerTool`. `BeamTool`, `BuildTool`, `ConstraintTool` and `ColorWheelTool`
     derive from `Tool` directly.
   - `ThrowProjectileTool`'s 0x340 bytes and its overridden vtable slots are mapped
     where its own code uses them.
   - The SDK header has named addresses, offsets, typed guest pointers and accessors.
     `tools/re/check_sdk.py` checks it against the symbols file.
   - The throw mod is rewritten on the header and passes the throw tests.
4. **Blocks. Done:** see [`docs/blocks.md`](blocks.md) and the SDK header.
   - `PQRS::Block::CreateBlock` (0x8015EA70) builds one of six classes from the
     archetype's subtype: `Block`, `MobileBlock` and four `MobileBlock` subclasses
     (`GoalBlock`, `VanishBlock`, `FloatBlock`, `FireworkBlock`). The table is read from the
     disassembly and checked against live objects in the test states.
   - `PQRS::BlockArchetype::Load` (0x801040BC) maps the archetype: mass, friction,
     restitution, subtype, group, color, 19 named flag bits and 15 named numeric
     properties (`bomb_strength`, `score`, `vanish_hits`, ...).
   - The key objects behind every loaded field are built by `Key::Key` (0x80035C68);
     733 key names are decoded, which also explains the ThrowParams keys.
   - Left for later: the `Block` fields and vtable slots, the score path, and which
     archetypes the levels use (needs step 5).
5. **Levels. Done:** see [`docs/levels.md`](levels.md), `tools/re/rpk.py` and
   `tools/re/lvl.py`.
   - `Levels.rpk` holds 521 zlib-compressed text files: 381 levels, 110 stacks, 27 labs,
     a header, the global config and the toy definitions (which include the throw
     thresholds).
   - The text format is mapped. The reader picks a binary reader instead when the data
     starts `HD`; no shipped file does.
   - Two readers (0x80113084, 0x80112AC8) read the archetypes and the level, and
     `LevelData::Load` (0x801121B0) dispatches its sections. Rules sit directly under
     `level` or in one of several `game_level` variants.
   - The layout grid pass (0x801133D0) is reproduced in `lvl.py`, including how capital
     letters make tall blocks. It gives the exact block counts of a live level.
   - `rpk.py replace` rebuilds `Levels.rpk`, and a changed level plays in the game with
     the block counts `lvl.py` predicts, and the level guide's example wins, loses and
     awards a medal as written. The game's decoder has a 16 KiB window, which the writer
     respects; it may also decompress in place [I].
   - Left for later: which code opens each file, the section fields beyond their key
     names, archives larger than the original, and adding (not replacing) a level.
6. **Create mode saves (about 1 week after step 5).** The level editor's save format, to
   export, share and import player-made levels as files. `Editor::EditorLoadSave` and
   `WorldLoadSave` (0x80060C74-0x800689E8) name the records: level header, phases,
   camera, goal volumes, blocks, props, Miis. The file I/O goes through
   `MetaGameManager::LoadFile`/`SaveFile` and EA's memory card layer.
7. **Game loop and timing (2-4 days for a patch).** Mostly mapped in `docs/framerate.md`
   (scheduler, `g_refreshHz` at `0x805E4D64`, `Tick(1)`). Needed for anything above
   60 FPS. It lives in EA's framework (0x802A5040, 0x802E90C0), not in the game block.

Total for steps 2-7: about 5-8 weeks of part-time work, which matches the original
"weeks". Matching EASTL and the SDK against other decomps (The Sims 2: Castaway for EA
code; ogws or mkw for the SDK) would name more library code, but none of the steps above
need it.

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
- **No game assets in the repo:** no textures, models, audio, movies or fonts, and no copies
  of the disc's files (disc images, `main.dol`, `.rpk` archives); users supply their own
  disc. Code is fine: disassembly, generated C, and excerpts of the game's data files.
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

> Read `docs/decomp-plan.md` and the docs it links, then do step 6 (Create mode saves).
> Tag claims [V] or [I], check them in a running game where you can, and have a fresh
> agent audit the step before moving on.
