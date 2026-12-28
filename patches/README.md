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
- `moderngekko-mod-overlay.patch` (Dolphin side) and `runner-mod-overlay-api.patch`
  (ModernGekko side): a drawing layer for mods. Mods upload RGBA textures and
  register a callback that runs each frame on the video thread, drawing images
  and rounded rectangles through Dolphin's ImGui layer over the game image.
  Exposed as `ModernGekkoModHostApi::overlay` (host ABI version 2). Used by
  the pull-back throw meter. `runner-*.patch` files apply to
  `lib/ModernGekko` itself.
- `moderngekko-mod-v3-guest-call.patch` (Dolphin side) and
  `runner-mod-v3-guest-call.patch` (ModernGekko side): mods can call guest functions.
  - **Host ABI 3** adds `ModernGekkoModHostApi::call_guest(user_data, state, address,
    flags)`.
  - **Core side:** the static-recomp core runs the callee on its own CPU state in a
    nested loop, until the callee returns to a sentinel link register. The
    loop runs native dispatches, host calls (so other mods' patches and hooks still
    apply) and single interpreter steps for code that is not native. lr and pc are
    restored afterwards.
  - **Calling the original:** `MODERNGEKKO_GUEST_CALL_ORIGINAL` skips host calls at
    the entry address, so a patch can call the function it replaces.
  - **Exceptions:** guest exceptions go to the game's own handlers inside the call,
    as in `Run()`, whether the code is native or interpreted.
  - **Interrupts:** the host delivers no interrupts during a call. Interpreted code that
    re-enables them (`mtmsr`) may still take one, and a thread switch there means the
    call never returns.
  - **Time limit:** a call that doesn't return is abandoned after about 1.4 s of guest
    time or 2 s of wall time, or at shutdown. A pause, savestate or another thread's
    CPU guard just waits.
  - **Timing:** cycles are charged to Dolphin's downcount as the call runs, so guest
    time advances during it.
  - **Refusal:** a call is refused when it comes from another thread or with another
    state pointer, or when nesting is deeper than 64.
  - **After an abandoned call:** the registers in `CPUState` are restored, synchronous
    exceptions raised inside the call are dropped, and so are return hooks queued
    inside it. Memory changes and other SPRs stay.
  - **Nesting:** each nesting level returns to its own sentinel (0xFFFFFFF0 -
    0x10 * depth), so return hooks queued at one level are taken only at that level.
  - **Speed:** code in chunks with a mod patch or hook runs one interpreter step at a
    time, so calling the original of a patched function is slow.
  - **Wiring:** `ModManager::SetGuestCaller` connects the loader to the core before
    mods load.
  - **Test:** `tools/test/guestcall_test.py`.

Status of the LLVM patches: with both the LLVM module builds and links, but it crashes
shortly after boot (`Oversized range in GetPointerForRange`). The C backend
is the supported path. Benchmarks show the C build runs the CPU side at 1.6x
to 2.7x real time with rendering disabled, so frame rate is bound by
rendering, not the recompiled code.
