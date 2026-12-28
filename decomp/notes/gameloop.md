# gameloop: the game loop, frame timing and physics stepping

Decompiled C++ for the scheduler, the frame driver, the message system it uses, the
FIFO pacing and the physics step. Sources: `decomp/src/gameloop/*.cpp`, header
`decomp/include/gameloop.h`, names `decomp/names/gameloop.txt`. Check with
`python3 tools/decomp/match.py gameloop`.

Tags: **[V]** a matched function (M/ctx) or the binary shows it; **[I]** inferred.

## Result

59 functions attempted: **52 M, 1 ctx, 6 unmatched** (best 75.9-99.7%). Three of the six
are exact apart from things the tool cannot pair (see the table notes).

| File | Code | Flags (first line) |
|---|---|---|
| `scheduler.cpp` | EA scheduler bulk TU (0x802A4368?-0x802C1AFC) | `-O4,p -inline auto -fp_contract on` |
| `framedriver.cpp` | EA frame driver bulk TU (…-0x802F2E00) | `-O4,p -inline auto,level=1 -fp_contract on` |
| `events.cpp` | EA event handler base (0x802E6268-0x802E63E4) | `-O4,p -inline auto -fp_contract on` (not discriminated) |
| `gfx.cpp` | ShaderCore pacing (0x803577F0, 0x8036CA30) | default game flags (not discriminated) |
| `timing.cpp` | game block: refresh rate, physics step | default game flags |

## 1. Compiler and flags in the EA framework (finding)

**Same compiler line as the game (Wii/1.0RC1 behaviour, `-O4,p`), but inlining is ON
in the EA framework TUs.** [V for the behaviour; I for the exact build, as for the game]

Evidence:

1. **Compiler line.** With the EA files compiled by `GC/3.0a5.2` or `GC/3.0a3` the total
   drops from 52 M to 44 M (FixedTime `operator+`/`-` 49.5%, `GetSeconds` 84.6%,
   `SetSeconds` 94%, `SetRates` 91.3%, `GameClient::Render` 85%). Every Wii build gives
   the same result on what was tried (Wii/1.0RC1, 1.0a, 1.1, 1.3, 1.7). [V]
2. **Float to 64-bit int.** `FixedTime::SetSeconds` calls `__cvt_dbl_usll`. GC/3.0+ and
   the Wii builds emit that name for a *signed* `(long long)` cast and `__cvt_dbl_ull`
   for unsigned (GC/2.x emits `__cvt_dbl_usll` for both). So the source casts to `s64`. [V]
3. **Inlining on, scheduler TU.** `TimeManager::CreateInstance` (0x802A54FC) has the
   `TimeManager` and `EventHandler` constructors inlined into it (base vtable store,
   `++s_eventHandlerCount`, derived vtable, `m_mode = 0`, three `Subscribe` calls). It
   only reaches ctx with `-inline auto`; with `-inline off` (game flags) both
   constructors are out-of-line calls, and even an implicit constructor stays out of
   line with `-inline off` (checked in a scratch file). `Scheduler_Update` also inlines
   the start-time helper shared with `Scheduler_GetElapsedMs`, and the inline
   comparison operators. [V]
4. **Calls only go forward.** In 0x802A3000-0x802A6CDC, 48 direct calls to other
   functions in the range go forward and 1 goes backward (to a 0xE4-byte function). With
   auto-inlining, a small function defined earlier gets inlined, so only calls to later
   (or large) functions survive. Tail calls (`b`) to later functions are kept
   (`Scheduler_SetRenderHz`, `SetTickPeriod`). [V scan; I reading]
5. **Frame driver: depth-limited.** `Game_Tick` needs its inline send helper inlined
   (61% with `-inline off`, M with inlining), but `GameClient::Tick` (0x802F2CE4, later
   in the same TU) is a bare `b Game_Tick`: plain `-inline auto` inlines `Game_Tick`
   into it (0%). `-inline auto,level=1` gives both: a function that already contains
   inlined code is not inlined again. So the frame-driver TU was built with a lower
   inline depth than the scheduler TU, or `Game_Tick` was over the original build's
   size limit. [V that level=1 matches; I which setting it really was]
