# Binary map of main.dol

Step 1 of [the decomp plan](decomp-plan.md): what is in `main.dol`, where each library
sits, and how much of the code is Boom Blox's own. Addresses are for RBKE69 revision 0.

Tags, as in [framerate.md](framerate.md):

- **[V]** verified: read in the disassembly or the DOL header, or measured in a running
  game.
- **[I]** inferred: follows from string evidence, signatures or the call graph, but not
  checked one by one.

Named functions and globals are in [`symbols/RBKE69.txt`](../symbols/RBKE69.txt). To
rebuild the derived data this page is based on (it quotes game strings, so it stays in
`build/`):

```sh
build/venv/bin/python tools/re/binmap.py orig/main.dol --map build/symbols/symbols.map --out build/binmap
```

`build/binmap/funcs.tsv` lists every function with its tag and the strings it uses,
`regions.txt` the runs of same-tagged functions, and `vtables.tsv` candidate vtables.

## Short answer

- **Codename:** `PQRS` is Boom Blox's codename (EA LA showed "a game code-named PQRS" at
  E3 2007). Everything under `PQRS::` is the game itself, not a shared engine [I, from
  public sources].
- **Size:** 5.57 MB of code (0x550560 bytes in two text sections), about 35,500 functions
  by our boundary heuristic [V for bytes, I for the count].
- **Game code:** one contiguous block, **0x8000DFA8 to 0x80251234: 2.27 MB, about 42% of
  the code, about 22,000 functions** [I]. It also holds the EASTL template code the game
  instantiates, so the hand-written part is smaller.
- **The rest** [I]:
  - Havok (13%)
  - Wii SDK, NintendoWare home button menu and the Metrowerks libraries (20%)
  - EA's shared libraries (19%): Lion effects, the ShaderCore/RenderWare-style renderer,
    audio, CCT animation, the EA Wii framework, memory cards, the movie player and the
    file system
- **Class names are in the binary,** but as allocation tags, not as RTTI [V]:
  - The game's classes have no RTTI. Only the Metrowerks `std::` classes carry RTTI name
    strings.
  - Every `new` takes a tag string such as
    `PQRS::Game::ProjectileTool::ThrowProcessor::HeapMem`.
  - There are 734 distinct `PQRS::` tags. By namespace: Editor 169, Shell (menus) 143,
    Game 110, Data 50, Core 48, SpawnerData 17, World 13, Block 9.
  - A function that uses a tag is usually that class's owner or constructor. This is the
    best naming lever we have.
- **No assert framework, and few source paths:** the binary holds 91 source file names,
  almost all from EA libraries and Havok [V]. Game functions are named only through
  allocation tags and a few debug messages.

## DOL layout [V]

| Section | Address | Size | Contents |
|---|---|---|---|
| text0 | 0x80004000-0x800068E0 | 0x28E0 | `.init`: `__start` 0x8000412C (entry), `__init_registers`, `__init_data`, memset/memcpy |
| text1 | 0x80008720-0x80556480 | 0x54DD60 | `.text`: everything else |
| data0 | 0x800068E0 | 0x18E0 | `extab` (C++ exception tables) |
| data1 | 0x800081C0 | 0x560 | `extabindex` |
| data2 | 0x80556480 | 0x1A0 | `.ctors` (static constructors) |
| data3 | 0x80556620 | 0x20 | `.dtors` |
| data4 | 0x80556640 | 0x17B60 | `.rodata` |
| data5 | 0x8056E200 | 0x72F00 | `.data`: vtables, string tables, parameter tables |
| data6 | 0x805E1100 | 0x2BA0 | `.sdata` (r13 = `_SDA_BASE_` 0x805E9100) |
| data7 | 0x805E5800 | 0x2C60 | `.sdata2` (r2 = `_SDA2_BASE_` 0x805ED800) |

`.bss` follows `.sdata` (globals such as the scheduler block at 0x8061A3A0 live there).
The section roles are the standard CodeWarrior order, inferred from sizes and contents
[I].

## Library regions

CodeWarrior keeps each object file's functions together and links libraries in blocks,
so tags from direct evidence spread to the untagged functions between them. Boundaries
are good to a few KB. "Direct" means a string, an SDK signature match, or a source file
name in the function itself.

