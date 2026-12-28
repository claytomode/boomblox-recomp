"""Shared setup for tests/: puts tools/re on the import path and finds the
ModernGekko headers the C tests compile against."""
import os
import pathlib
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "re"))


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
    if not (cand / "moderngekko" / "mod_abi.h").is_file():
        pytest.skip(f"ModernGekko headers not found at {cand} (set MODERNGEKKO_INCLUDE)")
    return cand
