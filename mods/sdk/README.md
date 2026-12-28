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

Add this folder to the include path (see `mods/pullback-throw/CMakeLists.txt`).
`tools/build-mods.sh` skips it, because it has no `CMakeLists.txt`.

Every address in the header is also in `symbols/RBKE69.txt` under the name in its
`sym:` comment. Run `python3 tools/re/check_sdk.py` after changing either file. Items
are tagged [V] (verified) or [I] (inferred), as in the docs. What the names mean is in
`docs/tools.md`, `docs/throw-mod-design.md` and `docs/framerate.md`.
