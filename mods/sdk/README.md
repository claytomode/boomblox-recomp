# Boom Blox mod SDK

`boomblox.h` gives mods named addresses, field offsets, typed guest pointers and
accessors for Boom Blox (USA, `RBKE69`, revision 0), instead of raw numbers.

```c
#include "boomblox.h"

static void on_held(CPUState* state)
{
    BBThrowTool tool = BB_ARG(BBThrowTool, state, 0);
    if (bb_tool_buttons(state, bb_throw_tool_base(tool)) & BB_WPAD_BUTTON_B)
        ...;
}

static const ModernGekkoModHook hooks[] = {
    RECOMP_HOOK(BB_FN_THROWTOOL_ON_HELD, on_held),
};
```

Mods can also call the game's own functions (host ABI 3). Call `bb_init(api)` in
`on_load`, then:

```c
uint32_t immobile = bb_call2(state, BB_FN_ARCHETYPE_HAS_FLAG, arch.addr, BB_BLOCK_FLAG_IMMOBILE);
bb_call(state, BB_FN_GET_TICK_MS);           /* float result: */
float ms = bb_result_f32(state);
bb_call_original(state, BB_FN_GET_TICK_SECONDS);  /* inside its own patch */
```

A call works like a `bl` from the current function. Arguments go in r3-r10 (and
f1-f8 with `bb_set_farg`), and the result comes back in r3 (or f1). Volatile
registers may change, so read your own arguments first. The helpers keep their state per source file, so call `bb_init` in each file that
calls game code. `bb_call_failed` stays set after a failed call until you clear it.
Exceptions in the callee go to the game's own handlers. Don't call functions that
wait for threads, DVD, the VI retrace or the GPU, or that enable interrupts: none are
delivered during a call, and a call that doesn't return is abandoned after about 2 s. `tools/test/guestcall_mod/` is
a worked example, and `tools/test/guestcall_test.py` runs it.

Add this folder to the include path (see `mods/pullback-throw/CMakeLists.txt`).
`tools/build-mods.sh` skips it, because it has no `CMakeLists.txt`.

Every address in the header is also in `symbols/RBKE69.txt` under the name in its
`sym:` comment. Run `python3 tools/re/check_sdk.py` after changing either file. Items
are tagged [V] (verified) or [I] (inferred), as in the docs. What the names mean is in
`docs/tools.md`, `docs/throw-mod-design.md` and `docs/framerate.md`.
