# Binary map of main.dol

Step 1 of [the decomp plan](decomp-plan.md): what is in `main.dol`, where each library
sits, and how much of the code is Boom Blox's own. Addresses are for RBKE69 revision 0.
Sizes are in KiB and MiB (1 MiB = 1,048,576 bytes).

Tags, as in [framerate.md](framerate.md):

- **[V]** verified: read in the disassembly or the DOL header, or measured in a running
  game.
- **[I]** inferred: follows from string evidence, signatures or the call graph, but not
  checked one by one.

Named functions and globals are in [`symbols/RBKE69.txt`](../symbols/RBKE69.txt). To
rebuild the derived data this page is based on (it quotes game strings, so it stays in
`build/`):

```sh
build/venv/bin/python tools/sigmatch/filter.py build/symbols/sdk.map > build/symbols/symbols.map
build/venv/bin/python tools/re/binmap.py orig/main.dol --map build/symbols/symbols.map --out build/binmap
```

`sdk.map` is the raw `sigmatch` output (see `tools/sigmatch/README.md`). In `build/binmap`:
`funcs.tsv` lists every function with its tag and the strings it uses, `regions.txt` the
runs of same-tagged functions, and `vtables.tsv` the vtables.

This map was audited once by an independent pass. Its corrections are included: function
starts after `bctr`, switch tables, signature collisions, tag spreading through
`_savegpr`, and several address claims.

## Short answer

- **Codename:** `PQRS` is Boom Blox's codename (EA LA showed "a game code-named PQRS" at
  E3 2007). Everything under `PQRS::` is the game itself, not a shared engine [I, from
  public sources].
- **Size:** 5.31 MiB of code (0x550640 bytes in two text sections), about 33,600
  functions by our boundary heuristic [V for bytes, I for the count].
- **Game code:** one contiguous block, **from the start of `.text` (0x80008720) to about
  0x80250000: 2.28 MiB, about 43% of the code, about 22,000 functions** [I]. It also
  holds the EASTL template code the game instantiates, so the hand-written part is
  smaller. One known piece of game code sits outside the block: the localisation
  database `PQRS::CLocomotoDataBase` (0x802A6CDC-0x802AA45C), inside EA's framework.
- **The rest** [I, by address range]:
  - EA's shared libraries (27%, counting the 120 KiB unidentified region
    0x8026C000-0x8028A000, about 2%, with them): Lion effects, the ShaderCore renderer, audio, CCT
    animation, the EA Wii framework (game loop, Wii Remote, memory cards, debug console),
    the movie player, the file system and zlib
  - Wii SDK, NintendoWare home button menu and the Metrowerks libraries (17%)
  - Havok (13%)
- **Class names are in the binary,** but as allocation tags, not as RTTI [V]:
  - The game's classes have no RTTI. Only the Metrowerks `std::` classes carry RTTI name
    strings.
  - Every `new` takes a tag string such as
    `PQRS::Game::ProjectileTool::ThrowProcessor::HeapMem`.
  - There are about 740 distinct `PQRS::…::HeapMem` tags; the exact count depends on how
    strings are split (734 from binmap's string scan, which misses a string that follows
    printable bytes; 736 to 750 from direct searches of the DOL). 678 of them appear at
    allocation sites. By namespace, roughly: Editor 165-173, Shell (menus) 145, Game
    114, Data 50, Core 48, SpawnerData 17.
  - A function that uses a tag is usually that class's owner or constructor. This is the
    best naming lever we have.
- **No assert framework, and few source paths:** the binary holds about 90-100 source
  file names, almost all from EA libraries and Havok [V]. Game functions are named only
  through allocation tags and a few debug messages.

## DOL layout [V]

| Section | Address | Size | Contents |
|---|---|---|---|
| text0 | 0x80004000-0x800068E0 | 0x28E0 | `.init`: `__start` 0x8000412C (entry), `__init_registers`, `__init_data`, memset/memcpy, the section tables |
| text1 | 0x80008720-0x80556480 | 0x54DD60 | `.text`: everything else |
| data0 | 0x800068E0 | 0x18E0 | `extab` (C++ exception tables) |
| data1 | 0x800081C0 | 0x560 | `extabindex` |
| data2 | 0x80556480 | 0x1A0 | `.ctors` (static constructors) |
| data3 | 0x80556620 | 0x20 | `.dtors` |
| data4 | 0x80556640 | 0x17B60 | `.rodata` |
| data5 | 0x8056E200 | 0x72F00 | `.data`: vtables, string tables, switch tables, parameter tables |
| data6 | 0x805E1100 | 0x2BA0 | `.sdata` (r13 = `_SDA_BASE_` 0x805E9100) |
| data7 | 0x805E5800 | 0x2C60 | `.sdata2` (r2 = `_SDA2_BASE_` 0x805ED800) |
| bss | 0x805E3D00 | 0x1AEC | `.sbss` |
| bss | 0x805E8460 | 0x10 | `.sbss2` |
| bss | 0x805E8480-0x806E4344 | 0xFBEC4 | `.bss` (holds, for example, the scheduler block at 0x8061A3A0) |

