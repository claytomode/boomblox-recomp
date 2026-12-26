# Throwing: how Boom Blox reads a throw

Notes from static analysis of `main.dol` (RBKE69, revision 0) and play testing.
Addresses are for that build.

## What the player does on a Wii

1. Point at a target and hold A: the target locks (tutorial step 1).
2. Swing the remote and release A during the swing: the ball is thrown.

## What the game measures

The throw tuning parameters are stored by name (`PQRS::Data::ToolData::ThrowParams`),
which suggests they are loaded from game data rather than hard-coded. Names, in order:

| Parameter | Likely meaning |
|---|---|
| `start_track_acc_mag_threshold` | acceleration magnitude that starts tracking a swing |
| `min_tan_acc_record` | minimum tangential acceleration that is recorded |
| `min_throw_cent_threshold` | minimum centripetal acceleration for a throw |
| `tracking_to_falloff_mag_deadzone`, `falloff_to_tracking_mag_deadzone` | hysteresis between tracking and fall-off |
| `max_throw_strength` | strength at 100% |
| `clamp_min_strength_percent`, `clamp_max_strength_percent` | clamp on the computed percentage |
| `min_strength_percent_to_fire` | below this, no throw |
| `strength_scale` | overall multiplier |
| `min_percent_light`, `percent_med_threshold`, `percent_heavy_threshold`, `percent_perfect_threshold` | bands for the four grades |

The four grades are named in the tutorial strings: `TUTORIAL_LIGHT_THROW`,
`TUTORIAL_MEDIUM_THROW`, `TUTORIAL_HEAVY_THROW`, `TUTORIAL_PERFECT_THROW`.

The strings are not referenced by direct `lis`/`addi` pairs or stored pointers,
so the loader probably reaches them through a string table or hashed names.
Still open: where the parameter values live (likely an `.rpk` archive) and the
function that turns acceleration into a strength percentage.

## Wii Remote input path

The game does not use KPAD. It reads WPAD directly and uses the SDK's
auto-sampling buffer (high-rate accelerometer samples), which is what a swing
detector needs:

- `WPADSetAutoSamplingBuf` (0x803FC488) is called from 0x8029FE78, 0x802A00C4,
  0x802A05D8, 0x802A0868, 0x802A0AE4, 0x802A0D0C.
- `WPADGetLatestIndexInBuf` (0x803FC604) is called from 0x8029EAC0.

That region (0x8029E000 to 0x802A1000) is EA's Wii Remote layer.

## Emulating it with mouse and keyboard

Dolphin's emulated *swing* never registered as a throw. An emulated *shake*
does. The profile in `runtime/user/Config/WiimoteNew.ini` does this:

- Hold left click: A held, target locks.
- Release: a 0.5 s shake starts and A stays held for another 0.3 s, so A is
  released mid-motion.
- Strength is fixed. Scaling the shake by mouse drag was tried and reverted:
  a smaller shake does not give a weaker throw but no throw at all, because
  the game's thresholds act as a cliff. See `throw-mod-design.md` for the
  analysis and the mod that sets strength directly instead.
