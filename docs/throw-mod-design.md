# Pull-back throw mod: reverse-engineering notes and design

Goal: a PC-native throw. Click to lock the target, pull the mouse down to charge,
watch a strength meter, release to throw at exactly that strength.

Addresses are for `main.dol` RBKE69 rev 0. The tool classes and the full
`ThrowProjectileTool` layout are in [tools.md](tools.md), and the mod now takes every
address and offset from [`mods/sdk/boomblox.h`](../mods/sdk/boomblox.h). Each fact is
tagged:

- **[V]** verified: read straight from disassembly, game data or live memory.
- **[I]** inferred: follows from the evidence but not tested.

## 1. How a throw is computed

### Objects

`PQRS::ThrowProjectileTool` is built by its constructor at **0x80158E2C** [V].
That constructor calls the `ProjectileTool` base constructor (0x80156388), stores
the vtable 0x80583890 and allocates a 0x100-byte `ThrowProcessor`. The `new` call
is tagged with the string `PQRS::Game::ProjectileTool::ThrowProcessor::HeapMem`.

| Tool field | Meaning |
|---|---|
| `+0x060` | ToolData pointer. `ThrowParams* = *(*(tool+0x60)+0x13C)`, see 0x80159238 [V] |
| `+0x250` | a `Tool` field (set up by `Tool::Tool`) that OnActivatePressed writes [V]; probably the locked target position [I] |
| `+0x2B8` | strength tracker, 0x30+ bytes (layout below) [V] |
| `+0x2F8` | byte: target locked (set to 1 or 0 in OnActivatePressed) [V] |
| `+0x2FC` | grade of the last throw, 0..3. Starts at -1. Written at 0x80159B00 [V] |
| `+0x304` | `ThrowProcessor*` [V] |
| `+0x308` | effect index used by Render (0x8015A100) [V] |

### Vtable slots and handlers

| Slot (vtable 0x80583890) | Function | Role |
|---|---|---|
| +0x4C | **0x80159370** | **OnActivatePressed.** Resets the tracker (0x801595D0), raycasts for a target, stores the lock, spawns the press effect, resets the processor (0x80158B14) and feeds the first samples [V] |
| +0x50 | **0x8015969C** | **Held, once per frame.** Feeds samples, then updates the tracker [V] |
| +0x54 | **0x80159920** | **Released.** `r4` = cancel flag. Decides whether to fire and with what strength [V] |

Thunks at 0x8015B9B8, 0x8015B880 and 0x8015B86C call those three slots. Pointers
to the thunks sit in a member-function table at 0x805807C0..0x805807DC, which
ProjectileTool registers near 0x8015AB90 [V]. That these are bound to the A button
is [I], based on the `OnActivatePressed` name, the tutorial wording and play testing.
A cancel thunk at 0x8015B9C8 calls the Released slot with `r4=1` and `f1=0`, so
nothing is fired [V].

### Sample path, from WPAD up to the tracker

`0x80159090` (`FeedSamples`):

1. Reads the controller with `tool+0x44 -> [+8] -> [+0xC]`.
2. Pulls three sample containers from it: 0x8000CE60 (+0x40), 0x8000CAB0 (+0x60)
   and 0x8000CC88 (+0x90).
3. Builds a list of 0x30-byte samples (0x80158BA0).
4. Calls `ThrowProcessor::Feed` (**0x801588B0**) with the ThrowParams [V].

The containers presumably hold the WPAD auto-sampling data. How they link to
`WPADSetAutoSamplingBuf` callers at 0x8029FE78 and nearby is not traced [I].

`Feed` runs the swing state machine **0x801580F4** on the sub-object at
`processor+0x50`, once per sample [V]. That sub-object has: `+0` state 0..3,
`+0x10` the last acceleration vector, `+0x20` the accumulator, `+0x40` a flag and
`+0x44` a phase.

