"""Shared setup for tests/: puts tools/re on the import path and finds the
ModernGekko headers the C tests compile against."""
import os
import pathlib
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "re"))


def need(ok, reason, module=False):
    """Skip when a tool or header is missing, or fail instead when
    BOOMBLOX_TESTS_REQUIRE_ALL=1 (set in CI, so nothing passes by skipping)."""
    if ok:
        return
    if os.environ.get("BOOMBLOX_TESTS_REQUIRE_ALL") == "1":
        pytest.fail(reason + " (BOOMBLOX_TESTS_REQUIRE_ALL=1)", pytrace=False)
    pytest.skip(reason, allow_module_level=module)


@pytest.fixture(scope="session")
def root():
    return ROOT


@pytest.fixture(scope="session")
def moderngekko_include():
    """Folder holding moderngekko/mod_abi.h: $MODERNGEKKO_INCLUDE, else the
    checkout tools/setup.sh makes. CI fetches just the headers."""
    env = os.environ.get("MODERNGEKKO_INCLUDE")
    cand = pathlib.Path(env) if env else \
        ROOT / "third_party/ModernGekko-Template/lib/ModernGekko/include"
    need((cand / "moderngekko" / "mod_abi.h").is_file(),
         f"ModernGekko headers not found at {cand} (set MODERNGEKKO_INCLUDE)")
    return cand
