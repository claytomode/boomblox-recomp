#!/usr/bin/env python3
"""Boot the game headless with tools/test/guestcall_mod installed and check that mods
can call game functions (ModernGekkoModHostApi::call_guest, host ABI 3).

    build/venv/bin/python tools/test/guestcall_test.py

Builds the test mod, copies it into a fresh test user folder next to the
pull-back throw mod, runs the game with the Null renderer until the mod prints
"[guestcall] done N/M" (about 300 game ticks after boot), and exits non-zero unless
every check passed. Needs tools/setup.sh to have run. Takes about half a minute.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import GAME_DIR, RUNNER, ROOT, TEMPLATE, find_module, fresh_user_dir  # noqa: E402

MG = os.path.join(ROOT, "third_party", "ModernGekko-Template", "lib", "ModernGekko")
SRC = os.path.join(ROOT, "tools", "test", "guestcall_mod")
OUT = os.path.join(ROOT, "build", "test", "guestcall_mod")


def build_mod():
    if not os.path.exists(os.path.join(OUT, "build.ninja")):
        subprocess.run(["cmake", "-S", SRC, "-B", OUT, "-G", "Ninja",
                        "-DCMAKE_BUILD_TYPE=Release", "-DMODERNGEKKO_SOURCE_DIR=" + MG],
                       check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", OUT], check=True, stdout=subprocess.DEVNULL)
    return os.path.join(OUT, "guestcall_test.mgm")


def main():
    mgm = build_mod()
    work = tempfile.mkdtemp(prefix="guestcall-")
    user = os.path.join(work, "user")
    fresh_user_dir(TEMPLATE, user)
    shutil.copytree(mgm, os.path.join(user, "Mods", "guestcall_test.mgm"))
    log_path = os.path.join(work, "game.log")
    env = dict(os.environ, BOOMBLOX_GAME_DIR=GAME_DIR, BOOMBLOX_PULL_FIXED="0.75")
    with open(log_path, "w") as log:
        proc = subprocess.Popen(
            [RUNNER, "--game", GAME_DIR, "--module", find_module(), "--user-dir", user,
             "--graphics", "Null", "--mute"],
            stdout=log, stderr=subprocess.STDOUT, env=env, start_new_session=True)
    done = None
    try:
        deadline = time.time() + 180
        while time.time() < deadline and proc.poll() is None:
            text = open(log_path, errors="replace").read()
            done = re.search(r"\[guestcall\] done (\d+)/(\d+)", text)
            if done:
                break
            time.sleep(0.5)
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(10)
            except subprocess.TimeoutExpired:
                proc.kill()
    text = open(log_path, errors="replace").read()
    for line in text.splitlines():
        if "[guestcall]" in line or "guest call" in line:
            print(line)
    if not done:
        print("no result; log tail:\n" + "\n".join(text.splitlines()[-30:]))
        return 1
    ok = done.group(1) == done.group(2)
    print("OK" if ok else "FAILED", "(log: %s)" % log_path)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
