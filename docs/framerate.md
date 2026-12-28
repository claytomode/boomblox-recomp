# Frame rate: can Boom Blox run above 60 FPS?

Research notes for running the game at 120 Hz (or any rate above 60). Addresses are for
RBKE69 revision 0. Tags used below:

- **[V]** verified: read from the disassembly, or measured in a headless run (`--graphics
  Null`, automation `read_memory` / `write_memory`).
- **[I]** inferred: a reasonable reading that has not been confirmed.

r13 (`_SDA_BASE_`) = `0x805E9100` and r2 (`_SDA2_BASE_`) = `0x805ED800`. Both are set in `__start`
at 0x80004314 [V].

## Short answer

Yes, it is feasible, and the game's own design helps:

1. Game speed comes from `OSGetTime`, not from counting VI retraces. A scheduler runs a
   fixed-rate tick and a separate render step [V].
2. Both rates come from one float, the display refresh rate `g_refreshHz` at `0x805E4D64`.
   Video init sets it to 59.94 (NTSC/EURGB60) or 50 (PAL) [V].
3. Havok gets `1 / g_refreshHz` on every step. In a live run, writing 119.88 to
   `g_refreshHz` changed Havok's step to 0.0083417 s right away [V].
4. Headless test: with the runtime's VI clock doubled (`VIOverclock = 2`) and the scheduler
   periods plus `g_refreshHz` set for 119.88 Hz, the game made **384 ticks and 384 frames in
   3.21 s of wall time (about 120 FPS) over 391 retraces** [V].

The catch: game logic advances by **one step per tick message**, not by a time delta [V]. A plain 120 Hz tick therefore makes all frame-counted
logic run twice as fast: animation, timers, particles, UI, AI and maybe throw detection.
Physics and the few systems that read `g_refreshHz` adapt on their own. So a "real" 120 FPS
mod needs one of these:

- (a) Tick physics (and the camera) at 120 Hz and everything else at 60 Hz, or
- (b) Keep the simulation at 60 Hz and draw interpolated frames in between.

The second blocker is host speed. At 120 Hz the guest CPU thread does twice the work.
About 70% of that host time is a busy-wait in the game's FIFO wait loop (0x8036CA30) [V,
profiled]. That loop has to be idle-skipped.

## 1. Main loop and frame pacing

### Main loop [V]

`main` is at 0x800B117C. After init it runs:

```
0x802E8F68(...)          // boot: SetSwapInterval(1, 2) for the splash
0x803577F0(1, 1)         // SetSwapInterval(enable=1, interval=1)
0x802E8ACC()
loop:
    0x802E9700()         // one scheduler pass (calls 0x802A5040)
    128 x nop, 0x802A44A0()   // reset/power-button handling
    b loop
```

None of the `VIWaitForRetrace` callers listed in the task are in this loop. All of them are
fatal-error screens (0x800B0AC8, 0x800B1D28, 0x802E6A70, 0x802E7340: black-screen flashing
loops), video mode setup (0x8036CC84 .. 0x8036D33C), the GX init helper 0x8036CC28
(`VIFlush; VIWaitForRetrace`), shutdown (0x803628C0), or the SDK (0x803C7F04, dimming).

### Scheduler: 0x802A5040 [V]

Its state lives at `0x8061A3A0` (r30). Times are 64-bit, in milliseconds as 48.16 fixed
point (`ms << 16 | frac`):

| Address | Meaning |
|---|---|
| 0x8061AC98 | now (ms since first call, from `OSGetTime` 0x803C6238 / (bus clock / 4000)) |
| 0x8061ACA0 | next render time |
| 0x8061ACA8 | next tick time |
| 0x8061ACB8 | render period (`0x10AEF0` = 16.6833 ms at 59.94 Hz) |
| 0x8061ACC0 | tick period (same value) |

Each pass does this:

- If `now >= nextTick`: `nextTick += tickPeriod`, then call `ticker->vtbl[2]` (Tick). If
  `nextTick` is still behind `now`, it is **reset to `now`**. There is at most one tick per
  pass and no catch-up, so a slow frame slows the game down rather than skipping frames.
- If `nextRender + renderPeriod <= nextTick`: `nextRender += renderPeriod`, store an
  interpolated render timestamp, then call `ticker->vtbl[3]` (Render). With equal periods
  there is exactly one render per tick (measured: 384 ticks, 384 renders).
- Returns whether anything happened. When nothing is due, the main loop just spins on
  `OSGetTime`.

The ticker is `0x805E47C4`, set at 0x802E92F0. Its vtable is at 0x805AAEC0:

