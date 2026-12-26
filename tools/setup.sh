#!/usr/bin/env bash
# Sets up the recompilation toolchain and extracts your own disc dump.
#
#   tools/setup.sh path/to/BoomBlox.rvz
#
# Needs: Homebrew (macOS), Rust's cargo (for nodtool), Xcode command line tools.
# Everything fetched or generated lands in third_party/, orig/ and build/,
# all of which are git-ignored.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DISC="${1:-}"
TEMPLATE="$ROOT/third_party/ModernGekko-Template"

if [ "$(uname)" = "Darwin" ]; then
    brew install cmake ninja pkg-config molten-vk
fi
command -v nodtool >/dev/null || cargo install nodtool

# 1. Extract the data partition from your disc (RVZ, ISO, WBFS, ...).
if [ ! -f "$ROOT/orig/extracted/sys/main.dol" ]; then
    if [ -z "$DISC" ]; then
        echo "usage: $0 path/to/your-disc.{rvz,iso,wbfs}" >&2
        exit 1
    fi
    nodtool extract -q "$DISC" "$ROOT/orig/extracted"
fi
cp "$ROOT/orig/extracted/sys/main.dol" "$ROOT/orig/main.dol"

# 2. DolRecomp + ModernGekko (Dolphin-derived runtime), via their template.
mkdir -p "$ROOT/third_party"
if [ ! -d "$TEMPLATE" ]; then
    git clone --depth 1 https://github.com/ExpansionPak/ModernGekko-Template "$TEMPLATE"
fi
git -C "$TEMPLATE" submodule update --init --recursive --depth 1

# Local fixes to upstream code, applied to both DolRecomp copies (the
# template's own and the one ModernGekko vendors). Skipped if already applied.
for dir in "$TEMPLATE/lib/DolRecomp" "$TEMPLATE/lib/ModernGekko/vendor/dolphin/DolRecomp"; do
    for p in "$ROOT"/patches/dolrecomp-*.patch; do
        if patch -p1 --forward --dry-run --silent -d "$dir" < "$p" >/dev/null 2>&1; then
            patch -p1 --forward --silent -d "$dir" < "$p"
        fi
    done
done

# ModernGekko's runtime (vendor/dolphin) patches.
for p in "$ROOT"/patches/moderngekko-*.patch; do
    dir="$TEMPLATE/lib/ModernGekko/vendor/dolphin"
    if patch -p1 --forward --dry-run --silent -d "$dir" < "$p" >/dev/null 2>&1; then
        patch -p1 --forward --silent -d "$dir" < "$p"
    fi
done

# ModernGekko's own sources (mod loader, ABI headers).
for p in "$ROOT"/patches/runner-*.patch; do
    dir="$TEMPLATE/lib/ModernGekko"
    if patch -p1 --forward --dry-run --silent -d "$dir" < "$p" >/dev/null 2>&1; then
        patch -p1 --forward --silent -d "$dir" < "$p"
    fi
done

# Build Dolphin with its bundled libraries. Through pkg-config it would pick
# up Homebrew's lz4 and zstd (installed with llvm), link the runner against
# them, and fail to reconfigure ("The selection for lz4 changed") whenever
# they are installed or removed later. A build configured that way is reset.
MG_CACHE="$TEMPLATE/lib/ModernGekko/build/CMakeCache.txt"
if grep -Eqs '^(lz4|ZSTD)_TYPE:INTERNAL=System' "$MG_CACHE"; then
    rm "$MG_CACHE"
fi
PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=/var/empty make -C "$TEMPLATE" tools
"$ROOT/tools/build-mods.sh"

# The template looks for games under extracted/<slug>/; point it at ours.
mkdir -p "$TEMPLATE/extracted"
ln -sfn "$ROOT/orig/extracted" "$TEMPLATE/extracted/BoomBlox"

echo "Setup done. Run the game with: tools/run.sh"