6. **No `stmw`.** `Scheduler_Update` saves r23-r31 with `_savegpr_23`, so
   `-use_lmw_stmw` is off here too. [V]
7. **`-O4,s` vs `-O4,p`.** Not discriminated by the FixedTime functions; `-O4,s` drops
   `Unsubscribe` to 45%. `-O2` drops 5 of 11 FixedTime functions. [V]
8. **Strings in the frame driver are 4-aligned in `.rodata`** (0x80565820…). Wii/1.0RC1
   (and every other build tried) packs `-str readonly` literals unaligned (0xBC, 0xCF,
   0xE1…), so these are not readonly literals. Writing them as `static const char k_x[]`
   arrays reproduces the original addressing exactly (section anchor + aligned
   offsets). Literal strings elsewhere in the TU ("RwUInt32", "RwCamera*") are ordinary
   `.data` literals. [V codegen; I that EA declared them as arrays, e.g. via a macro]
9. **Bulk TUs.** The scheduler's `.bss` (0x8061A3A0-0x8061ACD8) is initialised by a
   `__sinit` at **0x802C1AFC**, which also constructs the FixedTime arrays with
   `__construct_array` (ctor 0x802C1FEC) and the 4-byte time-unit arrays at
   0x8061A950/960/968 (ctor 0x800124D0, dtor 0x80011B90). So the scheduler is one
   ~120 KiB bulk TU, and `Scheduler_Update` addresses its globals from the TU's first
   `.bss` object (0x8061A3A0, the command line), exactly as our compile does from
   `...bss.0` once the globals are defined in the file. [V]

Two oddities point at a compiler difference that we could not pin down [I]:

- Wii/1.0RC1 puts a `nop` before the loop body in `EventHandler::Unsubscribe` (aligns
  it to 8); the original has none. GC/3.0a5.2, Wii/1.7 and 0x4201_127 do the same or
  worse; three source shapes did not remove it. `Gfx_WaitFifo`, with a similar loop,
  matched without padding.
- `FixedTime::GetThirdMs`: the low-word `mulli` of a 64-bit `* 3` is scheduled before the
  high-word `add` in the original, after it in ours; 8 compilers and 9 source shapes give
  the same 85%.

## 2. Functions

Verdicts from `match.py` (M = exact, ctx = exact but for TU data, % = best).

