#!/usr/bin/env bash
# run.sh: run the game test suite in a hidden, muted test copy.
#
#   tools/test/run.sh                    # everything
#   tools/test/run.sh -k throw           # pytest options pass through
#   TEST_REBUILD=1 tools/test/run.sh     # rebuild the cached checkpoints
#   TEST_SKIP_PERF=1 tools/test/run.sh   # skip the speed check (busy Mac)
#
# Results, screenshots, logs and a JUnit report go to
# build/test-results/<date-time>/. Never touches runtime/user.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
PY="${PY:-$ROOT/build/venv/bin/python}"
if ! "$PY" -c "import pytest, numpy, PIL" 2>/dev/null; then
    echo "installing test dependencies into build/venv" >&2
    [ -x "$PY" ] || python3 -m venv "$ROOT/build/venv"
    "$PY" -m pip install -q pytest numpy pillow
fi
export TEST_RUN_DIR="${TEST_RUN_DIR:-$ROOT/build/test-results/$(date +%Y%m%d-%H%M%S)}"
mkdir -p "$TEST_RUN_DIR"
echo "results: $TEST_RUN_DIR"
cd "$ROOT/tools/test"
exec "$PY" -m pytest --junitxml="$TEST_RUN_DIR/junit.xml" "$@"