- `mag = |a|`. If `mag < 0.8` (a hard-coded constant at r2-0x7C7C), the phase
  becomes 2 ("fall-off") and the accumulator resets to 0. Otherwise the phase
  becomes 1 [V]. Each Feed call turns phase 2 back into 0 (0x80157F90) [V].
- State 1 moves to state 2 ("tracking") when `mag > start_track_acc_mag_threshold`
  [V].
- While tracking in phase 1, each sample adds `|a_xy| - min_tan_acc_record` to the
  accumulator, but only when `|a_xy| >= min_tan_acc_record` (0x80158084) [V].
  `|a_xy|` is the tangential part, built by 0x80158370 [V].

Calling `a_xy` "tangential" and the z component "centripetal" follows the parameter
names [I]. Whether gravity is removed from the samples first is unknown [I].

**Raw strength** comes from `0x80157F24`: `fabs(accum)` when state is 2 and phase
is 1, otherwise 0 [V].

**Throw-valid check:** **0x80158ACC** `(processor, params)` returns
`fabs(a.z of last sample) >= min_throw_cent_threshold` [V].

### Strength tracker at `tool+0x2B8`

| Offset | Field |
|---|---|
| `+0x0` | current ratio (`raw / max_throw_strength`) |
| `+0x4` | peak ratio |
| `+0x8` | clamped value |
| `+0xC` | divisor (`clamp_max`) |

Functions:

- `0x801595D0` Reset: clamped = 0, divisor = 1, peak = 0 [V].
- **0x8015A524** `Update(f1=raw, f2=max_throw_strength, f3=clamp_min, f4=clamp_max, r4=track_peak)` [V]:
  - Does nothing when `raw == 0`.
  - Otherwise: `cur = raw/max`, `divisor = clamp_max`, then
    `peak = max(peak, cur)` if `r4` is set, then
    `clamped = clamp(max(peak, cur), clamp_min, clamp_max)`.
- `0x8015A674` sets the clamped value from `raw` directly. Held calls it with
  `raw = 0` during fall-off, so clamped becomes `clamp_min` [V].
- **0x8015A6A8** `GetPercent` = `clamp(clamped / divisor, 0, 1)` [V]. This leaf
  function is the single source of the strength percent.

### Release logic (0x80159920)

1. `FeedSamples`, then a last `Update(raw, ..., r4=0)` [V].
2. `valid = 0x80158ACC(...)`. `0x8015C07C(tool) != 0` (a game-state block) also
   stops the throw [V].
3. If not cancelled and valid:
   - `pct = GetPercent()`. Fire only if `pct > min_strength_percent_to_fire`
     (0x80159A50) [V].
   - **Speed** = `max(pct, min_percent_light) * strength_scale` (0x8015977C) [V].
   - **Rumble** = `min_fire_rumble_aftershock_seconds + add_..._seconds * pct`,
     passed to 0x8002AB38 [V].
   - **Grade** (0x801597E4), stored at `+0x2FC`:
     `pct >= perfect` gives 3, `>= heavy` gives 2, `>= med` gives 1, else 0 [V].
   - Fire with a lock: 0x80159C08(speed), which solves a trajectory to the locked
     point. Fire without a lock: 0x801568B8(speed). Both then call 0x80159874 [V].
     That the speed sets the arc while the aim stays on the lock is [I].
4. If valid but too weak, it calls 0x800EE30C. This is probably the "throw harder"
   feedback [I].
5. Resets the tracker [V].

The tutorial reads the grade through 0x8015CB4C -> 0x800F9A18 (`lwz r3,0x2FC(r3)`)
and shows `$TUTORIAL_{LIGHT,MEDIUM,HEAVY,PERFECT}_THROW` in 0x800F9A40 [V]. The
colours per grade are RGB (0x20,0x85,0xCD), (0xFF,0xBE,0), (0xFF,0x80,0) and
(0xFF,0,0) [V].