| Range | Size | What | Evidence |
|---|---|---|---|
| 0x80004000-0x800068E0 | 11 KB | `.init`, CodeWarrior startup | sigmatch: `__init_registers`, `__init_data`, `__fill_mem` [I] |
| 0x80008720-0x8000DFA8 | 22 KB | Game, Wii Remote speaker and audio glue | `PQRS::Audio::WiimoteSpeaker`, `ChannelManager::AcquireAndStartPlaying`, "WiiWAV" [I] |
| **0x8000DFA8-0x80251234** | **2.27 MB** | **Game code (`PQRS::`) and its EASTL instantiations** | 960 functions with direct game strings, spread across the whole range. `main` 0x800B117C and all the throw code (0x80156388-0x8015A6A8) are inside it [V for those addresses] |
| 0x80251234-0x80268000 | 92 KB | EA file system (`filesys.cpp`, `hlafile.cpp`, `hlsfile.cpp`; `big_vfs.cpp` is named in the binary but its code was not located) and NAND storage glue | source file names [I] |
| 0x80268000-0x8026C000 | 16 KB | zlib inflate | zlib's own error strings ("invalid block type", "incorrect header check") [I] |
| 0x8026C000-0x8028A000 | 120 KB | Unlabelled: EA utility code with no strings (the "SND library" heap dump sits at 0x8026FDB0) | [I] |
| 0x8028A000-0x802C2BC8 | 230 KB | EA Wii framework: EAThread, memory cards (`MemCard::`, `EAUK::MEMCARD`), the `CLI` debug console, the game-loop scheduler (0x802A5040), the Wii Remote layer (0x8029E000-0x802A1000), the localisation database, the `RCMP` movie player and subtitles, `shpcreate.cpp`, and MSL C++ `basic_string` | strings, framerate.md [I] |
| 0x802C2BC8-0x802E6A70 | 143 KB | **Lion** particle, geometry, light and post-processing effects; "Gropers" (material bindings) | `Lion*.cpp`, `Particle*.cpp`, `Gropers.cpp` [I] |
| 0x802E6A70-0x802F34E8 | 51 KB | EA allocators (`GlobalAllocator`, `GeneralAllocatorDebug`), the RenderWare event registry, the frame driver (`Game_Tick` 0x802E90C0, `Game_DrawFrame` 0x802E9830) | strings, framerate.md [I] |
| 0x802F34E8-0x80343BBC | 330 KB | Interleaved: `SAS` streaming (audio and assets, `cGushAssetList`), the `RFW` render framework, fonts, `ModelRender`, `ModelInstanceManager`, `ModelSkinManager` and the `Scubi` scene description | source file names [I] |
| 0x80343BBC-0x803517A8 | 56 KB | EA audio services (`Audio::AudioServicesHandler`, `Audio::AudioMain`) | strings [I] |
| 0x803517A8-0x8037183C | 128 KB | **ShaderCore renderer**: material and texture managers, primitive builder, scene, TGA and shape loaders; GX frame begin and FIFO wait (0x8036330C, 0x8036CA30), video init (0x8036CC84) | `texturemanager.cpp`, `scene.cpp`, framerate.md [I] |
| 0x8037183C-0x8038ACD8 | 103 KB | **CCT** (`EA::CCT`, character animation: skeletons, blend stacks, transitions; drives the Miis) | `CCT::` strings [I] |
| 0x8038ACD8-0x8039D994 | 76 KB | `RCMP` VP6 movie codec and YUV renderer, EA memory pools | strings [I] |
| 0x8039D994-0x803BB840 | 120 KB | **EA audio engine** ("tbsound": banks, streamers, sentences, the MP3 monitor) | `tb*.cpp`, `cbank.cpp`, `mapstreamer.cpp` [I] |
| 0x803BB840-0x8043A744 | 507 KB | **Wii SDK** (OS, GX, DVD, NAND, SC, IPC, WPAD/KPAD, Bluetooth stack, AX, DSP, VI, and more) | about 800 signature matches [I] |
| 0x8043A744-0x80458014 | 118 KB | **NintendoWare home button menu** (`nw4hbm`, `homebutton`) | strings and signatures [I] |
| 0x80458014-0x80485430 | 181 KB | Wii SDK, continued: DB, NWC24 (WiiConnect24 mail), network and KD | signatures, `NWC24Config.c` [I] |
| 0x80485430-0x804A8390 | 143 KB | **Metrowerks runtime and MSL** (C and C++, exceptions, iostreams, math), then MetroTRK | signatures, RTTI strings [I] |
| 0x804A8390-0x80556480 | 696 KB | **Havok** physics (collision, broadphase, solver, continuous simulation) | Havok timer strings (`TtRayCast`, `3AxisSweep`), `hk*.cpp`; `hkSimulation` vtable targets at 0x804F4D10 and 0x804F5584 (framerate.md) [I] |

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
  game's would name many of the 2,300 untagged SDK and runtime functions.
