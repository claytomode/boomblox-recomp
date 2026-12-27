# Tool status with mouse and keyboard

Which of Boom Blox's tools (the game calls them "toys") work with our
mouse-and-keyboard setup: the pull-back throw mod plus the profile in
`runtime/user/Config/WiimoteNew.ini`. I tested each tool in a hidden test copy
by sending pad input through the automation folder: pointer position, A, B,
the D-pad and +. The setup maps those to the mouse pointer, left click or Z,
right click or X, and the arrow keys.

[V] = verified in the game. [I] = inferred from tool parameters, level files,
strings or code.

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
| Bomb (Bomb Ball) | Explore → Bomb Blox → "Bomb Push 2" (its own toy); also editor Play mode | Throw like the ball; press A again in flight to detonate early | **Works** [V]. A Perfect throw blew the Point Blox off their table (score 265); the control run left them in place. Pressing A again 0.2-0.3 s after the release blew the bomb up in mid-air, short of the blox ("Nice Try!"), as the level text describes. | Nothing. |
| Heavy Bomb, Super Bomb (nuke icon) | "Bomb Push 2" opened with + (Edit), Choose Toy, then Play | Same as Bomb | **Work** [V]. Both blew the Point Blox apart; control runs left them in place. | Nothing. |
| Other ball variants (Chisel, Tennis, Racquet, Golf, Eight Ball, Coconut, Skull) | Not run individually | Same as ball | **Work** [I]. All ThrowProjectileTool entries in `default.tools`, all unlocked in Choose Toy by the "Tool Pool" cheat. | Nothing. |
| Camera (hold B and move) | "See 'Em" | Hold B and move the remote | **Works** [V]. The tutorial said "Good Job!". | Nothing. |
| HoseTool (Hose) | Create → Create Level, then Choose Toy → hose, then Play | Hold A | **Works** [V]. Holding A sprays and pushed a placed block. A no-input control run left the block still. | Nothing. It has `auto_fire = true` and a fixed muzzle velocity, so no motion is needed. |
| Other HoseTool variants (Fire Hose, Bowling Ball Hose, Super Ball Hose, Shotgun, Cannon) | Not run individually (now unlocked by "Tool Pool") | Hold or press A | **Work** [I]. Same class, and the parameters are fixed velocities. | Nothing expected. |
| ConstraintTool (grab hand) | Editor Play mode. You also reported grab levels working. | Hold A and move the remote | **Works** [V]. A drag lifted and flung a block. | Nothing. Letting go also fires the profile's shake, but the game ignores it for this tool. |
| BuildTool (arrows) | Editor Play mode | A to pick up, point to move, A to place. The D-pad (or twist?) rotates. | **Works** [V] for pick up, move and place. A block follows the pointer while it is over the ground. Rotation was not tested: a rotate icon with the D-pad appears, but the test cube is symmetric. | If rotation turns out to need a twist motion, bind roll or the D-pad in the profile [I]. |
| BeamTool (Six Shooter) | Party → Competitive → Blast → Gunslingers → "Marksman", opened with + (Edit), then Play inside the editor | Point and press A | **Works** [V]. Five A presses on a bandit knocked it off its post; in the control run all three bandits stayed. B moves the camera. | Nothing. It has `auto_fire = false`, `time_between_shots = 0.15` and a fixed muzzle velocity. |
| BeamTool (Laser) | Create level with "Tool Pool", Choose Toy → Laser, then Play | Point and press or hold A | **Works** [V]. A press fires a red beam from the bottom left to the pointer; holding A on a cluster of small blocks knocked them over, the control run left them standing. One press on the big scenery block moved nothing visible (it is much heavier). | Nothing. |
| BeamTool (Laser Hose) | Same, Choose Toy → Laser Hose | Hold A | **Works** [V]. Holding A for 2.5 s blew a cluster of blocks across the field; control run unchanged. | Nothing. |
| BeamTool (Ghost Gun) | Same, Choose Toy → Ghost Gun; and Adventure → Haunted Night → Spooky Woods → "Tricky Trail" | Point and press A | **Works** [V]. In the editor it pushed blocks. In "Tricky Trail", six presses at the walking skeletons fired green beams that knocked them out of the line, and the control run left all four walking. | Nothing. |
| ColorWheelTool | Party → Competitive → Grab → Dismantle → "Apprentice", 2 players on one remote | "Press A to Stop" | **Works** [V]. A stopped the spinning wheel on a colour; it shrank to the corner and the turn went to the grab hand. In the control run it kept spinning with "Press A to Stop" up. | Nothing. |
| HammerTool | Not reachable | Unknown | **Not in the game's content** [V]: no level file lists it (I checked the tool list of every `.lvl` in `Levels.rpk`), it is not in Choose Toy even with "Tool Pool", and there is no `EDITOR_GAME_TOOL_HAMMER` string. It is probably unused or debug-only [I]. | None needed. |
| ThrowProjectileLobTool, ProjectileTool | Not reached | — | These class names are in the DOL's tool table, but no `default.tools` entry uses them [V], so normal play probably never creates them [I]. | None needed unless a level turns out to use them. |