### `ThrowParams` struct (0x40 bytes)

Allocated in 0x80126570 and built by 0x801257C8 from three sub-structs [V]:

| Off | Field | Code default | `!default.tools` value |
|---|---|---|---|
| 0x00 | start_track_acc_mag_threshold | 0.5 | 0.4 |
| 0x04 | min_tan_acc_record | 0.5 | 1.0 |
| 0x08 | min_throw_cent_threshold | 0.3 | 0.1 |
| 0x0C | tracking_to_falloff_mag_deadzone | 0.8 | 1.0 |
| 0x10 | falloff_to_tracking_mag_deadzone | 0.2 | 0.2 |
| 0x14 | max_throw_strength | 30.0 | 14.25 |
| 0x18 | clamp_min_strength_percent | 0.1 | 0.1 |
| 0x1C | clamp_max_strength_percent | 0.825 | 2.5 |
| 0x20 | min_strength_percent_to_fire | 0.2 | 0.06 |
| 0x24 | strength_scale | 45.0 | 30.0 |
| 0x28 | min_percent_light | 0.2 | 0.2 |
| 0x2C | percent_med_threshold | 0.2 | 0.265 |
| 0x30 | percent_heavy_threshold | 0.6 | 0.435 |
| 0x34 | percent_perfect_threshold | 0.8 | 0.7 |
| 0x38 | min_fire_rumble_aftershock_seconds | ? | 0.04 |
| 0x3C | add_fire_rumble_aftershock_by_strength_percent_seconds | ? | 0.04 |

Offsets 0x14..0x3C are confirmed by the code that uses them [V]. All 16 are
confirmed by live memory (section 3) [V]. The 0x38 and 0x3C defaults come from
r2-0x7CD8 and were not decoded.

**Why the strings had no xrefs:** fields are registered by key objects in .bss at
0x805F465C..0x805F473C (0x20-byte stride). The registration functions are
0x8012534C (load, through 0x80034EE4 then 0x800359C8) and 0x80125430 (the
0x8011BD80 variant) [V]. The key objects are built at startup by static initializers that call `Key::Key`
(0x80035C68) with the name string, so the names are the ThrowParams field names in
section 1 [V] ([blocks.md](blocks.md) uses the same decoding).

## 2. Hook points

Two **patches** (full replacements) are enough. Returning a value needs a patch:
ModernGekko saves CPU state before entry and return hooks and restores it after
(`mod_loader.cpp`, `ModManager::Dispatch`), so a hook cannot change a return value
[V].

1. **0x8015A6A8 `GetPercent`**: return the mod's percent in `fpr[1]` (also set
   `ps1[1]`), then set `pc = lr`. Its only four callers are in Released
   (0x801597A4, 0x8015980C, 0x80159A4C, 0x80159A7C) [V]. One patch therefore feeds
   the fire check, speed, grade and rumble consistently, and the tutorial still
   works because the grade is still written to `+0x2FC`. When the mod is inactive,
   run the original math instead:
   `clamp(read_f32(r3+8) / read_f32(r3+0xC), 0, 1)`.
2. **0x80158ACC `IsValidThrow`**: return 1 while a pull-back throw is active.
   Otherwise run the original: `fabs(read_f32(r3+0x50+0x10+8)) >= read_f32(r4+8)`.

Entry hooks (observe only):

- **0x80159370** OnActivatePressed: record the mouse anchor and start the meter.
- **0x8015969C** Held: update the charge every frame.
- **0x80159920** Released: latch the final percent once. Skip when `r4 != 0`
  (cancel). Hide the meter.

What stays intact:

- A press and release still come from the real WPAD A button, so the lock logic is
  untouched.
- The `0x8015C07C` block check, the cancel path, the grade and tutorial, the sounds
  and the rumble all stay.
- Only ThrowProjectileTool uses these functions. Hose, Beam and the other tools are
  unaffected [V for the callers; vtable sharing by the 13 throw tools is I].