- **Tick** = 0x802E90C0 (`Game_Tick`, byte-matched in `decomp/src/gameloop/framedriver.cpp`)
  [V]. While the game is running it sends three messages to their subscribers: pre-tick,
  tick (payload = the tick counter `0x805E4780` before it is incremented) and post-tick.
  Then it runs the **deferred-delete** pass. The list at r13-0x4A48, which this doc first
  read as a tickable list, is the `iMsgDeleteEntity` message. Its `vfunc+8(obj, 1)` is the
  virtual destructor with "delete" set, not `Tick(1)`. Game logic still advances once per
  tick message, not by a dt, so the frame-counting conclusion below stands.
  (Corrected after the decomp; see `decomp/notes/gameloop.md` section 4.)
- **Render** = 0x802F2D04. It skips N frames while the counter at r13-0x4940 is non-zero
  (set to 5 by 0x802F2CE8), otherwise calls **0x802E9830** (DrawFrame). DrawFrame bumps
  `0x805E47FC` and calls `BeginFrame` 0x8036330C. If that returns 0 the frame is dropped.
  Otherwise it draws and calls `EndFrame` 0x80369CAC. The interpolation value is not used
  by DrawFrame.

Scheduler setup is at 0x802E92B8: `0x802A4F84(tickHz = g_refreshHz, renderHz =
g_refreshHz)`. That call goes to 0x802A54CC (tick period = 1/hz) and 0x802A54B8 (render
period = 1/hz), both through 0x802A56FC (seconds to 48.16 ms). Movie playback (around
0x802B9A2C) temporarily changes the render period and swap interval, then restores them
from `g_refreshHz`.

`g_refreshHz` (0x805E4D64) is written only by video init 0x8036CC84 (stores at 0x8036CCE0,
0x8036CD28, 0x8036CD50). It reads `VIGetTvFormat` and uses constants 59.94 (`0x805E6D8C`)
or 50.0 (`0x805E6D90`) [V].

### GPU and VI pacing [V]

Rendering goes into a ring of GP FIFOs. The count is at r13-0x4560 = `0x805E4BA0`; it is 2
at runtime. The ring is driven entirely by callbacks registered in GX init (0x80363090 ..
0x803630BC):

| Callback | Registered with | Role |
|---|---|---|
| 0x80362B38 | `VISetPreRetraceCallback` (0x803CD180) | |
| 0x80362C04 | `VISetPostRetraceCallback` (0x803CD1C4) | increments the retrace counter `0x805E4CB8` |
| 0x80362CC4 | `GXSetDrawDoneCallback` (0x803D49E4) | |
| 0x80363114 | `GXSetDrawSyncCallback` (0x803D491C) | token handler, timestamps with `mftb * 12` |

The GP is switched to the next queued FIFO (`GXSetGPFifo`) only when the GP has reached
token 0x8001 **and** `retraceCount >= lastSwap + interval`. `lastSwap` is at `0x805E4CBC`.
`interval` is 1, unless the enable byte `0x805E4B90` is set, in which case it is the word at
`0x805E4B8C`; both are set by `SetSwapInterval` 0x803577F0. So the game shows at most one
new frame per VI retrace.

The CPU throttles in `BeginFrame`. It calls **0x8036CA30**, which **busy-spins** until the
next FIFO slot is free, with a 10-retrace timeout that calls `GXAbortFrame`. There is no
`OSSleep` and no `VIWaitForRetrace` on this path. That is why removing a retrace wait does
nothing here: the cap is the ring and the swap rule in the VI callbacks.

### Measured at 59.94 Hz (headless, speed-limited)

- Light scenes (first ~40 s after boot): ticks = renders = FIFO frames = retraces (310 each
  in 5.17 s) [V].
- Attract mode / loading: 1 frame per 2 or 4 retraces (30 or 15 FPS). `now == nextTick`,
  meaning the loop is behind. A host profile showed the guest mostly in the OS idle loop
  `0x803C52D0` (`__OSReschedule`, waiting for any thread to become ready). So these scenes
  are blocked on something, probably disc streaming, and not limited by CPU cycles [I].
  The user reports a steady 60 in gameplay; gameplay was not reached headless.

## 2. Timestep [V]

- The game logic step is fixed: one tick message per 1/59.94 s of `OSGetTime`.
- Physics: `PhysicsManager::Update` 0x800FD47C (called from 0x800C241C and 0x8022FBE0)
  computes `dt = 1.0f / GetRefreshHz()` (0x800B9B50 returns `g_refreshHz`). It stores a
  clamped copy at `this+0x40` and calls `hkWorld::stepDeltaTime(dt)` at **0x80503270**
  (call site 0x800FD5F0). That goes through the `hkSimulation` vtable (`hkSimulation`
  0x805E09C0, `hkContinuousSimulation` 0x805E0DF4, slot +0x10 = 0x804F5584 → +0x14 =
  0x804F4D10, which stores dt at `sim+0x18`).