The bss ranges come from the zero-fill table at 0x800068B4, which `__init_data` reads.
The DOL header's own bss field (0x805E3D00, size 0x4770) does not cover `.bss`.
The data section roles are the standard CodeWarrior order, inferred from sizes and
contents [I].

## Library regions

CodeWarrior keeps each object file's functions together and links libraries in blocks,
so tags from direct evidence spread to the untagged functions between them. Boundaries
are good to a few KiB. "Direct" means a string, an SDK signature match, or a source file
name in the function itself. The percentages are of the 0x550640 bytes of code.

| Range | Size | What | Evidence |
|---|---|---|---|
| 0x80004000-0x800068E0 | 10 KiB | `.init`, CodeWarrior startup | sigmatch: `__init_registers`, `__init_data`, `__fill_mem` [I] |
| **0x80008720-~0x80250000** | **2,334 KiB (42.9%)** | **Game code (`PQRS::`) and its EASTL instantiations** | 935 functions with direct game strings spread across the range. The first is at 0x8000A45C (`PQRS::Audio::WiimoteSpeaker`). `main` 0x800B117C and all the throw code (0x80156388-0x8015A6A8) are inside the block [V for those addresses]. The longest stretch with no direct game string is 163 KiB at 0x80172380; it looks like EASTL code calling the game's allocator [I] |
| ~0x8024D000-0x80251234 | 17 KiB | Save glue (overlaps the end of the game block by about 12 KiB; the boundary is fuzzy), where game and EA code mix: the game's memory card setup (0x8024D7A8, with the game's title strings) and EA's `NStorage::CClient` / `MemCard` allocator (0x8024D65C) | strings [I] |
| 0x80251234-0x80268000 | 91 KiB | EA file system (`filesys.cpp`, `hlafile.cpp`, `hlsfile.cpp`) and the memory card banner and NAND glue. `big_vfs.cpp` is named in the binary, but its code was not located | source file names [I] |
| 0x80268000-0x8026C000 | 16 KiB | zlib inflate (from 0x80268EE0) | zlib's own error strings ("invalid block type", "incorrect header check") [I] |
| 0x8026C000-0x8028A000 | 120 KiB | **Unknown.** Its callers are zlib, the audio code (0x8034xxxx-0x803Bxxxx) and the EA framework. Code near 0x80278000 parses packed bitfields. It could be a sound or codec library (an "SND library" heap dump sits at 0x8026FDB0) or more of zlib | [I] |
| 0x8028A000-0x802C2B64 | 227 KiB | EA Wii framework: EAThread, memory cards (`MemCard::`, `EAUK::MEMCARD`, thread at 0x802AB820), the `CLI` debug console, the game-loop scheduler (0x802A5040), the Wii Remote layer (0x8029E000-0x802A1000), the game's localisation database (above), the `RCMP` movie player and subtitles, `shpcreate.cpp`, and MSL C++ `basic_string` | strings, framerate.md [I] |
| 0x802C2B64-0x802E6A70 | 144 KiB | **Lion** particle, geometry, light and post-processing effects; "Gropers" (material bindings) | `Lion*.cpp`, `Particle*.cpp`, `Gropers.cpp` [I] |
| 0x802E6A70-0x802F34E8 | 51 KiB | EA allocators (`GlobalAllocator`, `GeneralAllocatorDebug`), the RenderWare event registry, the frame driver (`Game_Tick` 0x802E90C0, `Game_DrawFrame` 0x802E9830) | strings, framerate.md [I] |
| 0x802F34E8-0x80343BBC | 322 KiB | Interleaved: `SAS` streaming and the `Gush` asset lists, the `RFW` render framework, fonts, `ModelRender`, `ModelInstanceManager`, `ModelSkinManager` and the `Scubi` scene description | source file names [I] |
| 0x80343BBC-0x803517A8 | 55 KiB | EA audio services (`Audio::AudioServicesHandler`, `Audio::AudioMain`) | strings [I] |
| 0x803517A8-0x80355678 | 16 KiB | Unlabelled, between audio and the renderer (console font loader `FONT::Load` at 0x80354F70) | [I] |
| 0x80355678-0x8037183C | 112 KiB | **ShaderCore renderer**: material and texture managers, mipmap conversion, primitive builder, scene, TGA and shape loaders, `EMM` material lists; GX frame begin and FIFO wait (0x8036330C, 0x8036CA30), video init (0x8036CC84) | `texturemanager.cpp`, `scene.cpp`, `texture.cpp`, framerate.md [I] |
| 0x8037183C-0x8038B440 | 103 KiB | **CCT** (`EA::CCT`, character animation: skeletons, blend stacks, transitions; drives the Miis) | `CCT::` strings [I] |
| 0x8038B440-0x8039D994 | 73 KiB | `RCMP` VP6 movie codec and YUV renderer (from about 0x80398000), EA memory pools. The first ~50 KiB has no strings | strings [I] |
| 0x8039D994-0x803BB840 | 120 KiB | **EA audio engine** ("tbsound": banks, streamers, sentences, the MP3 monitor) | `tb*.cpp`, `cbank.cpp`, `mapstreamer.cpp` [I] |
| 0x803BB840-0x8043A744 | 508 KiB | **Wii SDK** (OS, GX, DVD, NAND, SC, IPC, WPAD/KPAD, Bluetooth stack, AX, DSP, VI, and more), SDK build string "Dec 11 2007" | about 900 signature matches [I] |
| 0x8043A744-0x80458014 | 118 KiB | **NintendoWare home button menu** (`nw4hbm`, `homebutton`) | strings and signatures [I] |
| 0x80458014-0x80485430 | 181 KiB | Wii SDK, continued: DB, NWC24 (WiiConnect24 mail), network and KD | signatures, `NWC24Config.c` [I] |
| 0x80485430-0x804A8390 | 140 KiB | **Metrowerks runtime and MSL** (C and C++, exceptions, iostreams, math; `_savegpr`/`_restgpr` at 0x80486668), then MetroTRK | signatures, RTTI strings [I] |
| 0x804A8390-0x80556480 | 696 KiB (12.8%) | **Havok** physics (collision, broadphase, solver, continuous simulation) | `hkError.cpp` at the start, Havok timer strings (`TtRayCast`, `3AxisSweep`) and HK_ shape strings throughout; `hkSimulation` vtable targets at 0x804F4D10 and 0x804F5584 (framerate.md) [I] |

