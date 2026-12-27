Boom Blox recomp for macOS (Apple silicon)
https://github.com/claytomode/boomblox-recomp

You need your own dump of the USA Boom Blox disc (game ID RBKE69), as .rvz,
.iso or .wbfs. This package has no game assets in it.

First run, in Terminal, from this folder:

    ./boomblox path/to/your-disc.rvz

That extracts your disc into game/ (about a minute) and starts the game.
After that, just run:

    ./boomblox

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

Settings, saves and the controller profile are in user/.

If macOS says a program "cannot be opened", run ./boomblox from Terminal: it
clears the download quarantine on this folder. The programs are open source
and unsigned. See licenses/ for licenses and source code.
