#!/usr/bin/env bash
# Run the throw tests (test_throw.py) with tools/test/heldport_mod installed: the
# game's ThrowProjectileTool::OnActivateHeld replaced by a port of the byte-matched
# decomp that calls the game's own functions through the guest-call API.
#
#   tools/test/heldport_test.sh          # extra pytest options pass through
#
# Passes when every throw test passes and the port ran with no failed guest call.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MG="$ROOT/third_party/ModernGekko-Template/lib/ModernGekko"
OUT="$ROOT/build/test/heldport_mod"
[ -f "$OUT/build.ninja" ] || cmake -S "$ROOT/tools/test/heldport_mod" -B "$OUT" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DMODERNGEKKO_SOURCE_DIR="$MG" >/dev/null
cmake --build "$OUT" >/dev/null
"$ROOT/tools/build-mods.sh"
export TEST_RUN_DIR="$ROOT/build/test-results/heldport-$(date +%Y%m%d-%H%M%S)"
status=0
BOOMBLOX_TEST_EXTRA_MODS="$OUT/heldport_test.mgm" "$ROOT/tools/test/run.sh" test_throw.py "$@" \
    || status=$?
logs=$(grep -rhs "\[heldport\]" "$TEST_RUN_DIR" || true)
echo "$logs" | tail -3
if ! echo "$logs" | grep -q "OnActivateHeld ran"; then
    echo "FAIL: the port never ran (look for game.log under $TEST_RUN_DIR)"
    exit 1
fi
if echo "$logs" | grep -E "ran [0-9]+ times, [1-9][0-9]* with a failed call" >/dev/null; then
    echo "FAIL: a guest call failed inside the port"
    exit 1
fi
exit $status