- **EA shared code:** The Sims 2: Castaway (`HaydnTrigg/Castaway`) is a dtk decomp of an
  EA Wii game. Its DWARF shows EASTL 1.03.00 and EA core libraries. It is the best
  candidate for matching EASTL, EAThread and allocator functions [I, not yet checked].
  No public source was found for Lion, tbsound, CCT, RCMP or SAS.
- Do not use the GitHub repos that claim to hold Boom Blox or Havok source. They are
  leaked or of unknown origin.

## Vtables [I]

`binmap.py` finds 1,261 candidate vtables in `.data`: runs of two or more function-start
pointers after a `(0, 0)` header, which is CodeWarrior's layout without RTTI.
`PQRS::ThrowProjectileTool`'s vtable at 0x80583890 is one of them [V, throw-mod-design.md].
A table of vtable to constructor (the function that stores the vtable pointer) to
allocation tag would name most game classes and their virtual methods. That is the
first job of each system step.

## Starting points for the next steps [I]

The tags below mark functions that allocate the named type: good entry points, not yet
read.

- **Throwing and tools (step 2):** 0x80126000-0x8015C100. `Data::ToolData::*Params`
  loaders are at 0x8012600C and 0x80126204, `BeamTool` effects at 0x8014D6F8, and
  `ProjectileTool` and `ThrowProjectileTool` at 0x80156388-0x8015B9C8.
- **Blocks (step 3):**
  - `PQRS::BlockArchetype::Load` property listeners at 0x80104008. Block properties are
    read through the generic property loader.
  - Block model creation at 0x8015FAB0: `Game::Block::BallModel`, `BevelBlockModelStatic`
    and the dynamic models.
  - Constraints at 0x8015E56C, `MobileBlock` effects at 0x801631E4, `VanishBlock` nearby.
- **Levels (step 4):**
  - The `PQRS::Core::IO` reader (`GroupLoader` with typed property listeners,
    `BinaryReader`, `TextReader`, and a yacc expression parser): functions from 0x80034FE4
    to 0x80125F40.
  - `PQRS::LevelBuffer` at 0x8001D4DC.
  - Levels look like a tree of groups and properties, read by name.
  - `PQRS::Core::AssetCompression` together with zlib (0x80268000) suggests the archives
    are zlib-compressed.
- **Create mode saves (step 5):**
  - `PQRS::Editor::EditorLoadSave` (`LevelHeader`, `LevelData`, `PhaseData`,
    `CameraData`, `RuleDataGoalVolume`) at 0x80060C74-0x80063704.
  - `WorldLoadSave` (`EditorBlockData`, `EditorPropData`, `EditorMiiData`,
    `GoalVolumeData`) at 0x800689E8.
  - The save file I/O: `MetaGameManager::LoadFile` / `SaveFile` (0x800E0ABC, 0x800E0BA0),
    `GameServicesCreate::StorageSystem` (0x800B1918), and EA's `NStorage::CClient` and
    `MemCard` threads (0x8024D65C, 0x802AB000).
- **Game loop (step 6):** already mapped in framerate.md. It sits in the EA framework
  (scheduler 0x802A5040, frame driver 0x802E90C0), not in the game block.

## Method and limits

- **Function starts:** `bl` targets; frame-opening instructions after a `blr` or padding
  (`stwu r1`, `mflr r0`, and the `clrlwi r11,r1` aligned-stack prologue); code pointers in
  `.data`. Function ends are the next start, so a function with an unreferenced tail
  helper absorbs that helper. Sizes in the symbols file are [I].
- **String references:** found from `lis`/`addi` pairs and r13/r2 offsets. Strings
  reached through pointer tables are missed.
- **Spreading tags:** an untagged function takes a tag when its callees, ignoring hubs
  such as memcpy, all share one tag. It also takes the tag of a gap bounded by the same
  tag on both sides. About 5% of the code (0x4B5F0 bytes) is still untagged, mostly
  0x8026C000-0x8028A000 and stretches of the Wii SDK.
- **Signature names:** about 1,100 names come from Dolphin's database through
  `tools/sigmatch`. They are opcode-only matches of at least 32 bytes and are [I]. The
  ones the throw work relies on (`WPADSetAutoSamplingBuf`, `WPADGetLatestIndexInBuf`)
  agree with what was read in the disassembly.