- Live check: the `hkContinuousSimulation` object was found at 0x8108BA40 in that run (the
  address changes per run). `+0x10/+0x14` held the current time and `+0x18` held
  `0x3C88AB86` = 0.016683 = 1/59.94. After writing 119.88 to `g_refreshHz`, `+0x18` read
  0.0083417 with no other change.
- Other users of `g_refreshHz`: `GetTickSeconds` 0x8013D7E0 (= 1/hz) and `GetTickMs`
  0x8013D808. `GetRefreshHz` has 12 callers (e.g. 0x80207158 and 0x80229D64 turn frame
  counters into seconds; 0x8021CEA8 scales a rate). These adapt to a new rate.
- Everything else advances one step per tick message. Any per-tick integer counter (frame timers, animation
  frame steps, particle lifetimes, menu repeat, the 5-frame render skip) is tied to the
  tick rate.

## 3. What 120 Hz needs

### Runtime side (ModernGekko / Dolphin)

- **VI rate.** This Dolphin has `[Core] VIOverclockEnable / VIOverclock` ("VBI frequency
  override"). With `VIOverclock = 2`, the run had 620 retraces in 5.17 s of wall time
  (120/s), and the game clock still advanced at real time (5.0 s) [V]. In this Dolphin,
  `CoreTiming::RefreshConfig` multiplies the CPU overclock factor by the VI factor, so the
  guest CPU budget per field stays the same [V, source]. With only VI overclock and no game
  patch, the game keeps correct speed and still renders 60 FPS, because a render needs a
  new tick [I, consistent with measurement].
- **Do not use the CPU-only `Overclock` setting.** In this runtime it gave odd results
  (VI count per guest second doubled, speed 0.7) [V, unexplained].
- **Host speed is the real limit.** At 120 Hz headless, speed was 0.69–0.78, so the host
  could not keep up [V]. `sample` showed **70% of the CPU thread in the chunk holding
  0x8036CA30** (the `BeginFrame` FIFO busy-wait) [V]. Each spin iteration charges emulated
  cycles, so the spinning costs real host time, and doubling the VI rate doubles it.
  Fixes:
  - a mod patch on 0x8036CA30 that idles the core (advances to the next CoreTiming event)
    instead of spinning;
  - `[Core] StaticRecompIdlePC = 2151437008` (0x803C52D0, the OS idle loop). It was set in
    the 120 Hz run, but its effect was not isolated.
  - The optimized LLVM backend (`BACKEND=llvm`) should also help [I].
- **Timebase drift with overclock.** `StaticRecompCore_Run.cpp` (lines 175–182) advances
  the guest timebase by the *unscaled* block charge inside a burst. Dolphin's timebase uses
  the overclock-scaled ticks, and `SyncIn` re-reads it. With any overclock factor,
  `OSGetTime` can run fast inside a burst and step back at the next burst. The measured
  drift was small (game clock within ~3% of wall time, including sampler overhead). The fix
  is to scale the charge by `last_OC_factor_inverted` for the timebase [I].
- **Audio.** The AI/DSP rate does not depend on the VI rate, and the game clock stays real
  time, so pitch and sync should be unaffected [I, not listened to].
- **Presentation.** With a 120 Hz VI, Dolphin presents up to 120 XFB copies per second.
  The display needs a 120 Hz mode (ProMotion), and the Vulkan/MoltenVK swapchain must not
  be capped at 60 [I].

### Game side: three options

| Option | What changes | Visual gain | Risk | Effort |
|---|---|---|---|---|
| A. 120 Hz everything | `g_refreshHz = 119.88` before the scheduler is set up | full | all per-tick logic runs 2x fast | patch: tiny; fixing the fallout: unknown, large |
| B. Physics 120 / logic 60 | as A, plus a Tick hook that forwards the tick message to logic subscribers only on every 2nd tick, while the physics manager (and camera) run every tick with dt = 1/119.88 | moving blocks, camera | sorting tickables; game logic sees physics after 2 substeps | medium |
| C. Simulate 60, render 120 | render period = tick period / 2 (scheduler supports it); in-between frames draw interpolated rigid-body transforms (Havok keeps swept transforms in `hkMotionState`) and camera | full, without changing logic | finding the render-side object/body mapping | high |

Option A is a one-instruction test (constant load at 0x8036CCD8, or a hook on 0x802A4F84
that forces both arguments to 119.88). It is the quickest way to see what is frame-counted.
B is the most practical end state. C is the cleanest but the most work.

## 4. Risks

- **Frame-counted logic** [V that it exists, size unknown]: every tick subscriber advances one step per tick.
  Expect animation, particle, UI, menu-timer and AI speed to double under option A.
- **Throwing** [I]: the throw is detected from accelerometer and shake history. If that
  history is sampled per tick, a 120 Hz tick halves the time window and changes thresholds
  (see `docs/throwing.md`; WPAD is read at 0x8029EAC0 and auto-sampling is set at
  0x8029FE78). Under option B, keep input and throw logic on the 60 Hz side.
- **Havok at half the step** [I]: a smaller step is normally *more* stable. Two things to
  check: `hkWorldCinfo` tolerances tuned for 60 Hz, and the continuous-collision time-of-impact
  event queue, which may fill up ("Toi event queue full" message present). Using
  `stepDeltaTime` with 1/120 is standard Havok usage.
- **Swap interval and movies** [V]: movie playback rewrites the render period and swap
  interval from `g_refreshHz` (around 0x802B9A2C .. 0x802B9D6C). They follow a patched
  value; check that videos still play at the right speed.
- **Slowdown instead of drops** [V]: with no catch-up in the scheduler, any frame over the
  8.3 ms budget slows the game down rather than skipping a frame. Heavy scenes or a slow
  host turn into slow motion, so host speed matters more than at 60.
- **Wii Remote sampling** [I]: WPAD auto-sampling and Dolphin's emulated Wiimote reports
  are not tied to the game's tick. At 120 Hz, logic may see repeated samples on
  consecutive ticks. That matters only for code that differentiates per tick.

## 5. Plan

Rough effort: runtime work (VI overclock config, FIFO-wait idle patch) 1–2 days. Option A
as a test build: under a day. Option B: 1–2 weeks, mostly classifying tickables and
testing. Option C: several weeks.

1. **First experiment (done headless, repeat with Vulkan).** Set `VIOverclockEnable = True`
   and `VIOverclock = 2.0` in the runner's `Dolphin.ini`. After boot, write with automation:
   - `0x805E4D64 = 42EFC28F` (119.88f)
   - `0x8061ACB8 = 0000000000085778` and `0x8061ACC0 = 0000000000085778` (8.3417 ms in
     48.16)

   Measure ticks (`0x805E4780`), FIFO frames (`0x805E4B80`) and retraces (`0x805E4CB8`)
   per second. In a windowed Vulkan run, watch for what visibly runs at double speed.
   Headless result: 120 FPS in a light scene, host speed 0.7–0.8.
2. **Host performance.** Write a ModernGekko mod that replaces 0x8036CA30 with an idling
   wait. Confirm it with `sample` (the chunk holding 0x8036CA30 should drop out of the top
   of stack) and with `speed >= 1` at 120 Hz.
   This also cuts power use at 60 Hz.
3. **Make the rate a setting.** Patch video init so `g_refreshHz` = 59.94 × N, so the
   scheduler, Havok and movie code all pick it up at boot. Ship it behind a config switch
   together with the matching `VIOverclock`.
4. **Option B.** Hook Tick 0x802E90C0. Walk the subscribers of the tick message
   (`s_curTick`, see `decomp/include/gameloop.h`) once and log each one's vtable to name
   them, and find the one that reaches 0x800FD47C. Run physics and
   camera every tick and everything else every second tick. Keep `GetRefreshHz` users that
   convert logic frame counts on the 60 Hz value. That is likely a second global, since
   0x800FD47C must still read 119.88.
5. **Testing.** Run a level start to finish at 60 and 120, with automation input scripts.
   Compare level timers (they should match in wall time), block settling time, throw
   strength with the same input, and movie/audio sync. Also watch the "Toi event queue full"
   path.
6. **Fix the runtime timebase scaling** under overclock (see "Timebase drift" in section 3)
   before relying on long sessions.

## Tools used

- `tools/re/dol.py`, `tools/sigmatch/callers.py`; ad-hoc scripts for r13/r2 small-data
  references, `b`/`bl` plus data-pointer references, and vtable slot scans.
- Headless runs:
  `moderngekko-run ... --headless --graphics Null --automation-dir build/fr-auto`, with a
  speed-limited copy of `build/testuser` (`EmulationSpeed = 1`; `build/testuser` itself runs
  at unlimited speed). The copy was deleted afterwards.
- macOS `sample` on the runner process for host hot spots. Generated chunks are named
  `func_<chunk base>`, so a hit names a 16 KB region and not a function.