Which tools the shipped levels use (count of levels listing each, from the
`tool_data` blocks in `Levels.rpk`): Normal 143, Loose Hand 88, Bomb 60,
Build 55, Six Shooter 42, Heavy 42, Chisel Ball 24, Ghost Gun 20, Color
Wheel 20, Laser 10, Super 7, Fire Hose 7, Hose 4, Skull 1, Laser Hose 1. The
rest (Heavy Bomb, Super Bomb, the other balls and hoses) appear only in
Create.

## Takeaways

- Every tool the game actually uses works with pointer and buttons. Only the
  ball throw needs motion, and the pull-back mod supplies it [V].
- Hoses and guns fire from button presses with fixed velocities [V for Hose,
  Six Shooter, Laser, Laser Hose and Ghost Gun].
- Nothing needs a profile binding or a mod change for these tools.

## How to reach every tool: cheats

Cheats are entered on the title screen: once "Press A and B to Continue"
shows, press **D-pad Up, Right, Down, Left** (arrow keys with our profile).
A keyboard titled "Cheats" opens; type a code and press the green check.
A message box confirms it [V]. Codes from the game's strings:

- `Pandoras Blox`: "Unlock all levels!" [V]
- `Tool Pool`: every toy in Create's Choose Toy [V]
- `Aim Game` (Six Shooter), `Light Might` (Laser Hose), plus single-toy codes
  for the Bowling Ball Hose and Nuke Bomb [I, from `CHEAT_*` strings]

Entering a code again turns it off. The game disables saving while a cheat is
on, and cheats are not stored, so they last until the game quits; a save
state taken afterwards keeps them [V].

`tools/test/README.md` has the full button route from the title screen to
each tool, and `tools/test/tools-smoke.sh` replays it.

## Notes from testing

- **Party with one remote.** Most Party levels refuse a single remote ("Wii
  Remotes cannot be shared"), so the Six Shooter test used + (Edit) and Play
  inside the editor. The Grab → Dismantle levels are different: their join
  screen says "Wii Remotes can be shared", and two players on one remote
  work [V].
  - Real Party play for the other modes needs a second Wii Remote. Dolphin
    can emulate one (a `[Wiimote2]` section with source = emulated, and
    automation port 1), but one mouse can't drive two pointers, so local
    multiplayer needs another input scheme, such as a controller or turns [I].
- **Throw strength in tests.** A plain click throws at 20%, which is too weak
  to reach targets a few metres away with the Bomb; tests use
  `BOOMBLOX_PULL_FIXED=0.75` (Perfect).
- **Possible meter glitch after an early detonation [I].** The pull-back
  mod's press hook runs for the second A press that detonates a Bomb in
  flight: the log shows `[pullback] press at ...` with no release after it.
  That press probably starts a meter charge that nothing ends until the next
  throw. The meter is drawn outside the game image, so automation screenshots
  can't show it; check by hand.
- **No recomp problems seen.** About two hours of play across the editor,
  Explore, Adventure (Tiki, Haunted) and Party: no crashes, hangs or
  rendering faults. Audio was muted throughout, so sound was not checked.

## Reproducing

Save states from these runs are in `build/shots/auto/*.sav` (hand runs) and
`build/shots/smoke/smoke_*.sav` (the smoke script). They are local and
git-ignored. States taken after the cheats keep them active.

- Hose: `play_hose`, `play_hose_blocks`
- Grab: `play_hand`, `play_hand2`
- Build: `play_arrows`
- Six Shooter: `marksman_play`
- Cheats on: `cheats` and `cheats_fresh` (title screen / Create menu),
  `mainmenu_cheat`, `playmenu_cheat`, `explore_cheat`, `adventure_cheat`,
  `party_cheat`
- Create with all toys: `choosetoy_cheat` (Choose Toy open, empty level),
  `editor_cheat_tower` and `choosetoy_tower` (a few blocks placed),
  `editor_wall` and `choosetoy_wall` (a row of blocks further away)
- Laser: `laser_editor`, `laser_play`, `laser_play2`
- Laser Hose: `laserhose_editor`, `laserhose_play`
- Ghost Gun: `ghost_editor`, `ghost_play`; Tricky Trail: `haunted_cheat`,
  `trickytrail_play`
- Bombs: `bombblox_stack`, `bombpush2_play` (Bomb Ball), `bp2_editor`,
  `bp2_choosetoy`, `bp2bomb_play`, `bp2heavy_play`, `bp2super_play`;
  editor: `bomb_play`, `bombw_play`; `flyingbombs_play`
- Color Wheel: `grab_cheat`, `dismantle_stack`, `colorwheel_play`,
  `colorwheel_stopped`; Tiki Rescue: `tikirescue_stack`, `lavabomb_play`
- Menu routes: `party`, `competitive`, `gunslingers`
- Training 2: `training2`, `seeem*`