The two Wii SDK blocks probably come from two link groups: the core SDK, then the
NWC24/network libraries that the home button menu pulls in [I].

### Library notes

- **Havok** is probably a 4.x release (about 4.5 or 4.6). The source file names have no
  `hkp` prefix (`hkWorld.cpp`, not `hkpWorld.cpp`), and Havok 5.x already used that
  prefix in late 2007 [I]. Havok's reflection data (`hkClass` member names) appears to be
  stripped: there are almost no member-name strings. Its asserts and timers carry short
  names such as `TtRayCast` and `LthkWorld::getClosestPoints`.
- **Wii SDK and Metrowerks libraries:** dtk-based decomps (ogws, mkw, Petari, tp) have
  symbol maps for the SDK, NW4R, MSL and the home button menu. An SDK build close to this
  game's (December 2007) would name many of the untagged SDK and runtime functions.
- **EA shared code:** The Sims 2: Castaway (`HaydnTrigg/Castaway`) is a dtk decomp of an
  EA Wii game. Its DWARF shows EASTL 1.03.00 and EA core libraries. It is the best
  candidate for matching EASTL, EAThread and allocator functions [I, not yet checked].
  No public source was found for Lion, tbsound, CCT, RCMP or SAS.
- Do not use the GitHub repos that claim to hold Boom Blox or Havok source. They are
  leaked or of unknown origin.

## Vtables [I]

`binmap.py` finds 1,239 vtables in `.data`. A vtable is a `(rtti, offset)` header
followed by two or more code pointers, the first of which is a known function start:

- `rtti` is 0, as it is for the game's classes, or a pointer to a type_info whose first
  word is a name string.
- `offset` is 0, or negative for a secondary vtable.
- The run continues over every aligned code pointer that is not a switch-table target.

`PQRS::ThrowProjectileTool`'s vtable at 0x80583890 is found with 45 slots. Its handlers at
+0x4C/+0x50/+0x54 are 0x80159370, 0x8015969C and 0x80159920 [V, throw-mod-design.md].