| Address | Mangled name | Demangled (our names) | Size | Verdict | Notes |
|---|---|---|---|---|---|
| 0x800B9B50 | `GetRefreshHz__Fv` | `GetRefreshHz()` | 0x8 | M | returns `g_refreshHz` |
| 0x8013D7E0 | `GetTickSeconds__Fv` | `GetTickSeconds()` | 0x28 | M | `1 / GetRefreshHz()` |
| 0x8013D808 | `GetTickMs__Fv` | `GetTickMs()` | 0x28 | M | |
| 0x800FD47C | `Update__14PhysicsManagerFfPv` | `PhysicsManager::Update(float, void*)` | 0x1A0 | M | "Physics_Step" in symbols/. Needed EASTL-style `const_iterator` loops (the converting copy constructor is not elided) |
| 0x80067888 | `end__28GlList<P17PhysicsController>Fv` | `GlList<PhysicsController*>::end()` | 0x4 | M | EASTL list instantiation (weak copy) |
| 0x80067894 | `begin__28GlList<…>Fv` | `GlList<PhysicsController*>::begin()` | 0x8 | M | |
| 0x8006788C | `__ct__80GlListIterator<…>FP32GlListNode<…>` | iterator(node*) | 0x8 | M | |
| 0x800F48A8 | `__pp__82GlListIterator<…const…>Fv` | const_iterator::operator++ | 0x10 | M | |
| 0x800F48E4 | `__ml__82GlListIterator<…const…>CFv` | const_iterator::operator* | 0xC | M | |
| 0x800FD674 | `__ne<…>__FRC82…RC80…_b` | operator!=(const_iterator, iterator) | 0x1C | M | free template, as in EASTL |
| 0x800FD690 | `__ct__82GlListIterator<…>FRC80…` | const_iterator(const iterator&) | 0xC | M | |
| 0x800FD61C | `__ne<…PhysicsListener…>…` | operator!= | 0x1C | M | second list type |
| 0x800FD638 | `end__26GlList<P15PhysicsListener>Fv` | `GlList<PhysicsListener*>::end()` | 0x4 | M | |
| 0x800FD63C | `__ct__74GlListIterator<…>FP30…` | iterator(node*) | 0x8 | M | |
| 0x800FD644 | `__pp__76GlListIterator<…>Fv` | const_iterator::operator++ | 0x10 | M | |
| 0x800FD654 | `__ml__76GlListIterator<…>CFv` | const_iterator::operator* | 0xC | M | |
| 0x800FD660 | `__ct__76GlListIterator<…>FRC74…` | const_iterator(const iterator&) | 0xC | M | |
| 0x800FD66C | `begin__26GlList<P15PhysicsListener>Fv` | `::begin()` | 0x8 | M | |
| 0x802A47A8 | `CommandLine_Get__Fv` | `CommandLine_Get()` | 0xC | M | `&g_commandLine` |
| 0x802A47B4 | `CommandLine_Get2__Fv` | `CommandLine_Get2()` | 0xC | M | same object |
| 0x802A4E24 | `Scheduler_Reset__Fv` | `Scheduler_Reset()` | 0x5C | M | clears mode, frame times, history |
| 0x802A4E80 | `Scheduler_CreateTimeManager__Fv` | | 0x4 | M | `b TimeManager::CreateInstance` |
| 0x802A4E84 | `Scheduler_SetEnabled__Fv` | | 0xC | M | |
| 0x802A4E90 | `Scheduler_GetElapsedMs__Fv` | `Scheduler_GetElapsedMs()` | 0x74 | 99.7% | exact; dtk splits the 8-byte `s_startTime` at +4 (`lbl_805E43E4`), so `s_startTime+0x4` never pairs (tool issue) |
| 0x802A4F84 | `Scheduler_SetRates__Fff` | `Scheduler_SetRates(float, float)` | 0xBC | M | resets clocks, **clears the client**, sets periods |
| 0x802A5040 | `Scheduler_Update__Fv` | `Scheduler_Update()` | 0x478 | 75.9% | logic complete. Left: register allocation (original uses r23-r31 and a CR save, keeps the render-due bool in cr4), one more `FixedTime` copy, the `s_startTime`/`s_lastTime` dtk split, the `.bss` anchor name, and a `trap` at the end (ticked && !rendered) that needs inline asm or an intrinsic we do not have |
| 0x802A54B8 | `Scheduler_SetRenderHz__Ff` | | 0xC | M | tail call |
| 0x802A54C4 | `Scheduler_SetClient__FP15SchedulerClient` | | 0x8 | M | |
| 0x802A54CC | `Scheduler_SetTickPeriod__Ff` | | 0x10 | M | |
| 0x802A54DC | `Scheduler_SetRenderPeriod__Ff` | | 0x10 | M | |
| 0x802A54EC | `Scheduler_GetTickPeriod__Fv` | | 0x10 | M | |
| 0x802A54FC | `CreateInstance__11TimeManagerFv` | `TimeManager::CreateInstance()` | 0xCC | ctx | tag string "TimeManager::Instance" in `.data`; needs `-inline auto` |
| 0x802A55C8 | `__dt__11TimeManagerFv` | `TimeManager::~TimeManager()` | 0x88 | M | |
| 0x802A5650 | `Scheduler_GetMode__Fv` | | 0xC | M | `s_timeManager->m_mode` |
| 0x802A565C | `__ct__9FixedTimeFi` | `FixedTime(int ms)` | 0x30 | M | |
| 0x802A568C | `__ct__9FixedTimeFUxUx` | `FixedTime(u64, u64)` | 0x54 | M | ticks·65536 / ticksPerMs |
| 0x802A56E0 | `SetMs__9FixedTimeFi` | | 0x1C | M | |
| 0x802A56FC | `SetSeconds__9FixedTimeFf` | | 0x90 | M | signed `s64` cast |
| 0x802A578C | `GetMsRounded__9FixedTimeCFv` | | 0x28 | M | |
| 0x802A57B4 | `GetSeconds__9FixedTimeCFv` | | 0x6C | M | |
| 0x802A5820 | `__apl__9FixedTimeFRC9FixedTime` | `operator+=` | 0x24 | M | |
| 0x802A5844 | `__pl__9FixedTimeCFRC9FixedTime` | `operator+` | 0x30 | M | 8-byte class returned in r3:r4 |
| 0x802A5874 | `__mi__9FixedTimeCFRC9FixedTime` | `operator-` | 0x30 | M | |
| 0x802A58A4 | `__lt__9FixedTimeCFRC9FixedTime` | `operator<` | 0x2C | M | |
| 0x802A58D0 | `GetThirdMs__9FixedTimeCFPi` | `GetThirdMs(int*)` | 0x3C | 85.0% | scheduling only (above) |
| 0x802BEA64 | `HandleMessage__11TimeManagerFP7Message` | `TimeManager::HandleMessage` | 0x4C | M | the pause state machine |
| 0x802C1FEC | `__ct__9FixedTimeFv` | `FixedTime()` | 0x4 | M | `blr`; trivially |
| 0x802E6268 | `__dt__12EventHandlerFv` | `EventHandler::~EventHandler()` | 0xA0 | M | sends iMsgOnDeleteEntity(this) |
| 0x802E6308 | `Subscribe__12EventHandlerFP5MsgIdiUs` | | 0x18 | M | |
| 0x802E6320 | `Unsubscribe__12EventHandlerFP5MsgId` | | 0xC4 | 98.0% | one alignment `nop` before the loop (above) |
| 0x802E90C0 | `Game_Tick__Fv` | `Game_Tick()` | 0xD0 | M | |
| 0x802E9190 | `Game_RegisterSystemMsgs__Fv` | | 0x128 | 98.6% | ctx in substance: all 15 name offsets shift by 0xC8 uniformly; the tool's ctx rule only knows `.data`, these are in `.rodata` |
| 0x802E97C4 | `Game_Nop__Fv` | | 0x4 | M | |
| 0x802E97C8 | `Game_RegisterRenderMsgs__Fv` | | 0x68 | 98.9% | same: uniform 0xC8 shift in `.rodata` |
| 0x802F2CE4 | `Tick__10GameClientFv` | `GameClient::Tick()` | 0x4 | M | needs inline depth 1 |
| 0x802F2CE8 | `SkipFrames__10GameClientFb` | `GameClient::SkipFrames(bool)` | 0x1C | M | |
| 0x802F2D04 | `Render__10GameClientFv` | `GameClient::Render()` | 0x38 | M | |
| 0x803577F0 | `Gfx_SetSwapInterval__Fbi` | | 0xC | M | |
| 0x8036CA30 | `Gfx_WaitFifo__Fv` | `Gfx_WaitFifo()` | 0x6C | M | the busy-wait |

