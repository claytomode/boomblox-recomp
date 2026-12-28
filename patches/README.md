# patches

Fixes to upstream code that `tools/setup.sh` (`tools\setup.ps1` on Windows)
applies after fetching it.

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
- `moderngekko-mod-overlay.patch` (Dolphin side) and `runner-mod-overlay-api.patch`
  (ModernGekko side): a drawing layer for mods. Mods upload RGBA textures and
  register a callback that runs each frame on the video thread, drawing images
  and rounded rectangles through Dolphin's ImGui layer over the game image.
  Exposed as `ModernGekkoModHostApi::overlay` (host ABI version 2). Used by
  the pull-back throw meter. `runner-*.patch` files apply to
  `lib/ModernGekko` itself.
- `dolrecomp-inline-data-cache-ops.patch`: `dcbst`, `dcbf` and `dcbi` left the
  generated code and went back to the runtime once per 32-byte cache line, so
  the SDK's cache flush loops cost thousands of round trips a frame. They now
  call the cache hook inline and carry on, as the Mario Party 7 recomp does.
  About +5 to 9% on Windows.
- `moderngekko-module-short-object-paths.patch`: CMake mirrors each generated
  chunk's absolute path into its object path, which goes past Windows'
  260-character limit that `cl.exe` and the linker still enforce. Uses CMake
  4.2's short intermediate paths. No effect on macOS.
- `moderngekko-win32-cursor-and-fast-forward.patch`: the Windows window code
  never hid the system cursor (macOS does), held Space for fast-forward
  (Space is a game control here; moved to Tab), and reset the speed on focus
  loss during shutdown after the config system was gone, which crashed on
  every exit.
- `moderngekko-jit-mode-with-mods.patch`: on Windows the recompiled code runs
  at about half speed in gameplay (30 to 39 FPS on a Ryzen 7 5800X3D), while
  Dolphin's JIT holds 60. Setting `STATICRECOMP_JIT=1` (the Windows launchers
  do) runs all guest code on Jit64 with fastmem and block linking, and
  compiles a call into the JIT block at each address a mod patches or hooks,
  so mods work unchanged. A hook that queues a return hook invalidates the
  return address's block so it is recompiled with the check. x86-64 only;
  macOS keeps running the recompiled code.
- `dolrecomp-direct-chunk-calls.patch` and
  `moderngekko-module-direct-chunk-calls.patch`: with
  `DOLRECOMP_C_DIRECT_CALLS=1` (set on Windows by `tools/windows-env.ps1`), a
  guest `bl` into another chunk becomes a direct C call instead of a return to
  the dispatcher. Each call checks one byte per chunk that the module exports
  (`staticrecomp_chunk_callable`) and the runtime sets only while the chunk's
  code is verified and it holds no mod hook, REL code or idle-skip PC; anything
  else takes the dispatcher as before. About +34% for the recompiled code on
  Windows (38 to 51 FPS). Untested on macOS, which leaves it off.
- `runner-port-direct-calls-and-pgo-cflags.patch`: `moderngekko-port` adds
  `DOLRECOMP_C_DIRECT_CALLS` to the module cache key, and its PGO builds keep
  CFLAGS (such as `-march`) instead of replacing them.

Status of the LLVM patches: with both the LLVM module builds and links, but it crashes
shortly after boot (`Oversized range in GetPointerForRange`). The C backend
is the supported path. Benchmarks show the C build runs the CPU side at 1.6x
to 2.7x real time with rendering disabled, so frame rate is bound by
rendering, not the recompiled code.
