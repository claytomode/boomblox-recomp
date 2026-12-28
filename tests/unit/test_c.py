"""Build and run the C unit tests (tests/unit/c), and build the shipped mods.

They compile against mods/sdk, mods/pullback-throw and ModernGekko's
include/ folder (the moderngekko_include fixture in tests/conftest.py)."""
import os
import pathlib
import shutil
import subprocess

import pytest

from conftest import need

CC = os.environ.get("CC") or shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
WARN = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function"]


@pytest.mark.parametrize("name", ["test_pull", "test_sdk"])
def test_c(root, tmp_path, moderngekko_include, name):
    need(CC, "no C compiler")
    exe = tmp_path / name
    build = subprocess.run(
        [CC, *WARN, "-I", str(root / "tests/unit/c"), "-I", str(root / "mods/sdk"),
         "-I", str(root / "mods/pullback-throw"), "-I", str(moderngekko_include),
         str(root / "tests/unit/c" / f"{name}.c"), "-lm", "-o", str(exe)],
        capture_output=True, text=True)
    assert build.returncode == 0, build.stderr
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
    assert run.returncode == 0, run.stderr + run.stdout
    assert " 0 failed" in run.stdout


def mods(root):
    return sorted(p.parent.name for p in (root / "mods").glob("*/CMakeLists.txt"))


@pytest.mark.parametrize("mod", mods(pathlib.Path(__file__).resolve().parents[2]))
def test_mod_builds(root, tmp_path, moderngekko_include, mod):
    # Same configure as tools/build-mods.sh, with -Wall -Wextra as errors.
    need(shutil.which("cmake"), "no cmake")
    src = moderngekko_include.parent
    conf = subprocess.run(
        ["cmake", "-S", str(root / "mods" / mod), "-B", str(tmp_path), "-DCMAKE_BUILD_TYPE=Release",
         f"-DMODERNGEKKO_SOURCE_DIR={src}", "-DCMAKE_C_FLAGS=-Wall -Wextra -Werror"],
        capture_output=True, text=True)
    assert conf.returncode == 0, conf.stdout + conf.stderr
    build = subprocess.run(["cmake", "--build", str(tmp_path)], capture_output=True, text=True)
    assert build.returncode == 0, build.stdout + build.stderr
    libs = [p for p in tmp_path.rglob("mod.*") if p.suffix in (".dylib", ".so", ".dll")]
    assert libs, "no mod library was built"
