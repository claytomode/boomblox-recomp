Boom Blox recomp for Windows (x86-64)
https://github.com/claytomode/boomblox-recomp

You need your own dump of the USA Boom Blox disc (game ID RBKE69), as .rvz,
.iso or .wbfs. This package has no game assets in it.

First run, in a terminal from this folder (or just double-click boomblox.bat):

    boomblox.bat path\to\your-disc.rvz

That extracts your disc into game\ (about a minute) and starts the game.
After that, just run:

    boomblox.bat

Controls (mouse and keyboard):

    Point                Mouse
    Throw                Hold left click on the target, pull the mouse down
                         to charge, release
    Cancel a throw       Right click (or X) while charging
    A / B                Left click or Z / Right click or X
    A + B                Z + X
    Shake / swing        Shift / Space
    D-pad                Arrow keys
    - / + / Home         Q / E / Return
    1 / 2                1 / 2
    Quit                 Esc
    Fast-forward         Hold Tab

Settings, saves and the controller profile are in user\.

The game code runs on Dolphin's JIT, with the mods hooked into it: on Windows
that runs at full speed, while the recompiled code does not yet. To run the
recompiled code instead:  set STATICRECOMP_JIT=0

Renderer: Vulkan (default, requires a Vulkan-capable GPU and up-to-date drivers).
To use Direct3D 11 instead, run  set GRAPHICS=D3D  and then  boomblox.bat
(or GRAPHICS=OGL for OpenGL).

If Windows SmartScreen warns about the programs, the launcher clears the
download flag automatically on first run. The programs are open source and
unsigned. See licenses\ for licenses and source code.
