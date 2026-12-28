"""Run a hidden, muted test copy of Boom Blox and drive it from Python.

    from harness import Game
    with Game.start(workdir="build/test-run") as g:
        g.wait_until(g.state.playing, frames=600, what="a level to start")
        g.press("wii_a")
        print(g.state.throws())

What makes it sturdier than sleeping and hoping:

- Every run gets a fresh copy of the template user folder (default
  build/testuser, without its 128 MB SD card image), so one run cannot leave
  settings, saves or mods behind for the next. runtime/user is refused.
- A crashed or frozen game raises GameCrashed or GameHung at once, with the
  end of the runner's log, instead of waiting out a timeout or reading stale
  memory.
- Waits count emulated frames, not seconds, so a busy Mac slows the test
  down instead of breaking it. Conditions are polled from game memory
  (tools/gamestate) with a frame budget.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import glob
import os
import shutil
import signal
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "gamestate"))

from automation import Automation, AutomationError  # noqa: E402
from gamestate import GameState  # noqa: E402

TEMPLATE = os.path.join(ROOT, "build", "testuser")
# BOOMBLOX_TEST_GAME_DIR runs the tests on another copy of the disc files, for example
# one with a rebuilt Levels.rpk (docs/levels.md).
GAME_DIR = os.environ.get("BOOMBLOX_TEST_GAME_DIR") or os.path.join(ROOT, "orig", "extracted")
RUNNER = os.path.join(ROOT, "third_party", "ModernGekko-Template", "lib", "ModernGekko",
                      "build", "moderngekko-run")
MODULES = os.path.join(ROOT, "third_party", "ModernGekko-Template", "build", "modules",
                       "RBKE69", "*", "gRBKE69_recomp.dylib")
MOD_BUILD = os.path.join(ROOT, "build", "mods", "pullback-throw", "pullback_throw.mgm")

FPS = 60
# Pointer mapping for the 640x368 automation screenshot (the default window):
# screenshot pixel -> Wii Remote IR position, the calibration lib.sh uses
# (window px = 25 + gx*850/640, 20 + gy*490/368; IR = (wx-450)/587, (430-wy)/464).


class GameCrashed(AutomationError):
    pass


class GameHung(AutomationError):
    pass


class Timeout(AutomationError):
    pass


def find_module():
    found = sorted(glob.glob(MODULES), key=os.path.getmtime)
    if not found:
        raise FileNotFoundError("no RBKE69 module; run tools/setup.sh first")
    return found[-1]


def moltenvk():
    try:
        prefix = subprocess.run(["brew", "--prefix"], capture_output=True, text=True,
                                check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None
    p = os.path.join(prefix, "lib", "libMoltenVK.dylib")
    return p if os.path.exists(p) else None


def fresh_user_dir(template, dest):
    """Copy the template user folder to dest, skipping caches and the SD image,
    and install the freshly built mod."""
    template = os.path.abspath(template)
    if template.startswith(os.path.join(ROOT, "runtime", "user")):
        raise ValueError("refusing to use runtime/user as a test template")
    if os.path.exists(dest):
        shutil.rmtree(dest)
    shutil.copytree(template, dest, ignore=shutil.ignore_patterns(
        "WiiSD.raw", "Dump", "Cache", "ShaderCache", "Logs", "StateSaves", "ScreenShots"))
    if os.path.isdir(MOD_BUILD):
        mods = os.path.join(dest, "Mods", os.path.basename(MOD_BUILD))
        shutil.rmtree(mods, ignore_errors=True)
        shutil.copytree(MOD_BUILD, mods)
    # Extra mods for one run (e.g. tools/test/heldport_test.sh): .mgm folders,
    # separated by os.pathsep.
    for extra in filter(None, os.environ.get("BOOMBLOX_TEST_EXTRA_MODS", "").split(os.pathsep)):
        mods = os.path.join(dest, "Mods", os.path.basename(extra.rstrip("/")))
        shutil.rmtree(mods, ignore_errors=True)
        shutil.copytree(extra, mods)


class Watched(Automation):
    """Automation that notices when the game process dies or stops advancing."""

    def __init__(self, directory, game):
        super().__init__(directory, timeout=20.0)
        self.game = game

    def send(self, command, **fields):
        self.game.check()
        try:
            super().send(command, **fields)
        except AutomationError:
            self.game.check()
            raise GameHung("runner stopped taking commands (%s)\n%s"
                           % (command, self.game.log_tail()))

    def wait_frames(self, frames):
        target = self.frame() + frames
        last, last_change = self.frame(), time.time()
        while True:
            f = self.frame()
            if f >= target:
                return
            if f != last:
                last, last_change = f, time.time()
            elif time.time() - last_change > 10:
                self.game.check()
                raise GameHung("no new frame for 10 s\n" + self.game.log_tail())
            time.sleep(0.005)


class Game:
    """One test copy of the game. Use Game.start() as a context manager."""

    def __init__(self, workdir, proc, log_path):
        self.workdir = workdir
        self.proc = proc
        self.log_path = log_path
        self.a = Watched(os.path.join(workdir, "auto"), self)
        self._ptr = self.ir(320, 200)
        self.state = GameState(self.a)
        self.shots = os.path.join(workdir, "shots")
        os.makedirs(self.shots, exist_ok=True)

    # --- lifecycle ----------------------------------------------------------

    @classmethod
    def start(cls, workdir, template=TEMPLATE, env=None, graphics="Vulkan",
              boot_timeout=120):
        workdir = os.path.abspath(workdir)
        os.makedirs(workdir, exist_ok=True)
        user = os.path.join(workdir, "user")
        fresh_user_dir(template, user)
        auto = os.path.join(workdir, "auto")
        shutil.rmtree(auto, ignore_errors=True)
        os.makedirs(os.path.join(auto, "commands"))
        run_env = dict(os.environ)
        run_env.update({
            "BOOMBLOX_GAME_DIR": GAME_DIR,
            # The mod must never move the real cursor in a test copy.
            "BOOMBLOX_PULL_FIXED": run_env.get("BOOMBLOX_PULL_FIXED", "0.75"),
            "BOOMBLOX_PULL_LOG": "1",
        })
        mvk = moltenvk()
        if mvk:
            run_env["LIBVULKAN_PATH"] = mvk
        elif graphics == "Vulkan":
            graphics = "OGL"
        run_env.update(env or {})
        log_path = os.path.join(workdir, "game.log")
        log = open(log_path, "w")
        proc = subprocess.Popen(
            [RUNNER, "--game", GAME_DIR, "--module", find_module(), "--user-dir", user,
             "--automation-dir", auto, "--graphics", graphics, "--mute"],
            stdout=log, stderr=subprocess.STDOUT, env=run_env, start_new_session=True)
        g = cls(workdir, proc, log_path)
        try:
            g._hide()
            deadline = time.time() + boot_timeout
            while g.a.status().get("booted") != "1":
                g.check()
                if time.time() > deadline:
                    raise Timeout("game did not boot in %d s\n%s" % (boot_timeout, g.log_tail()))
                time.sleep(0.2)
        except BaseException:
            g.stop()
            raise
        return g

    def _hide(self):
        """Hide the window right away so it never takes focus."""
        script = ('tell application "System Events" to set visible of '
                  '(first process whose unix id is %d) to false' % self.proc.pid)
        for _ in range(80):
            if self.proc.poll() is not None:
                return
            r = subprocess.run(["osascript", "-e", script], capture_output=True)
            if r.returncode == 0:
                return
            time.sleep(0.25)

    def stop(self):
        if self.proc.poll() is None:
            self.proc.send_signal(signal.SIGTERM)
            try:
                self.proc.wait(15)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.stop()

    def alive(self):
        return self.proc.poll() is None

    def check(self):
        if not self.alive():
            raise GameCrashed("the game exited (code %s)\n%s"
                              % (self.proc.returncode, self.log_tail()))

    def log_tail(self, lines=25):
        try:
            with open(self.log_path, errors="replace") as f:
                out = [l for l in f if "NSEventModifierFlagFunction" not in l]
            return "".join(out[-lines:])
        except OSError:
            return ""

    def log_mark(self):
        """A position in the game log; pass it to log_since()."""
        return os.path.getsize(self.log_path)

    def log_since(self, mark, prefix="["):
        """Log lines written after mark that start with prefix (mod lines
        start with "[pullback]" or "[meter]")."""
        with open(self.log_path, "rb") as f:
            f.seek(mark)
            text = f.read().decode("utf-8", "replace")
        return [l for l in text.splitlines() if l.startswith(prefix)]

    def log_lines(self, prefix=""):
        with open(self.log_path, errors="replace") as f:
            return [l.rstrip("\n") for l in f if l.startswith(prefix)]

    # --- time ---------------------------------------------------------------

    def frames(self, n):
        self.a.wait_frames(int(n))

    def seconds(self, s):
        """Wait s seconds of game time (frames at 60 Hz)."""
        self.a.wait_frames(max(1, int(s * FPS)))

    def wait_until(self, cond, frames=600, what="the condition", step=6):
        """Poll cond() every `step` frames until true; raise Timeout after
        `frames` frames of game time."""
        start = self.a.frame()
        while True:
            if cond():
                return
            if self.a.frame() - start > frames:
                raise Timeout("waited %d frames for %s" % (frames, what))
            self.frames(step)

    # --- input --------------------------------------------------------------

    @staticmethod
    def ir(gx, gy):
        """Screenshot pixel (640x368) -> IR pointer fields."""
        wx, wy = 25 + gx * 850 / 640, 20 + gy * 490 / 368
        return {"wii_ir_x": "%.4f" % ((wx - 450) / 587),
                "wii_ir_y": "%.4f" % ((430 - wy) / 464)}

    def pad(self, **buttons):
        """Send the whole remote state: the current pointer plus these
        buttons. Buttons not named are released."""
        self.a.pad(**self._ptr, **buttons)

    def aim(self, gx, gy, settle=0.3):
        self._ptr = self.ir(gx, gy)
        self.pad()
        self.seconds(settle)

    def press(self, *buttons, hold=0.2, after=0.3):
        self.pad(**{b: 1 for b in buttons})
        self.seconds(hold)
        self.pad()
        self.seconds(after)

    def click(self, gx, gy, after=0.5):
        """Point at a screenshot pixel and press A there."""
        self.aim(gx, gy)
        self.press("wii_a", after=after)

    def hold(self, gx, gy, seconds, button="wii_a"):
        self.aim(gx, gy)
        self.pad(**{button: 1})
        self.seconds(seconds)
        self.pad()

    # --- states and pictures --------------------------------------------------

    def save(self, path):
        """Save a state and wait until the file is completely written."""
        path = os.path.abspath(path)
        if os.path.exists(path):
            os.unlink(path)
        self.a.save_state(path)
        deadline = time.time() + 30
        last = -1
        while True:
            self.check()
            n = os.path.getsize(path) if os.path.exists(path) else -1
            if n > 0 and n == last:
                return
            if time.time() > deadline:
                raise Timeout("save state %s was never written" % path)
            last = n
            time.sleep(0.25)

    def load(self, path):
        if not os.path.exists(path):
            raise FileNotFoundError(path)
        self.a.load_state(path)
        self.frames(10)

    def shot(self, name):
        path = os.path.join(self.shots, name + ".png")
        # Remove the old picture first: the wait for the new file would
        # otherwise return at once on the old one.
        if os.path.exists(path):
            os.unlink(path)
        self.a.screenshot(path)
        return path

    def screen(self, name="_screen"):
        """The current screen as a 640x368 RGB image."""
        path = self.shot(name)
        for _ in range(50):
            try:
                return picture(path)
            except (OSError, SyntaxError):  # still being written
                time.sleep(0.05)
        return picture(path)


# --- what is on screen --------------------------------------------------------

def picture(path):
    """A screenshot as a 640x368 RGB image (the coordinate space used here)."""
    from PIL import Image
    with Image.open(path) as im:
        return im.convert("RGB").resize((640, 368))


def fingerprint(img):
    """A tiny greyscale version of a screen, for 'did it change' checks."""
    import numpy as np
    return np.asarray(img.convert("L").resize((64, 37)), dtype=np.float32)


def distance(fp_a, fp_b):
    """Mean absolute difference of two fingerprints, 0..255. Idle animation
    and particles stay under about 3; a new screen is usually over 10."""
    import numpy as np
    return float(np.abs(fp_a - fp_b).mean())


def box_stats(img, x0, y0, x1, y1):
    """Mean R, G, B of a box and the spread between channels."""
    import numpy as np
    a = np.asarray(img.crop((x0, y0, x1, y1)), dtype=np.float32).reshape(-1, 3).mean(0)
    return a, float(a.max() - a.min())
