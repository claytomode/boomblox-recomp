# Tool status with mouse and keyboard

Which of Boom Blox's tools (the game calls them "toys") work with our
mouse-and-keyboard setup: the pull-back throw mod plus the profile in
`runtime/user/Config/WiimoteNew.ini`. I tested each tool in a hidden test copy
by sending pad input through the automation folder: pointer position, A, B and
the D-pad. The setup maps those to the mouse pointer, left click or Z, right
click or X, and the arrow keys.

[V] = verified in the game. [I] = inferred from tool parameters, strings or code.

The tool parameters come from `!default.tools` in `Levels.rpk`. Every tool
class and its variants:

- **ThrowProjectileTool:** Normal, Heavy, Super, Bomb, Heavy Bomb, Super Bomb,
  Chisel Ball, Tennis, Racquet, Golf, Eight Ball, Coconut, Skull.
- **HoseTool:** Hose, Fire Hose, Bowling Ball Hose, Super Ball Hose, Shotgun,
  Cannon.
- **BeamTool:** Laser, Laser Hose, Six Shooter, Ghost Gun.
- **ConstraintTool:** Tight Hand, Loose Hand (grab).
- **HammerTool:** Hammer.
- **BuildTool:** Build.
- **ColorWheelTool:** Color Wheel.

## Summary

| Tool | Where tested | Input on Wii | Result with our setup | What a fix would take |
|---|---|---|---|---|
| ThrowProjectileTool (ball) | Training 1 "Throw 'Em", Training 2 "See 'Em" | Hold A to lock, swing, release A mid-swing | **Works** [V]. Finished "Throw 'Em" with Gold in 9 throws. All four grades show up when the strength is forced. | Nothing. The pull-back mod supplies the strength. |
| Bombs and the other ball variants | Not run individually | Same as ball | **Works** [I]. They are all ThrowProjectileTool entries in `default.tools`. | Nothing. |
| Camera (hold B and move) | "See 'Em" | Hold B and move the remote | **Works** [V]. The tutorial said "Good Job!". | Nothing. |
| HoseTool (Hose) | Create → Create Level, then Choose Toy → hose, then Play | Hold A | **Works** [V]. Holding A sprays and pushed a placed block. A no-input control run left the block still. | Nothing. It has `auto_fire = true` and a fixed muzzle velocity, so no motion is needed. |
| Other HoseTool variants (Fire Hose, Bowling Ball Hose, Super Ball Hose, Shotgun, Cannon) | Locked in Create | Hold or press A | **Works** [I]. Same class, and the parameters are fixed velocities. | Nothing expected. |
| ConstraintTool (grab hand) | Editor Play mode. You also reported grab levels working. | Hold A and move the remote | **Works** [V]. A drag lifted and flung a block. | Nothing. Letting go also fires the profile's shake, but the game ignores it for this tool. |
| BuildTool (arrows) | Editor Play mode | A to pick up, point to move, A to place. The D-pad (or twist?) rotates. | **Works** [V] for pick up, move and place. A block follows the pointer while it is over the ground. Rotation was not tested: a rotate icon with the D-pad appears, but the test cube is symmetric. | If rotation turns out to need a twist motion, bind roll or the D-pad in the profile [I]. |
| BeamTool (Six Shooter) | Party → Competitive → Blast → Gunslingers → "Marksman", opened with + (Edit), then Play inside the editor | Point and press A | **Works** [V]. Five A presses on a bandit knocked it off its post; in the control run all three bandits stayed. B moves the camera. | Nothing. It has `auto_fire = false`, `time_between_shots = 0.15` and a fixed muzzle velocity. |
| BeamTool (Laser, Laser Hose, Ghost Gun) | Not reached: locked in Create, and the co-op laser levels sit in locked themes | Point and press or hold A [I] | **Probably works** [I]. Same class as the Six Shooter. | Nothing expected. |
| HammerTool | Not reached | Unknown. The tool has no parameters and no on-screen string mentions it. | Not reached. It may be unused or debug-only [I]. | Unknown. |
| ColorWheelTool | Not reached | "Press A to Stop" (`SHELL_PRESS_A_COLORWHEEL`) | **Probably works** [I]. It's a spinner stopped with A. | Nothing expected. |
| ThrowProjectileLobTool, ProjectileTool | Not reached | — | These class names are in the DOL's tool table, but no `default.tools` entry uses them [V], so normal play probably never creates them [I]. | None needed unless a level turns out to use them. |

## Takeaways

- No motion is needed for anything tested except the ball throw, which the
  pull-back mod already handles [V]. Hoses and guns fire from button presses
  with fixed velocities [V for Hose and Six Shooter].
- Grab, build and camera work through the pointer and buttons [V].

## What blocked testing

- **Locked toys.** Create's Choose Toy has only ball, hand, build and hose
  unlocked. The rest need progress (`EDITOR_DESC_GAME_TOOL_*_LOCKED`), for
  example:
  - Laser: complete "Plumber" in Explore → Point Blox.
  - Six Shooter: Gold on all "Blastin' Site" levels.
- **Locked co-op themes.** Party → Co-op Play has only Western unlocked, so the
  laser co-op levels couldn't be reached.
- **Cheats.** The game has an unlock-all cheat, "Tool Pool"
  (`CHEAT_UNLOCK_ALL_TOOLS`), plus "Aim Game" (Six Shooter) and "Light Might"
  (Laser Hose). I didn't find where cheats are entered: Extras has only Options
  and Credits. It may be the profile screen (+) [I]. The game says cheats
  disable saving (`CHEAT_SAVE_DISABLED`).
- **Party needs two remotes.** Party levels refuse a single remote ("Wii
  Remotes cannot be shared"). The workaround that worked: press + (Edit) on a
  Party level, then Play inside the editor.
  - Real Party play needs a second Wii Remote. Dolphin can emulate one (a
    `[Wiimote2]` section with source = emulated, and automation port 1), but
    one mouse can't drive two pointers, so local multiplayer needs another
    input scheme, such as a controller or turns [I].

## Reproducing

Save states from these runs are in `build/shots/auto/*.sav`. They are local and
git-ignored.

- Hose: `play_hose`, `play_hose_blocks`
- Grab: `play_hand`, `play_hand2`
- Build: `play_arrows`
- Six Shooter: `marksman_play`
- Menu routes: `party`, `competitive`, `gunslingers`
- Training 2: `training2`, `seeem*`