Not attempted (read, described below): `main` 0x800B117C (its main loop has 128 × 32
`nop`s, which needs inline asm), `Scheduler_RunPass` 0x802E9700 and `Game_Init`
0x802E92B8 (function-local statics with compiler-generated `$` names and guard
variables that the names files cannot pair), `Game_DrawFrame` 0x802E9830 (ten-argument
render-region calls; out of time), `Video_Init` 0x8036CC84, `Gfx_BeginFrame` 0x8036330C.

## 3. Structures

| Type | Offset | Field | Tag |
|---|---|---|---|
| `FixedTime` (8) | 0x0 | `s64 m_value`: ms in 48.16 fixed point | [V] |
| `SchedulerClient` vtable | +0x8 / +0xC / +0x10 | `Tick`, `Render`, `SkipFrames(bool)` | [V] |
| `g_gameClient` 0x805E47C4 | 0x0 | vptr 0x805AAEC0 only | [V] |
| `s_schedTimes[3]` 0x8061AC98 | | now, next render, next tick | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| `s_schedPeriods[3]` 0x8061ACB0 | | [0] ?, [1] render period, [2] tick period | [V] (set by the matched SetTick / SetRenderPeriod) |
| `s_renderStamps[2]` 0x8061ACC8 | | tick deadlines, double-buffered by `s_renderStampIndex` (0x805E43E8) | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| `SchedFrameTimes` 0x8061A950 | 0x0 | `m_now`: now in 1/3 ms | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| | 0x4 | `m_tickTime`: game time, +1 tick per tick **in mode 0 only** | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| | 0x8 | `m_renderTime`: interpolated between the last two ticks | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| | 0xC | `m_renderDue`: render deadline | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| `SchedTickHistory` 0x8061A960 | 0x0/0x8/0x10 | `m_tickTime[2]`, `m_due[2]`, `m_index` | [V] disassembly only (Scheduler_Update is unmatched, 75.9%) |
| (both above) | | really arrays of a 4-byte class with an empty ctor/dtor (`__sinit` 0x802C1AFC) | [V] |
| `g_commandLine` 0x8061A3A0 | | 0x5B0 bytes; argc/argv parsed by 0x802A47C0, flags read by 0x802A4874 | [I role] |
| `TimeManager` (8) | 0x0 / 0x4 | vptr 0x805A2208; `m_mode` 0 running, 1 paused, 2 frozen | [V] |
| `s_timeManager` 0x805E4400 | | the instance | [V] |
| `EventHandler` | 0x0 | vptr 0x805AAD38: +0x8 dtor, +0xC `HandleMessage` (pure) | [V] |
| `MsgId` (8, `.sbss`) | 0x0 / 0x4 | subscriber list; `s16` count | [V] |
| `Message` (8) | 0x0 / 0x4 | list; payload | [V] |
| `MsgNode` | 0x0/0x4/0x8/0xC | next, prev, handler, `s16` refs; list head +0x12/+0x13 = dispatch flags | [V] |
| `g_nullMsgList` 0x805E46A8 | | "no subscribers" list | [V] |
| `g_msgNodePool` 0x805E4808 | +0x8/+0xC | free list, used count | [V] |
| `PhysicsManager` | 0x4 | `hkWorld*` | [V] |
| | 0xC / 0x30 | two EASTL lists (controllers, listeners) | [V] |
| | 0x3C / 0x40 | `bool m_paused`; `float m_lastStep` | [V] |
| `g_tickCount` 0x805E4780 | | +1 per `Game_Tick`, sent as the iMsgRunningTick payload | [V] |
| `s_gameRunning` 0x805E2E80 | | `Game_Tick` does nothing while 0 | [V] |
| `s_framesToSkip` 0x805E47C0, `s_drawEnabled` 0x805E2E88 | | `SkipFrames(true)` skips 5 renders | [V] |
| frame pacing | | `s_swapEnable` 0x805E4B90, `s_swapInterval` 0x805E4B8C, `s_fifoWriteIndex` 0x805E4B7C, `s_fifoCount` 0x805E4BA0, `s_fifoBusy[]` 0x8064E908, `s_gxRunning` 0x805E3221, `s_retraceCount` 0x805E4CB8 | [V] |

