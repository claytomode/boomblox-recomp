# Windows performance: what we measured and what to try next

The recompiled game code runs at about half speed on Windows. This explains why the Windows
build runs the game on Dolphin's JIT instead (see "Windows: JIT mode" in the README), what we
measured and tried, and what could make the recompiled code full speed on Windows.

All numbers are from one machine: Ryzen 7 5800X3D (boosts to about 4.35 GHz under load),
RTX 3070, 64 GB RAM, Windows 11, Vulkan. Most come from one save state, a gameplay spot the
player found slow. "First 20 s" means the average of the window title's FPS over the first
20 seconds after loading it.

## Symptoms

- Menus mostly ran at 60. In gameplay the game held 25 to 33 FPS, dropping to single
  digits at scene changes.
- The audio sounded doubled and garbled. That is Dolphin's audio when the emulated
  console runs slower than real time, not a separate bug.

## What it is not

| Suspect | Finding |
|---|---|
| CPU clock, BIOS, power plan | Boosts to about 4.35 GHz while the game runs, on the Balanced plan |
| Timer resolution | 1 ms |
| Memory integrity (VBS) | Enabled in settings but not running |
| GPU or graphics API | The video thread is nearly idle. Vulkan 29.8 FPS, Direct3D 11 27.7 FPS (first 20 s) |
| Shader compilation | Would show as stutter that goes away on revisits. This is a steady half speed |
| The throw mod | Without mods: 31.9 FPS vs 29.8 (about 7%) |

During the slow part, one CPU thread (the one running the game code) is at 100%.
Sampling its instruction pointer at that point:

- about 69% in the recompiled module (`gRBKE69_recomp.dll`),
- about 29% in the ModernGekko runtime: mod hook lookups (`ModManager::Dispatch` and
  `HostCallContains`, about 9%), REL section bookkeeping (about 3%), and the dispatcher
  (`StaticRecompCore::Run`, `ResolveNativeAddress`, `ChunkIndexOf`, about 6%),
- within the module, about 13% in floating-point helpers (`ppc_psq_store_inline`,
  `ppc_fsubs` and similar).

No stack probes (`__chkstk`) and no large XMM register saves turned up in hot functions.

## What we tried

