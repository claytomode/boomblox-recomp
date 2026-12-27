"""pytest setup for the game tests: one hidden, muted test copy per session,
cached checkpoints, and a screenshot plus the end of the game log saved for
every failure. Run through tools/test/run.sh.

This file is part of boomblox-recomp, GPL-3.0-or-later.
"""

import os
import sys
import time

import pytest

sys.path.insert(0, os.path.dirname(__file__))

from harness import ROOT, Game, find_module  # noqa: E402
from route import Checkpoints  # noqa: E402


def pytest_configure(config):
    config.addinivalue_line("markers", "perf: depends on how busy this Mac is")


def _run_dir():
    d = os.environ.get("TEST_RUN_DIR") or os.path.join(
        ROOT, "build", "test-results", time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(d, exist_ok=True)
    return d


class Session:
    """The session's game. If it crashes, the next test gets a new one."""

    def __init__(self, run_dir):
        self.run_dir = run_dir
        self.ctl = os.path.join(run_dir, "pull-strength.txt")
        self.game = None
        self.starts = 0
        module_dir = os.path.basename(os.path.dirname(find_module()))
        self.cache = os.path.join(ROOT, "build", "test-cache", module_dir)
        self.cp = None

    def get(self):
        if self.game is None or not self.game.alive():
            if self.game is not None:
                self.game.stop()
            self.starts += 1
            self.set_strength(0.75)
            self.game = Game.start(
                os.path.join(self.run_dir, "game%d" % self.starts),
                env={"BOOMBLOX_PULL_CTL": self.ctl})
            if self.cp is None:
                self.cp = Checkpoints(self.game, self.cache,
                                      rebuild=os.environ.get("TEST_REBUILD") == "1")
            self.cp.g = self.game
        return self.game

    def set_strength(self, pct):
        with open(self.ctl, "w") as f:
            f.write("%.3f\n" % pct)

    def stop(self):
        if self.game is not None:
            self.game.stop()


@pytest.fixture(scope="session")
def session():
    s = Session(_run_dir())
    yield s
    s.stop()
    if s.cp is not None and s.cp.log:
        with open(os.path.join(s.run_dir, "route.log"), "w") as f:
            f.write("\n".join(s.cp.log) + "\n")


@pytest.fixture
def g(session, request):
    """The running game (restarted first if the last test crashed it)."""
    game = session.get()
    request.node._game = game
    return game


@pytest.fixture
def cp(session, g):
    return session.cp


@pytest.hookimpl(hookwrapper=True)
def pytest_runtest_makereport(item, call):
    outcome = yield
    rep = outcome.get_result()
    if rep.when != "call" or not rep.failed:
        return
    game = getattr(item, "_game", None)
    if game is None:
        return
    name = item.name.replace("/", "_").replace("[", "_").replace("]", "")
    if game.alive():
        try:
            path = game.shot("FAILED_" + name)
            rep.sections.append(("screenshot", path))
        except Exception as e:  # the failure may be the game itself
            rep.sections.append(("screenshot", "could not take one: %s" % e))
    rep.sections.append(("game log (end)", game.log_tail(40)))
