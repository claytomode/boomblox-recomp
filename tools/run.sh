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
# The runner defaults to Vulkan. On macOS that needs MoltenVK
# (brew install molten-vk), which the runner only finds via LIBVULKAN_PATH.
# Vulkan holds 60 FPS where OpenGL dropped to 30-45, so it is the default
# when MoltenVK is installed. Choose with GRAPHICS=Vulkan|Metal|OGL.
if [ "$(uname)" = "Darwin" ]; then
    MVK="$(brew --prefix 2>/dev/null)/lib/libMoltenVK.dylib"
    if [ -f "$MVK" ]; then
        export LIBVULKAN_PATH="$MVK"
        GRAPHICS="${GRAPHICS:-Vulkan}"
    else
        GRAPHICS="${GRAPHICS:-OGL}"
    fi
else
    GRAPHICS="${GRAPHICS:-Vulkan}"
fi

# Call moderngekko-port directly rather than `make run`: make reconfigures
# the toolchain builds on every launch, which breaks when newly installed
# Homebrew libraries change what CMake detects. Rebuild with tools/setup.sh.
# GAME_DIR runs another copy of the disc files, such as one with a rebuilt
# Levels.rpk (docs/levels.md). Mods that read the game's own files (the
# meter's font) look there too. Made absolute here, before the cd below.
BOOMBLOX_GAME_DIR="$(CDPATH= cd -- "${GAME_DIR:-$ROOT/orig/extracted}" && pwd)"
export BOOMBLOX_GAME_DIR
"$ROOT/tools/build-mods.sh"
cd "$TEMPLATE"
exec lib/ModernGekko/build/moderngekko-port run "$BOOMBLOX_GAME_DIR" \
    --backend "${BACKEND:-c}" --toolchain auto --output build/modules -- \
    --user-dir "$ROOT/runtime/user" --graphics "$GRAPHICS" "$@"
