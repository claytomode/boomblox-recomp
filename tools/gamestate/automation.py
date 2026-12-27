"""Drive a running ModernGekko game through its automation folder.

The runner, started with --automation-dir DIR, polls DIR/commands/ for small
key=value files and writes DIR/status.txt. This module writes those files and
waits for each to be consumed. Python standard library only.

    from automation import Automation
    a = Automation("build/auto2")
    a.pad(wii_a=1); a.wait(0.2); a.clear()
    data = a.read(0x80000000, 0x20)         # bytes of guest memory
    a.save_state("build/shots/x.sav")

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import os
import struct
import tempfile
import time

MAX_READ = 16 * 1024 * 1024  # the runner's limit for one read_memory

# Wii memory: MEM1 (24 MB) and MEM2 (64 MB), as seen through cached addresses.
MEM1 = (0x80000000, 0x01800000)
MEM2 = (0x90000000, 0x04000000)


class AutomationError(RuntimeError):
    pass


class Automation:
    def __init__(self, directory, timeout=30.0):
        self.dir = os.path.abspath(directory)
        self.commands = os.path.join(self.dir, "commands")
        self.timeout = timeout
        os.makedirs(self.commands, exist_ok=True)

    # --- low level -------------------------------------------------------

    def send(self, command, **fields):
        """Send one command and wait until the runner has consumed it."""
        lines = ["command=" + command] + ["%s=%s" % kv for kv in fields.items()]
        # Write outside commands/ and rename in, so the runner never reads a
        # half-written file.
        fd, tmp = tempfile.mkstemp(dir=self.dir, suffix=".tmp")
        with os.fdopen(fd, "w") as f:
            f.write("\n".join(lines) + "\n")
        name = os.path.join(self.commands, "%d-%d.txt" % (time.time_ns(), os.getpid()))
        os.rename(tmp, name)
        deadline = time.time() + self.timeout
        while os.path.exists(name):
            if time.time() > deadline:
                raise AutomationError("runner did not consume %s (is the game running?)" % command)
            time.sleep(0.01)

    def status(self):
        """The runner's status.txt as a dict."""
        out = {}
        try:
            with open(os.path.join(self.dir, "status.txt")) as f:
                for line in f:
                    if "=" in line:
                        k, v = line.rstrip("\n").split("=", 1)
                        out[k] = v
        except FileNotFoundError:
            pass
        return out

    def frame(self):
        return int(self.status().get("frame_count", "0"))

    # --- input -------------------------------------------------------------

    def pad(self, port=0, **buttons):
        """Set Wii Remote input (wii_a=1, wii_ir_x=0.1, ...); it persists until changed."""
        self.send("pad", port=port, **buttons)

    def clear(self, port=0):
        self.send("clear_pad", port=port)

    def wait(self, seconds):
        time.sleep(seconds)

    def wait_frames(self, frames):
        """Wait until the game has advanced by this many frames."""
        target = self.frame() + frames
        deadline = time.time() + self.timeout
        while self.frame() < target:
            if time.time() > deadline:
                raise AutomationError("game stopped advancing")
            time.sleep(0.005)

    # --- states and pictures ----------------------------------------------

    def save_state(self, path):
        self.send("save_state", path=os.path.abspath(path))

    def load_state(self, path):
        self.send("load_state", path=os.path.abspath(path))

    def screenshot(self, path):
        path = os.path.abspath(path)
        self.send("screenshot", path=path)
        _wait_for_file(path, self.timeout)

    # --- memory ------------------------------------------------------------

    def read(self, address, size):
        """Read guest memory. Large reads are split into the runner's 16 MB limit.

        Only MEM1 and MEM2 can be read; anything else raises ValueError
        instead of waiting for a file the runner never writes."""
        if not valid(address, size):
            raise ValueError("0x%08X+0x%X is outside MEM1/MEM2" % (address, size))
        out = bytearray()
        while size > 0:
            n = min(size, MAX_READ)
            fd, path = tempfile.mkstemp(dir=self.dir, suffix=".bin")
            os.close(fd)
            os.unlink(path)
            self.send("read_memory", address="0x%08X" % address, size=n, path=path)
            _wait_for_file(path, self.timeout, size=n)
            with open(path, "rb") as f:
                out += f.read()
            os.unlink(path)
            address += n
            size -= n
        return bytes(out)

    def u32(self, address):
        return struct.unpack(">I", self.read(address, 4))[0]

    def u16(self, address):
        return struct.unpack(">H", self.read(address, 2))[0]

    def f32(self, address):
        return struct.unpack(">f", self.read(address, 4))[0]

    def chain(self, root, offsets):
        """Follow a pointer chain: p = u32(root); p = u32(p + off) for each
        offset. Returns the final pointer, or None at a null/invalid one."""
        p = self.u32(root)
        for off in offsets:
            if not valid(p + off, 4):
                return None
            p = self.u32(p + off)
        return p if valid(p, 1) else None

    def snapshot(self):
        """MEM1 and MEM2 as {base: bytes}."""
        return {base: self.read(base, size) for base, size in (MEM1, MEM2)}


def valid(address, size=1):
    """True if [address, address+size) lies inside MEM1 or MEM2."""
    for base, length in (MEM1, MEM2):
        if base <= address and address + size <= base + length:
            return True
    return False


def _wait_for_file(path, timeout, size=None):
    """Wait until the file reaches size bytes, or (size unknown) stops growing."""
    deadline = time.time() + timeout
    last = -1
    while True:
        try:
            n = os.path.getsize(path)
            if size is not None and n >= size:
                return
            if size is None and n > 0 and n == last:
                return
            last = n
        except FileNotFoundError:
            pass
        if time.time() > deadline:
            raise AutomationError("timed out waiting for " + path)
        time.sleep(0.01)
