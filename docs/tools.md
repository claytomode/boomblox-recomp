# Tools: classes, factory and the throw tool's layout

Step 3 of [the decomp plan](decomp-plan.md). It covers the game's tool classes (ball,
bombs, hose, laser, build, hammer, color wheel, constraint), how a level's tool
definitions become objects, and the layout of `ThrowProjectileTool`, the class behind
balls and bombs. The swing-to-strength math and the strength tracker are in
[throw-mod-design.md](throw-mod-design.md). Addresses are for RBKE69 revision 0.
**[V]** and **[I]** are used as in [binary-map.md](binary-map.md).

Everything here is in [`symbols/RBKE69.txt`](../symbols/RBKE69.txt). The part a mod needs
is also in the SDK header [`mods/sdk/boomblox.h`](../mods/sdk/boomblox.h).

## Where tools come from [V]

Each tool definition in the game data is a `PQRS::Data::ToolData` (0x144 bytes):

- `+0x08`: the tool's name, such as `Normal` (the ball), `Bomb` or `Laser`.
- `+0x1C`: the name of the class to build.
- `+0x13C`: the `ThrowParams` for throw tools.

`ToolData::CreateTool` (0x80126878; the name is ours) compares the class name with nine
strings (`StringEquals`, 0x8009A614), then allocates and constructs that class:

| Class name in the data | Size | Constructor | vtable | Base |
|---|---|---|---|---|
| `ThrowProjectileTool` | 0x340 | 0x80158E2C | 0x80583890 | ProjectileTool |
| `ThrowProjectileLobTool` | 0x340 | 0x80158E2C | 0x80583890 | (same class) |
| `HoseTool` | 0x2C0 | 0x80156234 | 0x805830E8 | ProjectileTool |
| `ProjectileTool` | 0x2C0 | 0x80156388 | 0x80583DE8 | Tool |
| `ConstraintTool` | 0x330 | 0x80151884 | 0x80583958 | Tool |
| `BeamTool` | 0x3C0 | 0x8014D818 | 0x80583F70 | Tool |
| `BuildTool` | 0x3B0 | 0x8014EB24 | 0x80583314 | Tool |
| `HammerTool` | 0x330 | 0x80154E78 | 0x805831A4 | ProjectileTool |
| `ColorWheelTool` | 0x280 | 0x80151504 | 0x80583260 | Tool |

- The `Tool` base constructor is 0x8015AAAC, and its vtable is 0x80584E68 (43 slots).
- After construction, `CreateTool` calls vtable slot +0x2C, an `Init`. For the projectile
  classes that is 0x8015647C (`ProjectileTool::Init`; the name is ours). `HammerTool`
  (0x80155320) overrides it and calls 0x8015647C first. `BeamTool` (0x8014DB08),
  `BuildTool` (0x8014ED20) and `ConstraintTool` (0x801519DC) have their own. `Tool`'s
  (0x80126C2C), which `ColorWheelTool` keeps, is empty.
- `ThrowProjectileLobTool` builds a plain `ThrowProjectileTool`. Its only extra step is a
  call to 0x8015A6D8, which is an empty function. Whatever makes a lob differ must come
  from its data (`ThrowParams` and the tool definition), not from code [V for the
  factory; I for the explanation].
- Ball, bomb, heavy bomb and super bomb are all `ThrowProjectileTool` with different
  `ToolData`. Laser, laser hose and ghost gun are all `BeamTool`. The tools/gamestate
  checks saw both in levels [V].

The first slots of `Tool` (+0x0C to +0x28: 0x8002D894, 0x8002D8CC, …) are shared with the
cameras, `Player` and `EditorAgent`. That makes them an input-listener interface the tool
inherits [I]. The editor's own tools (`AddTool`, `MoveTool`, …) share those slots, but
they are a separate hierarchy.

## ThrowProjectileTool vtable (0x80583890, 45 slots)

Compared slot by slot with `ProjectileTool`'s vtable (0x80583DE8). The table lists the
overridden slots and the ones with a known role:

| Offset | Slot | Function | Role |
|---|---|---|---|
| +0x08 | 0 | 0x80158FFC (override) | destructor: frees the processor, then `~ProjectileTool` 0x801563FC, then `operator delete` 0x802E86D8 when r4 > 0 [V] |
| +0x0C..+0x28 | 1-8 | 0x8002D894.. | input-listener interface, shared [I] |
| +0x2C | 9 | 0x8015647C | `Init`, called after construction [I] |
| +0x34, +0x38 | 11, 12 | 0x801592C4, 0x8015931C (overrides) | |
| +0x3C | 13 | 0x8015A100 (override) | `Render`; uses the effect index at +0x308 [V] |
| +0x40 | 14 | 0x8015B9C8 | `Cancel`: calls Released with r4 = 1 [V] |
| +0x44 | 15 | 0x8015A420 (override) | `Reset` (our name): base slot, then resets +0x310 and sets the effect index to 4 [V for the code] |
| +0x4C | 17 | 0x80159370 (override) | `OnActivatePressed` [V] |
| +0x50 | 18 | 0x8015969C (override) | Held, once per frame [V] |
| +0x54 | 19 | 0x80159920 (override) | Released, r4 = cancel [V] |
| +0x78 | 28 | 0x8015A6DC (override) | returns 4 when flags bit 0 is set, otherwise the base answer [V for the code] |
| +0x88, +0x8C | 32, 33 | 0x8015A960, 0x8015A944 (overrides) | 33 returns 1 when flags bit 0 is set [V for the code] |
| +0x94 | 35 | 0x8019E0E8 (override) | |
| +0xA4..+0xB0 | 39-42 | 0x8015A744, 0x8015A740, 0x8015A6F8, 0x8015962C (overrides) | 41 returns 0 when flags bit 0 is set [V for the code] |