## 4. For mods: frame rate, timing, pause

**Correction to docs/framerate.md.** `Game_Tick` does not call `Tick(1)` on a tickable
list. It sends three messages, `s_curPreTick`, `s_curTick` (payload = `g_tickCount`) and
`s_curPostTick`, to their subscribers [V]. The loop over r13-0x4A48 that calls
`vtbl+8(obj, 1)` is the **deferred-delete** pass: r13-0x4A48 is the `iMsgDeleteEntity`
message (registered by `Game_Init` with the name string at 0x80565838), vtbl+8 is the
virtual destructor and 1 means "delete" [V]. The "Tick(1)" reading should be revised; the
frame-counting conclusion stands (game logic advances once per tick message, not by dt).

Hook points:

- **Rate:** `Scheduler_SetRates(tickHz, renderHz)` 0x802A4F84 (called once from
  `Game_Init` with `g_refreshHz` twice), or `Scheduler_SetTickPeriod` 0x802A54CC /
  `Scheduler_SetRenderPeriod` 0x802A54DC at any time (in the binary only `SetRates` calls
  them; movie playback writes `s_schedPeriods` through its own code). `s_schedPeriods[1]`/`[2]` are the
  live periods. Separate tick and render rates are supported natively, and the render
  path already interpolates: `s_frameTimes.m_renderTime` is the game time between the
  last two ticks at the moment of the render (option C of framerate.md has its clock
  already) [V].