| Change | Result | Kept |
|---|---|---|
| Build the module with Clang (VS's clang-cl) instead of MSVC | Matches the other recomps' advice; the ModernGekko guide measured MSVC about 40% slower | yes |
| `-O3 -march=x86-64-v3` (AVX2, BMI, MOVBE) | Part of the 23-29 to 30-39 FPS gain with idle skip | yes |
| Idle skip: `StaticRecompIdlePC = 0x8036CB38` (the FIFO-wait busy loop in the function at `0x8036CA9C`) | Removed the largest hot spot; some scenes rose from about 28 to 40-58 FPS | local `Dolphin.ini` only, not needed in JIT mode |
| Inline `dcbst`/`dcbf`/`dcbi` (`dolrecomp-inline-data-cache-ops.patch`) | Runtime round trips fell from millions to about 65,000; +5 to 9% | yes |
| Rescan REL sections only after an icache invalidation | No measurable change | no |
| Loop budget 4096, call depth 128 (as the SpongeBob and WMXIX ports use) | No change at first, slightly slower later | no |
| Dolphin's Jit64 core | **59.9 FPS, locked**, but mods did not run | became JIT mode |
| JIT mode: Jit64 with mod hooks compiled into its blocks (`moderngekko-jit-mode-with-mods.patch`) | **59.9 FPS locked** with fastmem; pull-back throws verified with simulated mouse input (press, release, strength and grade all logged) | yes, Windows default |

Best result for the recompiled code: 30.5 FPS over the first 20 s and 38.7 over 40 s.

### Second round (December 28)

A research pass over other recomps and an audit of our Windows toolchain, then measured
(same save state; recompiled code, JIT mode off; 40 s averages, repeated):

| Change | Result | Kept |
|---|---|---|
| Baseline | 38.4 to 38.6 FPS | |
| `-mllvm -sink-common-insts=false` (compile and ThinLTO link) | 35.0, about 9% slower | no |
| Bit filter in front of the mod hook lookups (`ModManager::HandlesAddress`) | 38.4 to 38.6, no change | no |
| Game pinned to one logical CPU per physical core, High priority | 38.1 | no |
| High priority only | 38.8 | no |

The audit found that every chunk function reloads `ctx` from the stack before nearly
every guest register access: 65,000 to 70,000 stack reloads in a 2 MB slice of the DLL,
where the ARM64 build keeps `ctx` in a register. The cause is LLVM's SimplifyCFG sinking the
thousands of `ctx->pc = K; return` exits into shared blocks, which keeps their constants
alive across the function and leaves x86-64 short of registers. Turning that off removed
every reload (and 3.6 MB of code), but made the game slower: the reloads hit L1 and cost
little, while the duplicated exits grew the hot code. Note that clang does not pass
`-mllvm` options on to lld-link for Windows targets, so with ThinLTO they only take effect
through `-Wl,/mllvm:...`.

Also confirmed by the audit: the module is built as intended (clang 19, `-O3`,
`-march=x86-64-v3`, ThinLTO with lld-link, no `/GS`, Control Flow Guard or stack probes; byte
swaps compile to `movbe`), and the floating-point rounding mode is only touched by the
instructions that change it.

On macOS the same code was measured at 1.6 to 2.7 times real time, but headless in boot and
attract-mode scenes, not in this gameplay spot, so the two numbers are not a clean
comparison. Apple's chips also run this kind of generated code unusually well. The gap may
be part hardware and part a Windows-specific cost we have not found.

### Third round (December 28): direct calls

Same save state and method (recompiled code, JIT mode off, 40 s averages; runs alternated
with the baseline):

| Change | Result | Kept |
|---|---|---|
| Baseline | 37.5 to 38.2 FPS (28.5 to 29.3 over the first 20 s) | |
| PGO: `moderngekko-port pgo-run`, trained with 24 automated throws from the save state | 38.4 to 38.6, no change | no |
| **Direct calls between chunks** (`dolrecomp-direct-chunk-calls.patch`, `moderngekko-module-direct-chunk-calls.patch`) | **51.1 to 51.3 FPS** (42.4 to 43.2 over the first 20 s, peaks of 60.9), **about +34%** | yes |

Direct calls: DolRecomp already had the emitter side (`emit_set_chunk_table()`), but the
pipeline never gave it the chunk table, so every guest `bl` into another chunk returned
to the dispatcher. The patch passes the main executable's chunk starts to the emitter
when `DOLRECOMP_C_DIRECT_CALLS=1` (set by `tools/windows-env.ps1`). Each emitted call is
guarded by one byte per chunk, `dolrecomp_chunk_callable[]`, which the module exports and
the runtime keeps up to date: a chunk is callable only while its code is verified, it is
not in a REL, and it holds no mod hook, forced-fallback range or the idle-skip PC.
Anything else goes through the dispatcher as before, so the mod and self-modifying-code
checks keep working. Here 249 of 341 chunks are callable. Pull-back throws were verified
on the recompiled code with direct calls on (press, release, strength and grade 3 all
logged). macOS does not turn it on yet; it is untested there.

PGO did nothing measurable, unlike the +10 to 22% other ports report. `pgo-run` also
replaced CFLAGS (and so `-march`) with its own flags;
`runner-port-direct-calls-and-pgo-cflags.patch` fixes that, and adds
`DOLRECOMP_C_DIRECT_CALLS` to the module cache key.

The recompiled code still averages about 51 FPS in this spot, so JIT mode (60 FPS locked)
stays the Windows default.

## How JIT mode works

`STATICRECOMP_JIT=1` (x86-64 only) makes `StaticRecompCore` hand all guest code to the Jit64
core it already keeps as a fallback, with block linking and fastmem on. When Jit64 compiles
an instruction at an address a mod patches or hooks, it emits a call into the runtime. The
call copies guest state into the mod ABI's `CPUState`, runs `ModManager`, and copies the
state back. If a patch replaced the function, the block exits to the new PC. If a hook
queued a return hook, the return address's block is invalidated so that it is recompiled
with the check. The SpongeBob and Rocket Power ports ship the JIT core by default too; as far
as we found, theirs does not run mod hooks.

## Avenues to look at next

Roughly in order of expected value against effort.

1. **Extend direct calls to `bctrl`.** Done for `bl` (third round, +34%). The Rumble port
   extended them to `bctrl`, the virtual calls this C++ game makes everywhere; those still
   go through the dispatcher here, and so do returns through `blr`.
2. **Find out why PGO did nothing.** Check that the profile reached the link
   (`llvm-profdata show`) and that ThinLTO used it. Other ports report +10 to 22%. Note
   that `port run` activates its own non-PGO build, so run the PGO module with the
   runner's `--module`.
3. **Dispatch chaining (Mario Party 7, commit 2300dfdb).** Instead of returning to the
   runtime after every chunk, the module chains straight into the next verified chunk until
   a cycle budget runs out. It reported dispatch overhead going from 48 to 4000 cycles per
   dispatch. It only works with the runtime's cooperation: `cycle_budget` set before
   each dispatch, zeroed in every hook (MMIO, SPR, icbi, CoreTiming, interrupts, host calls),
   the chunk state array shared with the module, and stop PCs for idle skip. MP7's own
   Dolphin-hosted path never sets the budget, so it is untested there. Our module also
   refuses to chain when `host_call` is set, which mods require. Their code is in the
   research notes below.
4. **Build the runtime with Clang too.** ModernGekko itself is built with MSVC here, and on
   macOS with Clang. It is 29% of the game thread.
5. **Force-inline the floating-point and paired-single helpers.** `ppc_psq_load_inline`,
   `ppc_psq_store_inline` and `dolrecomp_f32_from_bits` are not inlined (cpu.h `#undef`s the
   force-inline macro just before them), and `ppc_fctiw` saves xmm6 and xmm7 on every call
   under the Windows ABI. Other ports measured these helpers at 5 to 13% of the game thread.
6. **`DOLRECOMP_UNSAFE_DIRECT_CALLS=1` and `DOLRECOMP_C_SPARSE_ENTRIES=1`.** DolRecomp
   options; the first measured +10.6% elsewhere but skips self-modifying-code checks.
7. **`GXRUNTIME_GAMECUBE_ONLY` / `GXRUNTIME_NO_MEM_WRITE_JOURNAL`** (MP7): drop the MEM2
   check and the write journal from every memory access. Boom Blox is a Wii game and uses
   MEM2, so only the journal half applies.
8. **DolRecomp's LLVM backend.** Another DolRecomp port measured +39 to 49% over the C backend on
   Windows. Ours crashes after boot (see `patches/README.md`), and its Win64 `frameaddress`
   wrapper corrupts xmm6-15; it needs those fixed and the native-region query answered
   while mods are loaded.
9. **Find the Windows-specific cost, if there is one.** Profile the same save state on macOS
   in gameplay (not headless) to see whether the gap is hardware or something specific to
   Windows: calling convention costs in the generated C, the Windows x64 ABI's callee-saved
   XMM registers, or Windows' handling of the module's large functions.

## Research notes

- The ModernGekko recomp guide's Windows numbers: Clang 46.8 FPS vs MSVC 27.8 on its test
  game, with `-O3 -march=x86-64-v3` and PGO as its tuning steps.
- Mario Party 7 recomp (Vyzroh/mp7-recomp): fast dispatch (2300dfdb), lazy timebase and
  inline dispatch (88173a6d), inline cache ops (the same idea as our patch).
- Medal of Honor: Frontline recomp: ModManager early-out when no mods are loaded (does not
  apply; we load one), gather-pipe and external-write fast paths.
- ModernGekko is archived; its authors moved their own project to a different runtime.