Pairing each vtable with its constructor (the function that stores the vtable pointer)
and that constructor's allocation tag names most game classes and their virtual methods.
That is the naming pass, step 2 of the plan.

## Starting points for the next steps [I]

The tags below mark functions that allocate the named type: good entry points, not yet
read.

- **Throwing and tools:** 0x80126000-0x8015C100. `Data::ToolData::*Params` loaders are at
  0x8012600C and 0x80126204, `BeamTool` effects at 0x8014D6F8, and `ProjectileTool` and
  `ThrowProjectileTool` at 0x80156388-0x8015B9C8.
- **Blocks:**
  - `PQRS::BlockArchetype::Load` property listeners at 0x80104008. Block properties are
    read through the generic property loader.
  - Block model creation at 0x8015FAB0: `Game::Block::BallModel`, `BevelBlockModelStatic`
    and the dynamic models.
  - Constraints at 0x8015E56C, `MobileBlock` effects at 0x801631E4, `VanishBlock` nearby.
- **Levels:**
  - The `PQRS::Core::IO` reader is at about 0x80034FE4-0x8003E000: `GroupLoader` with
    typed property listeners, `BinaryReader` and `TextReader` near 0x80038D84, and a bison (yacc)
    expression parser near 0x8003D7A4. The property listener hits at 0x8010xxxx-0x8012xxxx
    are templates instantiated by the data loaders that use the reader.
  - `PQRS::LevelBuffer` at 0x8001D4DC.
  - Levels look like a tree of groups and properties, read by name.
  - The RPK containers use EA's RefPack (`xxFB`) compression (docs/fonts.md). zlib is used
    for the `.compressed.*` assets inside them. The game's RefPack decoder is at 0x802F4D54
    (docs/levels.md).
- **Create mode saves:**
  - `PQRS::Editor::EditorLoadSave` (`LevelHeader`, `LevelData`, `PhaseData`,
    `CameraData`, `RuleDataGoalVolume`) at 0x80060C74-0x80063704.
  - `WorldLoadSave` (`EditorBlockData`, `EditorPropData`, `EditorMiiData`,
    `GoalVolumeData`) at 0x800689E8.
  - The save file I/O: `MetaGameManager::LoadFile` / `SaveFile` (0x800E0ABC, 0x800E0BA0),
    `GameServicesCreate::StorageSystem` (0x800B1918), the save glue at 0x8024D65C and
    0x8024D7A8, and EA's `MemCard` thread (0x802AB820).
- **Game loop:** already mapped in framerate.md. It sits in the EA framework (scheduler
  0x802A5040, frame driver 0x802E90C0), not in the game block.

## Method and limits

- **Function starts:**
  - `bl` targets.
  - Frame-opening instructions (`stwu r1`, `mflr r0`, and the `clrlwi r11,r1`
    aligned-stack prologue) after an instruction that ends a function: `blr`, `bctr`,
    `rfi`, `b` or padding.
  - Code pointers in `.data` at such a position.
  - Switch jump tables (`lis/addi` base, then `lwzx; mtctr; bctr`) are found first, and
    their case labels are excluded.

  Function ends are the next start, so a function followed by an unreferenced tail helper
  absorbs that helper. Sizes in the symbols file are [I].
- **String references:** found from `lis`/`addi` pairs and r13/r2 offsets. A function's
  tag is the one most of its strings agree on. Strings reached through pointer tables are
  missed. A function that loads the start of a shared string pool and reads at offsets
  from it is credited with the first string of the pool.
- **Spreading tags:** a function inherits a tag when all its callees share that tag. Hubs
  (callees with more than 40 callers, and `_savegpr`/`_restgpr`) are ignored. Calls into
  the SDK or the C runtime count only when the function already sits in an SDK or
  runtime stretch. A function also takes the tag of a gap bounded by the same tag on both
  sides. About 5% of the code is still untagged, mostly 0x8026C000-0x8028A000, parts of
  the movie codec, and stretches of the Wii SDK.
- **Signature names:** about 980 names come from Dolphin's database through
  `tools/sigmatch`. They are opcode-only matches, so they are [I]. Names that match at
  more than one address, and names from Nintendo libraries the game does not link
  (JSystem), are dropped. The ones the throw work relies on (`WPADSetAutoSamplingBuf`,
  `WPADGetLatestIndexInBuf`) agree with what was read in the disassembly.