Rejected alternatives:

- Writing tracker memory: the release-time `Update(raw)` overwrites the clamped
  value.
- Synthesising accelerometer samples: needs the non-linear integrator in reverse
  plus timing, and is fragile.

**Mapping.** Speed is flat below `pct = 0.2`, so map pull fraction `u` (0..1)
linearly to `pct = 0.2 + 0.8*u`. That gives speeds 6..30. With the shipped bands,
the grade boundaries fall at u = 0.081 (medium), 0.294 (heavy) and 0.625 (perfect).
Tune the mapping and draw these bands on the meter. Always return
`pct >= 0.07` so it stays above `min_strength_percent_to_fire`. A plain click then
gives a minimum throw.

## 3. Where the values come from

The values live in `Levels.rpk`, asset
`.\levels\Tools\!default.compressed.tools`, which is zlib-compressed plain text
(`tool_data / setup_params / throwing_params { pre_throw, post_throw, fire }`) [V].
The `.rpk` itself is RefPack-compressed (header `15 FB` plus a 4-byte size), with
`STRM / AGRP / GHDR / ASET` chunks. Each ASET record is 0x28 bytes: hash, type,
offset, size and name offset [V].

All 13 ThrowProjectileTool entries share the same throwing_params: Normal, Heavy,
Super, Bomb, Heavy Bomb, Super Bomb, Chisel Ball, Tennis, Racquet, Golf, Eight
Ball, Coconut and Skull [V].

Live check [V]: a headless run at the title screen. A RAM dump found 13 copies of
exactly these 16 values at 0x9307DD50, 0x9307E0B0 and so on in MEM2. The pointer
to the first copy sits at 0x9307DB7C, which is ToolData 0x9307DA40 + 0x13C. Levels
might override tools, but none was seen [I].

**Why scaling the shake broke throws.** Effective thresholds with the shipped data:

- The clamped value runs 0.1..2.5 with divisor 2.5, so pct runs 0.04..1.
- Firing needs `pct > 0.06`, so clamped > 0.15, so raw > 2.14.
- Raw only grows from samples whose tangential acceleration is above
  `min_tan_acc_record` = 1.0 (g, [I]), and only while `|a| >= 0.8`.
- Each fall below 0.8 resets the accumulator. The tracker then holds `clamp_min`
  (pct 0.04) until acceleration rises again.

So a smaller emulated shake either never crosses those thresholds (raw stays 0 and
pct stays 0 after the press reset), or sits below 0.8 g at the moment A is
released. Both give a silent no-fire. The `|a.z| >= 0.1` check at release adds a
second timing dependency. The failure is a hard cliff, not a gradual weakening,
which matches what was seen. The units in g are [I]. The threshold logic is [V].

Note: `docs/throwing.md` describes the drag-scaled profile, but the current
`WiimoteNew.ini` is back to a fixed shake.

## 4. Strength meter

- The game has no strength meter. The throw Render (0x8015A100) only spawns
  target-lock effects, and the tutorial text call (0x800C5C90) can only be reached
  from guest code [V]. Mods cannot call guest functions through the ABI.
- ModernGekko boots through Dolphin's `BootManager::BootCore`
  (`src/runtime/dolphin_runtime.cpp:785`), and Dolphin's `VideoCommon/OnScreenUI`
  (ImGui) plus `OSD::DrawMessages` are compiled in [V]. The user's FPS counter is
  almost certainly drawn there [I]. The mod ABI offers no drawing or input calls,
  and the C mod cannot reach the executable's ImGui context [V].

**Recommendation:** add a small host API to ModernGekko, carried as a local patch
applied by `tools/setup.sh` and ideally sent upstream:

```c
void (*overlay_rect)(void* ud, float x, float y, float w, float h, uint32_t rgba); // normalized 0..1
void (*overlay_text)(void* ud, float x, float y, uint32_t rgba, const char* s);
```

