# Decomp feasibility spike

Can Boom Blox (RBKE69 rev 0) be decompiled to matching source, and if not, is a functional
decomp on top of the recomp more realistic? This page answers with evidence gathered in a
one-session spike: the compiler, a dtk split that relinks to the exact DOL, and 21 game
functions written as C++ and diffed with objdiff.

Tags, as in [framerate.md](framerate.md):

- **[V]** verified: built and compared, or read in the disassembly or the binary.
- **[I]** inferred: follows from the evidence, but not checked directly.

Addresses are for RBKE69 revision 0. Everything here is reproducible with
`tools/decomp/spike.py` (see [Setup](#setup)).

## Short answer

- **The compiler is found, closely enough to byte-match.** Game code was built with
  CodeWarrior for Wii (the `Wii/1.x` line, MWCC 4.2 build 140 or later behaviour) with
  `-O4,p -inline off` [V for the behaviour, I for the exact build], probably with
  `-fp_contract on` [I]. 20 of 21 test functions match exactly. The 21st matches once the
  rest of its translation unit is stood in for [V, scratch experiment; `match.py` reports
  it as "ctx"].
- **Per function, matching is cheap.** Half the game's functions are under 0x40 bytes,
  because inlining was off. Those match in minutes [V for the sample, I for the rate].
- **As a whole, matching is a multi-year job, even for the game's own code alone.** That
  is about 22,600 functions (about 6-8 person-years at 2,000 h a year) in a handful of giant bulk-build TUs, so a
  function that uses strings only matches once the TU's earlier data is reproduced. The
  Wii SDK, Havok and EA's libraries are out of scope, as in the plan: they can stay
  assembly [I].
- **Recommendation: functional, verified with the matching toolchain.** Decompile the
  systems mods need, one at a time, and install them through `RECOMP_PATCH`. Use objdiff
  with the identified compiler as the correctness check wherever matching is cheap, which
  is most small and medium functions. Do not aim for a full matching, relinkable build
  ([Recommendation](#recommendation)).

## 1. Compiler evidence

### What the binary says

| # | Evidence | Tag |
|---|---|---|
| 1 | All 18 SDK modules carry a version banner. 17 have the compiler stamp `0x4199_60831`, with build dates from Aug 8 to Dec 11 2007 (OS, GX, NAND and WPAD Dec 11; PAD Oct 3; NWC24 and NCD Sep 6; the rest Aug 8). The home button menu (HBM, Oct 23 2007) has `0x4199_60726`. | [V] strings |
| 2 | Build 60831 is the build of the community package's `GC/3.0a5.2` (MWCC 4.1 build 60831, PE date 2006-08-31). This is the compiler of Nintendo's prebuilt SDK libraries, not of the game. | [V] info.txt, PE header |
| 3 | The game's own build stamp is `Mar 24 2008 15:12:56` (EA's CLI console, "Build: RELEASE on %s at %s"). | [V] string; [I] that it dates the game build |
| 4 | Every `Wii/*` compiler in the package was built 2008-05-28 or later (Wii/1.0RC1 2008-05-28 … Wii/1.7 2011-09-05), and every `GC/3.x` in 2005-2006. The game predates all the Wii builds, so its exact compiler build has not been dumped. | [V] PE timestamps |
| 5 | **Float-to-int.** Every GC/3.x build compiles `(int)x` as `fctiwz; stwu r1`, and every Wii build as `stwu r1; fctiwz`. The game's three leaf float-to-int functions (0x80040958, 0x80100854, 0x8021690C) use the Wii order. No function anywhere in the DOL uses the GC order. Another project on the PAL version reported the same fingerprint (below). | [V] compiled and scanned |
| 6 | **Inlining off.** `GetTickMs` (0x8013D808) calls its neighbour `GetTickSeconds` with `bl`. EASTL's vector base constructor (0x8003B63C) calls an allocator constructor that is an empty function (0x80009F24, `blr`). Trivial getters are separate functions, so the game has thousands of them. | [V] disassembly |
| 7 | **Fused multiply-add.** Game code holds 161 `fmadds`, 63 `fnmsubs` and 16 `fmsubs`. | [V] scan |
| 8 | **No `stmw`.** Game code never uses `stmw` and saves registers through `_savegpr_`/`_restgpr_` (2,417 calls), so `-use_lmw_stmw` was off. The Sims 2: Castaway, by contrast, builds its game code with it on. | [V] scan, Castaway configure.py |
| 9 | Functions are 4-byte aligned (25% start on 16 bytes, the share chance gives). | [V] scan |
| 10 | **Bulk (unity) builds.** CodeWarrior gives each TU its own float literals [V, compiled]. The game block has only 11 copies of 0.0f in `.sdata2`, against 144 in Havok (0.7 MiB). Single `.sdata2` slots are shared across about 1 MiB of game code (0.0f at 0x805E5AD4 has 731 users in 0x800B2B40-0x801BB99C). The `.data` bases that strings are addressed from span the same ranges: 0x80056-0x800B0 (360 KiB), 0x800B2-0x801BD (1 MiB) and 0x801BF-0x8024B (560 KiB). So most game code sits in four or five huge TUs, which fits EA's BulkBuild. Castaway's DWARF shows EA code compiled inside the game's unity files in the same way. | [V] counts; [I] bulk-build reading |
| 11 | **Strings live in `.data`, addressed as TU base + offset.** `CreateBlock` loads 0x80579500 and adds 0x73A8…0x7494 for its six tags. Plain `-str reuse` gives this form; `-str pool` gives a different one (68% match). | [V] compiled |
| 12 | **vptr at offset 0.** CodeWarrior puts the vtable pointer after the data of the class that declares the first virtual, so the game's root classes (entity, tool) declare their virtuals before any data. | [V] compiled; [I] about the real hierarchy |

### Comparable titles

- **The Sims 2: Castaway** (EA, Wii; `HaydnTrigg/Castaway`) builds its game code with
  `GC/3.0a3`, `-O4,p -use_lmw_stmw on`. decomp.dev reports **0 of 21,240** game functions
  matched (SDK 56%), so that compiler choice is unproven [V, configure.py and
  decomp.dev JSON]. Its DWARF gives EASTL 1.03.00 and a `CW_RVL` toolchain path
  [reported by the research agent].
- **EA's NFS ProStreet and NFS Undercover** (Wii) decomps use GC/3.0a3 and GC/3.0a5 at
  `-O2`, with one unit matched [reported by the research agent].
- **krabuxion/Boom-Blox-Recomp** is a dtk decomp of the PAL version (RBKP69), created
  2026-11-28, about 1% matched, all of it SDK and runtime code. Like this spike, it relinks
  with the `GC/1.3.2` linker, and it reports the same float-to-int fingerprint for game
  code [V, its configure.py]. It is AI-assisted: treat its claims as leads.

### Conclusion

| Code | Compiler | Flags | Tag |
|---|---|---|---|
| Game (`PQRS::`, EASTL instantiations) | CodeWarrior for Wii, MWCC 4.2 build ≥140 behaviour. Use **`Wii/1.0RC1`** (the earliest Wii build). Wii/1.0a, 1.0, 1.1, 1.3, 1.5, 1.6 and 1.7 give the same result on all 21 functions; the patched MKW build (0x4201_127) misses `Update` | `-nodefaults -proc gekko -align powerpc -enum int -fp hardware -Cpp_exceptions off -RTTI off -O4,p -inline off -fp_contract on` (strings: default `-str reuse`) | [V] behaviour on 21 functions; [I] exact build. `-inline off` [V]: with `noauto`, `deferred` or `on`, the out-of-line EASTL constructors disappear. `-fp_contract on` [I]: RSqrt also matches with it off when written with `__fnmsubs`/`__fmadds`; the 161 `fmadds` in game code point to contraction, but do not prove it |
| Wii SDK | MWCC 4.1 build 60831 = `GC/3.0a5.2` (HBM 60726, not in the package) | as in Petari / ogws | [V] stamps |
| Link | `GC/1.3.2` mwldeppc relinks the split byte-identically. `GC/3.0a3`, `GC/3.0a5`, `Wii/1.0RC1`, `Wii/1.0` and `Wii/1.7` make `.ctors` 4 bytes short (0x180 vs 0x184), and `GC/2.7` fails to link | `-fp hardware -nodefaults -lcf` | [V] |

EA's libraries were not tested separately. Being inside the same bulk TUs, they probably
share the game's compiler [I]. Havok shows ordinary per-file TUs and `stmw` (127 uses), so
it was probably built separately with different flags [I].

## 2. Setup

The toolchain and anything derived from the DOL live in `build/decomp` (git-ignored).
The repo holds the driver, the dtk config, our symbol names and the hand-written test
C++.

```sh
python3 tools/decomp/spike.py fetch    # dtk 1.9.1, objdiff-cli 3.8.3, wibo 1.3.0, compilers_20251118.zip
python3 tools/decomp/spike.py setup    # symbols -> dtk, split with one unit per test function
python3 tools/decomp/spike.py verify   # relink with GC/1.3.2, compare with the DOL
python3 tools/decomp/spike.py match    # compile the tests with each compiler and flag set
python3 tools/decomp/spike.py show 8015A524 build/decomp/objs/spike_Wii_1.0RC1_O4p-inl_off-fpc_on.o
```

For real decomp work, `tools/decomp/match.py SYSTEM` compiles `decomp/src/SYSTEM/*.cpp`
with the identified flags. It diffs every function whose mangled name has an address in
`decomp/names/*.txt`, in a dtk work directory of its own per system.

- **Host.** wibo runs the 32-bit Windows compilers. On Apple silicon it needs Rosetta 2
  (`softwareupdate --install-rosetta`).
- **DOL header.** The DOL header's BSS field (0x805E3D00, size 0x4770) does not cover
  `.bss`, which the zero-fill table puts at 0x805E8480-0x806E4344. dtk refuses that. `fetch`
  writes a copy, `build/decomp/orig/main.dol`, with only the size word at 0xDC widened to
  0x100644 [V]. The disc DOL's SHA-1 is `0e5881d5…`; the patched copy's is `0331103a…`.
- **Symbols.** `tools/decomp/symbols2dtk.py` converts `symbols/RBKE69.txt` to dtk's
  format.
  - It drops our function sizes, which are heuristic [I] and overlap dtk's.
  - It applies `tools/decomp/config/spike_renames.txt`, which gives the test functions,
    their callees and the vtables CodeWarrior-mangled names so objdiff can pair them.
- **dtk analysis** finds 34,085 functions and writes 347 auto-split objects [V].
- **Section alignment.** The original packs every section at 32 bytes, except `.data` and
  `.sbss`, which start on 256-byte boundaries.
- **Two symbol fixes.**
  - 0x805E3160 is one 4-byte object. Without the fix, dtk splits it at a byte access.
  - String detection is off, and data symbols are extended over the gap before an
    8-aligned neighbour. Otherwise the 1.3.2 linker fills those gaps with 0x30.
- **Relink.** The split relinks with `GC/1.3.2`, and `dtk elf2dol` reproduces the patched
  DOL byte for byte [V]. Every code and data byte equals the disc DOL. The only
  difference is the header BSS size.
- **Matching.** `match` scores each function with `objdiff-cli`.
  - A differing row is accepted only if it is a literal load whose value in the DOL equals
    our literal's value. The DOL side must be in `.rodata` or `.sdata2`, or in `.data` when
    our side is a string literal, and `lbl_X+off` is read at X+off.
  - Two independent agents re-checked the matches word by word, with relocation fields
    masked and each relocation resolved in the DOL, `Update` included. Every match held [V].
  - Limits [V, re-check]: literals are compared by value, not address, so any constant
    slot with the same bytes passes, and a string passes against any equal `.data` bytes.
    This is a function-level check, not a link-level one.
  - **TU context.** `tools/decomp/match.py` reports a separate verdict, "ctx", when the
    only differences are the `.data` symbol that strings or a jump table are addressed
    from, plus `addi` offsets that all shift by the same amount. CreateBlock gets it.
  - A ctx verdict must also pass `spike.ctx_problems` [V]. It was added after the
    round-1 audit, then rewritten and tightened after re-checks found ways past it (five
    review rounds in all).
    - It runs a dataflow over the function's control-flow graph to a fixpoint: forward
      and backward branches, and jump-table edges. Not converging is a failure.
    - For each register it keeps the set of `.data` addresses it may hold, on our side
      from relocations and on the DOL side from the same instruction slots. Any other
      write, a call (r0, r3-r12), or a path without a value makes the register unknown.
    - Every `.data` address the function builds is compared, unless it is only ever used
      as a base for further `addi`.
      - Inside a data object, the whole object is compared byte for byte. A relocated
        word must point at the same place: a jump-table entry at the same code, and a
        pointer into our own `.data` (a string table) at the same string. Other pointers
        (vtables, named externals) are masked.
      - Otherwise it is a string, compared up to and including its NUL.
    - An `addi` whose immediate differs must start from a register that is certainly an
      address in our own initialised data (TU `.data` or `.rodata`). From a named
      external or a `.bss` base, the immediates must be equal, so a wrong field offset is
      caught.
    - An unknown or unmapped DOL address, an address outside our `.data` or a missing
      NUL is a failure.
    - Not checked:
      - `.data` pointers that point outside the function (vtables);
      - `.data` loaded directly with `lwz @l`, which is still compared by label;
      - addresses spilled to memory and reloaded;
      - a base whose only other uses are as a load base or as a call argument other than
        r3 (not seen in MWCC output: it emits an explicit `addi` from the base);
      - the contents of `.bss` and of named externals.
    - Planted bugs it rejects [V], 7 on real sources:
      - the two invented allocator tags from round 1, and one-character string changes
        (one of them a non-printable byte);
      - a wrong string inside a loop;
      - two swapped `CreateBlock` cases;
      - `+= 2` for `++`;
      - a struct field moved by 4.

      The reviewers' synthetic and compiled reproducers are rejected too:
      - strings chosen in an if/else;
      - a base also used directly;
      - a static int table and a struct with a pointer;
      - long backward-branch chains;
      - more than 8 merged values;
      - tables reached through base-4;
      - a wrong field offset from a named global or a `.bss` base (real MWCC output);
      - a string table pointing at a wrong string.

      Every real ctx verdict still holds.
  - This is needed because the game's literals sit in shared pools that objdiff cannot
    pair by name.

## 3. Match table

21 functions from the throw tool, blocks, timing, a float leaf, a maths helper and two
EASTL templates. Each was compiled with 12 compilers (GC/3.0a3, 3.0a5, 3.0a5.2; Wii/1.0RC1,
1.0a, 0x4201_127, 1.0, 1.1, 1.3, 1.5, 1.6, 1.7) and 8 flag sets.

- "Wii" below means every unpatched Wii build; they never differed.
- "GC" means the three GC/3.0 builds, which never differed from each other either.
- Times are my rough estimates of the time spent on the C++ for each function, excluding
  tooling setup [I].

| Address | Function (our name) | Size | Kind | Wii, final flags | GC, same flags | Tries / time | What blocked it |
|---|---|---|---|---|---|---|---|
| 0x800F9A18 | `ThrowProjectileTool::GetGrade` | 0x8 | getter | **match** | match | 1 / 1 min | — |
| 0x80014738 | `Ref::Get` | 0x8 | getter | **match** | match | 1 / 1 min | — |
| 0x800B9B50 | `GetRefreshHz` | 0x8 | float global (r13) | **match** | match | 1 / 1 min | — |
| 0x8013D7E0 | `GetTickSeconds` | 0x28 | float, call | **match** | match | 1 / 2 min | — |
| 0x8013D808 | `GetTickMs` | 0x28 | float, call | **match** | match | 1 / 2 min | — |
| 0x80040958 | float-to-int leaf | 0x18 | float | **match** | 67% | 1 / 1 min | GC: `fctiwz`/`stwu` order |
| 0x80158ACC | `ThrowProcessor::IsValidThrow` | 0x48 | float compare | **match** | match | 1 / 5 min | — |
| 0x801595D0 | `ThrowStrengthTracker::Reset` | 0x4C | floats, call | **match** | match | 1 / 3 min | — |
| 0x8015A420 | `ThrowProjectileTool::Reset` | 0x3C | base-class call | **match** | match | 1 / 3 min | — |
| 0x80158854 | `~ThrowProcessor` | 0x5C | deleting destructor | **match** | match | 1 / 3 min | — |
| 0x80158788 | `ThrowProcessor::ThrowProcessor` | 0x60 | constructor, members, floats | **match** | 91% | 1 / 5 min | GC: scheduling |
| 0x80156388 | `ProjectileTool::ProjectileTool` | 0x74 | constructor, vtable, memset | **match** | 92% | 2 / 5 min | vptr placement (fixed); GC: scheduling |
| 0x801629DC | `MobileBlock::MobileBlock` | 0x64 | constructor, floats, vtable | **match** | match | 2 / 5 min | vptr placement (fixed) |
| 0x80162230 | `FloatBlock::FloatBlock` | 0x44 | constructor | **match** | 98% | 2 / 2 min | GC: scheduling |
| 0x80162830 | `GoalBlock::GoalBlock` | 0x44 | constructor | **match** | 76% | 2 / 2 min | GC: scheduling |
| 0x8015969C | `ThrowProjectileTool::OnActivateHeld` | 0xCC | 10 calls, branch, floats | **match** | match | 1 / 10 min | — |
| 0x800D0F04 | reciprocal square root (`__frsqrte` + Newton step) | 0x24 | fused float maths | **match** | match | ~12 / 10 min | needs `-fp_contract on` as written (or the `__fmadds` intrinsics); operand order fixed with a temporary |
| 0x8003B63C | EASTL `VectorBase<T,A>::VectorBase()` | 0x4C | template | **match** | match | 1 / 5 min | none, once inlining is off (with inlining on, the function disappears) |
| 0x8004C290 | EASTL `ListBase<T,A>::ListBase()` | 0x44 | template | **match** | match | 1 / 3 min | as above |
| 0x8015EA70 | `Block::CreateBlock` | 0x108 | switch (jump table), `new` with tag, 6 classes | **match in context**: 99% alone | 99% | 4 / 15 min | String offsets 0x73A8+ are offsets into the bulk TU's `.data`. With 0x73A8 bytes of stand-in data before them, every offset and all 12 jump-table entries equal the target's [V, scratch experiment]. `match.py`: "ctx". objdiff still flags the base symbol name. Class sizes needed fitting |
| 0x8015A524 | `ThrowStrengthTracker::Update` | 0xF0 | floats, nested max/clamp | **match** | 70% | ~30 / 20 min stuck at 91%, then matched by the audit in ~5 min | Source shape: `m_4` has to be cached in a local (`float peak = m_4;`) before the clamp. Not a compiler problem |

Totals with the final flags:

| Compiler builds | Exact objdiff match | Plus match in TU context |
|---|---|---|
| Wii | **20/21** | **21/21** |
| GC | 14/21 | not tried (CreateBlock 99% alone) |

Other flag sets with a Wii compiler, exact matches out of 21 (from `spike.py match`):

| Flags (all `-O4,p` unless shown) | Exact matches |
|---|---|
| `-inline off -fp_contract on` (final) | 20 |
| `-inline off`, default `-fp_contract` | 19 (RSqrt as written has no fused ops) |
| `-inline off -fp_contract off` | 19 |
| `-inline off -str reuse,pool,readonly` | 19 (CreateBlock 68%) |
| `-inline noauto -fp_contract on` | 18 (both EASTL constructors inlined away) |
| `-inline on -fp_contract on` | 14 |
| `-inline auto` | 13 |
| `-O2 -inline on` | 5 |

The test TU defines callees beside their callers, so `auto` and `on` also inline those
callees; the EASTL constructors are the evidence that does not depend on that [V, audit].

Caveats [I]:

- The sample leans to small functions, near the throw code, and I chose them.
- Class layouts were invented to fit: names, types and padding are ours.
- One layout question is open. GoalBlock and FloatBlock write +0x118 as a byte and as a
  word, yet are no bigger than MobileBlock (0x120). The spike models +0x118 as a union.

## 4. Estimates

### What there is

Function counts come from binmap's boundaries [I]:

| Part | Functions | Code | Median | Prior public work |
|---|---|---|---|---|
| Game + EASTL | 22,583 | 2,334 KiB | 0x44 | none (Castaway's EASTL 1.03 types are a layout reference only) |
| EA libraries (Lion, ShaderCore, CCT, tbsound, RCMP, SAS, framework) | 5,262 | 1,453 KiB | 0x74 | none |
| Wii SDK + HBM | 3,000 | 806 KiB | 0xA8 | Petari (SMG) 100% matched, with the same Aug 8 and Dec 11 2007 module dates; ogws (Wii Sports) HBM 100%. Not public: the Oct 2007 HBM, the Sep 2007 NWC24 and the Oct 2007 PAD builds |
| Metrowerks runtime, MSL, TRK | 583 | 139 KiB | 0x70 | Petari, ogws, mkw |
| Havok 4.x | 2,137 | 696 KiB | 0x6C | none found |

Game functions by size: 10,689 under 0x40 bytes; 10,073 from 0x40 to 0x100; 1,697 from
0x100 to 0x400; 124 larger [V for the counts].

### Matching

The per-function rates below extrapolate the spike [I]:

- about 5 min under 0x40 bytes;
- about 20 min up to 0x100 (OnActivateHeld 10 min; Update about 25 min in total);
- about 1.5 h up to 0x400;
- 4-8 h above that.

Real work also has to recover the actual class layouts and shared headers, which the
spike faked. Count that as a factor of 1.5-2.

| Part | Estimate |
|---|---|
| Game block, functions only | about 7,500 h with the rates above; 11,000-15,000 h with the layout factor |
| Bulk-TU reconstruction | Strings, the jump tables and per-TU data must come out in the original order across 360 KiB-1 MiB TUs before string-using functions (about 940 game functions have direct strings) can link-match. Unestimated; likely months |
| **Game code, total** | **roughly 11,000-15,000 h plus the bulk-TU work: about 6-8 person-years at 2,000 h a year** |

The independent audit, from its own size buckets and per-bucket times, reached about
9,300 h, or 3-6 person-years for the game block once EASTL instantiations come cheap
after their templates are written [I]. That agrees.

**Scope: Boom Blox's own code only.** The plan never decompiles the Wii SDK, Havok or
EA's libraries, and a matching project does not need to either. dtk keeps code that is
not decompiled as assembly, and the build still relinks byte for byte (section 2). The
game block includes the EASTL templates the game instantiates; two of two matched. For
scale only, matching the libraries too would add very roughly 8,000-13,000 h (EA
libraries and Havok have no public decomp; the SDK and runtime mostly port from Petari
and ogws) [I].

### With AI agents [I, not measured]

Matching suits agents because objdiff is an objective check. An agent can loop write →
compile → diff without a human judging each try, and a wrong but plausible function cannot
pass. In this spike most functions matched on the first or second try. The hand estimate
above could shrink to very roughly 1-2 person-years of human time plus a lot of agent time:

- agents doing most of the 10,700 functions under 0x40 bytes and many of the 10,100 up to
  0x100;
- people on the class layouts and shared headers, the bulk-TU order, and the large
  functions.

There is no evidence yet of agents matching EA game code at scale. The AI-assisted PAL
project reached about 1%, all SDK and runtime code ported from ogws, and Castaway has no
game functions matched. Next step 2 below would turn this into a measured rate.

### Functional, on top of the recomp

- **The mechanism exists [V].** `RECOMP_PATCH` replaces a guest function with host C
  taking `CPUState`. pullback-throw already reimplements `IsValidThrow` (0x80158ACC) and
  the tracker's percentage getter this way.
- **Cost.** A function needs understanding and a test, not register fiddling. The extra
  time for the last 10% of a match disappears (Update, RSqrt), so cost is about 0.5-0.7×
  matching [I].
- **The real saving is scope.** Only what mods need gets decompiled. The throw system,
  done in steps 3-4 of the plan, is a few hundred functions [I].

| Scope | Estimate [I] |
|---|---|
| One system (throwing, blocks, saves) | 1-3 weeks part-time each, as in [decomp-plan.md](decomp-plan.md) |
| All game code | about 5,500-10,500 h (0.5-0.7 × the matching estimate); possible, but only worth it if it becomes a goal in itself |

Gaps to close first:

- **Guest calls from host C: closed.** The mod ABI had no "call guest function at
  address" [V]. Host ABI 3 adds `call_guest`
  (`patches/runner-mod-v3-guest-call.patch`, `patches/moderngekko-mod-v3-guest-call.patch`).
  - It runs the callee to completion on the mod's own CPU state, in a nested dispatch
    loop.
  - The SDK wraps it as `bb_call*` and `bb_call_original`.
  - `tools/test/guestcall_test.py` passes all 8 checks on a headless boot [V]: leaf and
    nested calls, a call through a mod patch, calling the original, and arguments.
- **Two languages.** Decomp C++ (native pointers, big-endian structs) is not mod C (guest
  addresses, accessors). Two ways to use one source for both [I]:
  - compile the decomp C++ with the identified CodeWarrior to PPC and recompile those
    objects with DolRecomp as patches, the way Zelda 64 Recompiled builds its mods;
  - write host C against generated accessors from `boomblox.h`.

## 5. Round 1: four mod-relevant systems, by agents

After the spike, four agents decompiled the systems mods touch first, in parallel, one
system each, about 35 minutes of wall time. The code is in `decomp/`, and the notes for
mod authors are in `decomp/notes/`. A fresh agent audited the results, and I re-ran every
count below after the audit's fixes [V, `tools/decomp/match.py`].

| System | Exact | TU context | Unmatched | Agent time |
|---|---|---|---|---|
| tools (throw pipeline, tool classes, `CreateTool`) | 136/148 | 4 | 8 | ~34 min |
| blocks (Block classes, `CreateBlock`, archetypes) | 84/90 | 5 | 1 | ~24 min |
| levels (`.lvl` loading, Core::IO reader, layout grid) | 250/274 | 18 | 6 | ~35 min |
| gameloop (frame driver, scheduler, physics step) | 52/59 | 1 | 6 | ~33 min |
| **Total** | **522/571 (91%)** | **28** | **21** | ~4 functions/min per agent |

- **Audit.** The audit did its own byte check, with relocations resolved by hand. 549 of
  the 550 M/ctx functions held. It also verified 286 header field offsets by compiling
  asserts, and checked about 20 offsets and behaviours that mods use against the
  disassembly [V, audit].
- **What it found:**
  - two ctx functions with invented allocator strings (now fixed, and caught by the new
    check in section 2);
  - a misnamed class (`Ball` is the binary's `Projectile`; `ShotLauncher` is
    `ProjectileOwner`, from the binary's own tags);
  - wrong note lines: a key address, `GetSubtype`'s offset, the throw-speed formula, and
    [V] tags on fields read only from the unmatched `Scheduler_Update` (now marked as
    disassembly only).
- **Overrides:**
  - The EA framework TUs (scheduler, frame driver) need `-inline auto` and
    `-inline auto,level=1` [V]. That is a different flag set from the game code, but the
    same compiler.
  - `SwingState::Step` matches only with `GC/3.0a5.2` [V]. It is one of the 264 game
    functions with 16-byte-aligned frames whose `li r0,-8; psq_lx` epilogue only the
    GC/3.0a compilers emit. This is the real (undumped) compiler showing through. A
    function that needs that epilogue plus a Wii-only pattern cannot match with any
    compiler we have [I].
- **Known issues, for the next round [V]:**
  - Shared types are defined more than once: `RefCounted`, `Ref`, `RefPtr`, `Vector4`,
    `Allocator` and the EASTL vector appear in two or three system headers. They are kept
    apart with include guards, and `tools.h` cannot be included with the others yet.
  - `PQRS::BlockData` is described differently in `blocks.h` and `levels.h`.
  - Both should move into one shared header.
- **Rate.** At this pace, Tier 1 for mods (500-1,000 functions of layouts, names and hook
  points) is days of agent time. Review and auditing dominate [I]. These four systems were
  the easiest targets.

## Recommendation

**Functional, verified by matching where it is cheap. Not a full matching decomp.**

1. **Matching is possible per function**, and that is worth using.
   - The compiler and flags reproduce all 21 game functions, one of them only in TU
     context, including EASTL templates [V].
   - For roughly half the game, the smallest functions, a match costs about as much as
     reading the function.
   - A match is the strongest proof that a decompiled function is right: stronger than
     anything [V] has meant in this repo so far.
2. **A full matching, relinkable decomp is not worth it** for this project [I].
   - For the game's own code alone it is about 6-8 person-years; the libraries can stay
     assembly.
   - It is gated on reconstructing four or five giant bulk TUs.
   - It would add little for mods over what the recomp already runs.
3. **So:** keep the targeted plan. For each function a system needs, write the C++, check
   it with `spike.py`-style objdiff against the identified compiler (match or near-match),
   then port it to a `RECOMP_PATCH` replacement and test it in the game.

### Main risks

- **The exact compiler build was never dumped** [V, evidence 4]. Any pattern that changed
  between the real build and Wii/1.0RC1 cannot match.
  - Every Wii build from 1.0RC1 to 1.7 behaves the same on the sample, which suggests such
    changes are rare.
  - Wider sampling is the only way to find them [I].
- **Bulk TUs** [V]. Strings and data are TU-relative, and the TUs are huge, so link-level
  matching needs whole-TU order. Function-level matching (objdiff) is unaffected apart
  from data offsets.
- **Sample bias** [I]. 21 hand-picked, mostly small functions, all chosen by me. Large
  functions, loops, switch-heavy code and EASTL algorithms (`rbtree`, `hashtable`) are
  untested.
- **Layouts** [I]. Class layouts were faked to fit. Real headers bring their own puzzles,
  like +0x118 above.
- **Leaked or AI-written sources** [I]. The research found no trustworthy Boom Blox,
  Havok 4.x or EA-internal source. EASTL is open source (BSD; the 1.11.03 snapshot is the
  closest), and the game has the earlier 1.0x. One repo pointing at a Mediafire
  "bmblox.zip" was not fetched and should not be.

## Next steps

1. **Use the guest-call API: done.**
   - Host ABI 3 is in place.
   - `ThrowProjectileTool::OnActivateHeld` is ported from the matched C++ to a
     `RECOMP_PATCH` that makes its 10 calls through `bb_call` (`tools/test/heldport_mod/`).
   - With it installed, all 8 throw tests pass, and the port ran with no failed guest
     call (`tools/test/heldport_test.sh`) [V].
   - Limit: the pull-back mod replaces `GetPercent`, so the grades in those tests do not
     depend on the tracker values the port feeds. The tests show the throw pipeline
     runs through the port, not that every tracker value is bit-identical [I].
2. **Widen the sample before trusting the rates.** Try 20 functions at random from the
   game block, weighted by size, including loops, switches and EASTL algorithms, to
   measure the match rate and time without my selection bias.
3. **Name the remaining runtime and SDK functions** by porting Petari's and ogws's symbol
   maps (same SDK dates) into `symbols/RBKE69.txt`; free names, no decomp needed.
4. If matching continues, **run a permuter** (decomp-permuter supports MWCC) on near
   misses before hand-tuning. `Update`'s last 9% was a source-shape problem of exactly
   that kind.

## Tools used

| Tool | Version | Where | Why |
|---|---|---|---|
| Rosetta 2 | Apple, installed for this spike | system | runs wibo (x86_64) on Apple silicon |
| decomp-toolkit (dtk) | 1.9.1 | `build/decomp/tools` | split, analysis, elf2dol, disassembly |
| objdiff-cli | 3.8.3 | `build/decomp/tools` | per-function diff |
| wibo | 1.3.0 | `build/decomp/tools` | runs the Windows compilers |
| Community compiler package | `compilers_20251118.zip` (files.decomp.dev) | `build/decomp/compilers` | CodeWarrior GC/Wii compilers and linkers; proprietary, never committed |
| capstone (existing venv) | — | `build/venv` | `tools/re/dol.py` |

No game files or toolchain binaries are in the repo. `tools/decomp/config` holds addresses,
names and section alignment; `tools/decomp/src` holds hand-written C++.