## ThrowProjectileTool layout (0x340 bytes)

The offsets were collected from the `this`-relative loads and stores in the three
classes' constructors and vtable functions, then read in the disassembly. A size marked
≤ is the gap to the next known field.

| Offset | Size | Class | Field |
|---|---|---|---|
| +0x000 | 4 | Tool | vtable [V] |
| +0x004 | 4 | Tool | read by several `Tool` slots [I] |
| +0x010, +0x040, +0x1D0, +0x270 | | Tool | also set up by `Tool::Tool`: a vector at +0x010, a constructor argument at +0x040, a sub-object at +0x1D0, a word from the ToolData at +0x270 [V for the writes; roles unknown]. +0x020 and +0x050 are only passed to an empty constructor |
| +0x030, +0x050, +0x070 | | Tool | embedded sub-objects whose addresses are passed to helpers [I] |
| +0x044 | 4 | Tool | controller: `+0x44 → +0x8 → +0xC` is the controller state, with held Wii Remote buttons as a u16 at `+0x54` (B = 0x0400, A = 0x0800) [V live: the +0x8 step is 0x8002D394; the +0x54 read is not found in the code, but the mod reads B there and the B-cancel test passes] |
| +0x060 | 4 | Tool | `ToolData*` [V] |
| +0x250 | 0x10 | Tool | vector set up by `Tool::Tool`; the throw tool writes it on press, probably the locked target position [I] |
| +0x260 | | Tool | embedded sub-object [I] |
| +0x274, +0x275, +0x27C, +0x27D | 1 each | Tool | flags read by most slots; +0x27D is written by slot 11 [I] |
| +0x278 | 4 | Tool | read on press [I] |
| +0x280, +0x290 | | ProjectileTool | sub-objects set up by its constructor [I] |
| +0x2A4 | 1 | ProjectileTool | state byte written on press, held and release [I] |
| +0x2A8..+0x2B0 | 4 each | ProjectileTool | set by the constructor and `Init`; +0x2A8 is read by most ProjectileTool slots [I] |
| +0x2B4 | 4 | ProjectileTool | float, set by the constructor [I] |
| +0x2B8 | ≤0x40 | Throw | strength tracker (built by 0x80158F7C) (ratio, peak, clamped, divisor; see throw-mod-design.md) [V] |
| +0x2F8 | 1 | Throw | target locked [V] |
| +0x2FC | 4 | Throw | grade of the last throw: -1 after construction, then 0 light to 3 perfect [V] |
| +0x300 | 4 | Throw | flags, 0 after construction; bit 0 changes slots 28, 33 and 41 [V for the code] |
| +0x304 | 4 | Throw | `ThrowProcessor*`, 0x100 bytes, built by 0x80158788 with tag `PQRS::Game::ProjectileTool::ThrowProcessor` [V] |
| +0x308 | 4 | Throw | effect index for Render, 4 after construction and reset [V] |
| +0x30C | 4 | Throw | 0 after construction [V] |
| +0x310 | ≤0x20 | Throw | sub-object (built by 0x800F5318, reset by slot 15) [V for the calls] |
| +0x330 | 0x10 | Throw | vector (0x80008E98 is an empty constructor), copied from `Tool`+0x50 on press [V] |

The gaps (0x080-0x250 in `Tool`) are not read by the throw tool's code. They belong to
`Tool`'s other users and are left for later.

## The SDK header

[`mods/sdk/boomblox.h`](../mods/sdk/boomblox.h) is the first version of the SDK the plan
calls for. It has:

- named function, global and vtable addresses (`BB_FN_*`, `BB_G_*`, `BB_VT_*`);
- field offsets (`BB_TOOL_*`, `BB_THROWTOOL_*`, `BB_TRACKER_*`, `BB_TOOLDATA_*`,
  `BB_PARAMS_*`);
- typed guest pointers (`BBTool`, `BBThrowTool`, `BBTracker`, `BBProcessor`,
  `BBToolData`, `BBThrowParams`), so passing a pointer of the wrong class does not
  compile;
- accessors that read through `moderngekko_mod_read`: `bb_tool_buttons`,
  `bb_throw_tool_grade`, `bb_tracker_percent`, `bb_processor_is_valid`,
  `bb_tooldata_name`, …

Each address carries a `sym:` comment and a tag. `python3 tools/re/check_sdk.py` checks
every address against the symbols file (name, address, and V/I agreement).

`mods/pullback-throw/mod.c` now uses only the header. It has no raw addresses or
offsets left, and the game's own fallbacks (`bb_tracker_percent`,
`bb_processor_is_valid`) are shared code. After the rewrite the mod builds without
warnings and passes the eight throw tests in `tools/test/test_throw.py`. Those tests
cover the grade for each strength, the throw counter, the meter, B cancel and bomb
detonation [V].