- **Pause:** the system has Running / Paused / Frozen modes. The current tick messages
  are either the Running set (iMsgRunningPreTick/Tick/PostTick), the GSC set (chosen by
  the byte r13-0x517C in `Game_Init`), or the Paused set [V for the sets; I who switches
  them]. `TimeManager::HandleMessage` 0x802BEA64 sets `m_mode` from which pre-tick
  message arrives, and `Scheduler_Update` only advances game time
  (`s_frameTimes.m_tickTime`) in mode 0 [V]. To pause: send iMsgSetPausedMode
  (`s_msgSetPausedMode` 0x805E4710) or switch `s_curPreTick/s_curTick/s_curPostTick`
  (0x805E4788/90/98) to the Paused ids [I, untested]. `s_gameRunning` = 0 stops all tick
  messages but not rendering [V].
- **Physics:** `PhysicsManager::Update(maxStep, arg)` 0x800FD47C. Havok always gets the
  full `1 / GetRefreshHz()`; controllers and listeners get `min(maxStep, 1/hz)`;
  `m_paused` (+0x3C) skips everything [V]. A 120 Hz physics mod can call
  `hkWorld_stepDeltaTime` twice with half the step here.
- **Render skip / FIFO:** `GameClient::SkipFrames(true)` skips 5 renders.
  `Gfx_WaitFifo` 0x8036CA30 is the spin loop to replace with an idle wait; it exits early
  if `s_gxRunning` is 0 and aborts the frame after 10 retraces [V].
- **Hang guard:** `Scheduler_Update` clamps one pass's elapsed time to 100 ms, so after a
  long stall game time jumps at most 100 ms [V, disassembly 0x802A5120-0x802A5168; the function is unmatched]. With at most one tick per pass and
  `nextTick` reset to `now` when behind, a slow host gives slow motion, not skipped ticks
  [V, matches framerate.md].
- **Memory low-water mark:** `Scheduler_RunPass` tracks free memory each pass when the
  command-line flag "memorylwm" is set (r13-0x4960, set in `Game_Init`) [I].

## 5. Open questions

- Who sends iMsgSetPausedMode and switches the current tick messages to the Paused set
  (not found yet; probably the front end's pause menu).
- What `Scheduler_Sleep` 0x80313534 does: while an object at r13-0x47E0 exists it keeps
  calling 0x8033D5A0 (and 0x8031DD20) for up to 2 ms of `Scheduler_GetElapsedMs`;
  perhaps streaming or audio servicing. It runs at the start of every pass.
- The 0xFFFF priority passed to `Subscribe` is materialised as `lis r31,1; subi; clrlwi`
  in the original and in ours; meaning of the priority and the `int` argument.
- The exact inline setting of the frame-driver TU (depth 1 vs a size limit).
- The `trap` at the end of `Scheduler_Update`.
- `PhysicsAux` (0x805FADEC) and `ModeWord` (0x805E920C) roles in the physics step.

## 6. Tooling problems

- dtk splits 8-byte `.sbss` variables read in halves (`s_startTime` → `lbl_805E43E4`,
  `s_lastTime` → `lbl_805E43FC`), so `x+0x4` relocations never pair. A names entry cannot
  merge them.
- The ctx rule only accepts `.data`; string pools in `.rodata` (the frame driver's message
  names) with a uniform offset shift are reported as percentages.
- The first line of `match.py`'s output always prints the default flags, even when files
  override them.
- Function-local statics get compiler names like `s_x$70` and `@GUARD@…`; there is no way
  to pair them with the DOL's `lbl_` symbols.
