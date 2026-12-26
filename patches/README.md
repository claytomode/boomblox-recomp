# patches

Fixes to upstream code that `tools/setup.sh` applies after fetching it.

- `dolrecomp-llvm-macho-sections.patch`: DolRecomp's LLVM backend gives cold
  float fix-up helpers an ELF section name (`.text.unlikely.*`), which LLVM
  rejects when targeting Mach-O (macOS). Only set it on ELF targets.
  Applied to `lib/DolRecomp` and to ModernGekko's vendored copy.
- `moderngekko-native-region-query.patch`: DolRecomp's LLVM output calls
  `ppc_native_region_available`, which ModernGekko's runtime CPU helpers
  (`GXRuntime/src/core/cpu.c`) do not define, so LLVM modules fail to link.
  Adds it, mirroring DolRecomp's implementation. The two `CPUState` layouts
  were checked to match field for field. ModernGekko's host_call does not
  implement the query, so an unhandled query allows native entry.
- `moderngekko-mod-chunk-fallback.patch`: inside one recompiled 16 KB chunk,
  calls compile to direct jumps that never reach the runtime's host-call
  check, so a mod patch or hook on a function called from the same chunk
  never runs. The runtime already detected such chunks (it printed "mod
  fallback") but kept running them natively. Now it adds them to the forced
  fallback ranges, which check every instruction. Costs about 9% of uncapped
  speed in gameplay with the pull-back throw mod installed.
- `moderngekko-override-hidden-cursor.patch`: when the window is unfocused,
  Dolphin hides the pointer by reporting NaN, and since NaN never equals
  itself the input overrider cancelled automation overrides every frame. Treat
  NaN to NaN as unchanged, so automated tests can drive the pointer in a
  hidden window.

Status of the LLVM patches: with both the LLVM module builds and links, but it crashes
shortly after boot (`Oversized range in GetPointerForRange`). The C backend
is the supported path. Benchmarks show the C build runs the CPU side at 1.6x
to 2.7x real time with rendering disabled, so frame rate is bound by
rendering, not the recompiled code.