Implement it as a per-frame list drained inside `OnScreenUI` (in `Finalize`, next
to `DrawDebugText`) through `ImGui::GetForegroundDrawList()`. It scales with the
backbuffer and works windowed and fullscreen.

Fallback with no runtime change: a borderless, transparent, click-through macOS
child `NSWindow` created by the mod. This is hackier and needs main-thread
dispatch. The simplest stopgap is an `OSD::AddMessage` bar such as
`Power ████░░ 62%`, which still needs the same kind of host export.

## 5. Implementation plan

Files:

```
mods/pullback-throw/CMakeLists.txt   (copied from ModernGekko mod-template, MOD_ID=pullback_throw, GAME_ID=RBKE69)
mods/pullback-throw/mod.c
mods/pullback-throw/README.md
runtime/user/Config/WiimoteNew.ini   (or a second profile, see Input)
tools/run.sh                         (build the mod and copy pullback_throw.mgm into <user-dir>/Mods)
third_party patch for overlay API    (phase 2)
```

`mod.c` outline:

- `patches[]`: 0x8015A6A8 to `get_percent`, 0x80158ACC to `is_valid`.
- `hooks[]`: ENTRY 0x80159370 to `on_press`, ENTRY 0x8015969C to `on_held`,
  ENTRY 0x80159920 to `on_release`.
- Input from host macOS APIs: `CGEventGetLocation(CGEventCreate(NULL))` for the
  cursor in screen points. Use only the y delta from the press anchor, so no window
  geometry is needed. Full charge is about 250 pt (configurable through an
  environment variable or a small ini).
- `on_press` stores `anchor_y`, sets `active=1` and `pct=0.2`.
- `on_held` sets `u = clamp((y - anchor_y)/full, 0, 1)`, then `pct = 0.2 + 0.8*u`,
  then pushes the meter.
- `on_release` freezes `pct` if `r4 == 0` and sets `latched=1`. On cancel it
  clears `active`.
- `get_percent` returns the latched pct when `latched` is set, else the original
  formula. It writes `fpr[1]` and `ps1[1]`, then sets `pc = lr`.
- `is_valid` returns 1 when `latched`, else the original formula.
- Clear `latched` and `active` on the next press. The four `GetPercent` calls all
  happen inside one Released call, so a latch cleared at the next press is enough.
- Floats come from `moderngekko_mod_read(state, addr, 4)`, with the bits
  reinterpreted. Check that it returns the guest big-endian value as a host
  integer [I].

Input profile: when the mod is installed, use `Buttons/A = `Left Click` | `Z``
and drop the `pulse(...)` terms from A and Shake, so release is immediate and no
fake shake plays. Keep Shift and Space for manual shake. IR still follows the
mouse.

Known limitation: when no block was locked at press, the throw aims along the
pointer at release, which has moved down while pulling. Possible fixes: record the
IR at press and ask users to aim at blocks, or hook the unlocked fire path later.

Testing:

1. Build and load the mod headless. Confirm the runner logs that the mod loaded
   and that patch and hook addresses register with no conflicts.
2. Headless functional test through the automation folder: `wii_a` and
   `wii_ir_x/y` drive press and release. Navigate to a throw level (or load a
   save_state made by the user). Set the pull through a debug override (env var
   with a fixed pct) and check after each release:
   - `tool+0x2FC` (grade) matches the expected band for pct 0.25, 0.3, 0.5 and 0.8.
   - A projectile spawned (screenshot).
3. Fallback test: with `active=0`, the original shake profile still throws,
   proving the re-implemented originals.
4. Manual test by the user: tutorial "light, medium, heavy, perfect" steps, a
   cancel (B or tool switch while held), a throw at nothing, and fullscreen.
5. Phase 2: the overlay API, the meter drawn while `active`, the band colours from
   0x800F9A40, and a tick at the latched value for about 0.3 s after release.
