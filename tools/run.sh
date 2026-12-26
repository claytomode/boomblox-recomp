#!/usr/bin/env bash
# Recompiles main.dol (cached by DOL hash) and launches the game.
#
#   tools/run.sh                     # portable C backend
#   BACKEND=llvm tools/run.sh        # optimized LLVM backend (needs LLVM 19/20)
#   tools/run.sh --headless          # extra args go to moderngekko-run
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TEMPLATE="$ROOT/third_party/ModernGekko-Template"

# runtime/user holds the runner's config (controller bindings, settings),
# so nothing is written to ~/.local/share.
# The runner defaults to Vulkan, which macOS lacks without MoltenVK, so use
# OpenGL there. Override with GRAPHICS=Vulkan.
if [ "$(uname)" = "Darwin" ]; then GRAPHICS="${GRAPHICS:-OGL}"; else GRAPHICS="${GRAPHICS:-Vulkan}"; fi

make -C "$TEMPLATE" run GAME=BoomBlox BACKEND="${BACKEND:-c}" \
    RUN_ARGS="--user-dir $ROOT/runtime/user --graphics $GRAPHICS $*"
