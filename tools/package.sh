#!/usr/bin/env bash
# Builds a ready-to-play package from a finished setup: the runtime, the
# recompiled game module, the mods and the controller config, plus a launcher
# that extracts the player's own disc on first run. No game assets (textures,
# models, sounds, levels, fonts, text) and no disc image go in the package.
#
#   tools/package.sh [version]        # writes build/release/<name>.zip
#
# Run tools/setup.sh first.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TEMPLATE="$ROOT/third_party/ModernGekko-Template"
MG_BUILD="$TEMPLATE/lib/ModernGekko/build"
VERSION="${1:-$(git -C "$ROOT" describe --tags --always --dirty)}"
ARCH="$(uname -m)"
NAME="boomblox-recomp-$VERSION-macos-$ARCH"
OUT="$ROOT/build/release"
PKG="$OUT/$NAME/boomblox"

fail() { echo "error: $*" >&2; exit 1; }

[ "$(uname)" = "Darwin" ] || fail "packaging is macOS-only so far"
RUNNER="$MG_BUILD/moderngekko-run"
[ -x "$RUNNER" ] || fail "runtime not built; run tools/setup.sh first"
MODULES=("$TEMPLATE"/build/modules/RBKE69/*/gRBKE69_recomp.dylib)
[ -f "${MODULES[0]}" ] || fail "game module not built; run tools/setup.sh first"
[ ${#MODULES[@]} -eq 1 ] || fail "more than one game module in build/modules; remove stale ones"
MVK="$(brew --prefix molten-vk 2>/dev/null)"
[ -f "$MVK/lib/libMoltenVK.dylib" ] || fail "MoltenVK not found (brew install molten-vk)"
NODTOOL="$ROOT/third_party/bin/nodtool"
[ -x "$NODTOOL" ] || fail "nodtool not found; run tools/setup.sh first"

"$ROOT/tools/build-mods.sh"

rm -rf "$OUT/$NAME"
mkdir -p "$PKG/runtime/Contents/Resources" "$PKG/game-module" "$PKG/user/Config" \
    "$PKG/user/Mods" "$PKG/licenses"

# Runtime. Dolphin looks for its data at <executable dir>/Contents/Resources/Sys
# on macOS.
cp "$RUNNER" "$PKG/runtime/"
cp -R "$MG_BUILD/Sys" "$PKG/runtime/Contents/Resources/Sys"
cp "$MVK/lib/libMoltenVK.dylib" "$PKG/runtime/"
cp "$NODTOOL" "$PKG/runtime/"

# The recompiled game code: translated from main.dol, no assets.
cp "${MODULES[0]}" "$PKG/game-module/"
# Only the hash of main.dol, so the launcher can check the player's disc.
shasum -a 256 "$ROOT/orig/extracted/sys/main.dol" | cut -d' ' -f1 > "$PKG/game-module/main.dol.sha256"

# Mods and the mouse and keyboard controller profile.
cp -R "$ROOT"/runtime/user/Mods/*.mgm "$PKG/user/Mods/"
cp "$ROOT/runtime/user/Config/WiimoteNew.ini" "$PKG/user/Config/"

cp "$ROOT/tools/package/boomblox" "$PKG/boomblox"
chmod +x "$PKG/boomblox"
cp "$ROOT/tools/package/README.txt" "$PKG/README.txt"

# Licenses, and where the source for every binary lives (GPL-3.0).
cp "$ROOT/LICENSE" "$PKG/licenses/GPL-3.0.txt"
cp "$MVK/LICENSE" "$PKG/licenses/MoltenVK-Apache-2.0.txt"
{
    echo "boomblox-recomp $VERSION ($(git -C "$ROOT" rev-parse HEAD))"
    echo "Source: https://github.com/claytomode/boomblox-recomp"
    echo
    echo "Built from these upstream commits, with the patches in the repository's patches/ folder:"
    echo "  ModernGekko-Template $(git -C "$TEMPLATE" rev-parse HEAD)"
    git -C "$TEMPLATE" submodule status --recursive | grep -v Externals |
        awk '{print "  " $2 " " $1}' | tr -d '+-'
    echo
    echo "moderngekko-run, game-module: GPL-3.0-or-later (ModernGekko, Dolphin, DolRecomp)."
    echo "  Sources: https://github.com/ExpansionPak/ModernGekko-Template and its submodules."
    echo "libMoltenVK.dylib: Apache-2.0, MoltenVK $(brew list --versions molten-vk | awk '{print $2}'),"
    echo "  https://github.com/KhronosGroup/MoltenVK"
    echo "nodtool: MIT or Apache-2.0, $("$NODTOOL" --version | awk '{print $2}'), https://github.com/encounter/nod"
    echo "Mods (user/Mods): GPL-3.0, source in the repository's mods/ folder."
} > "$PKG/licenses/SOURCES.txt"

# Homebrew installs some files read-only; the launcher must be able to clear
# their quarantine attribute.
chmod -R u+w "$PKG"

# Keep the release folder free of anything from the disc.
if find "$PKG" \( -iname '*.dol' -o -iname '*.rpk' -o -iname '*.rvz' -o -iname '*.iso' \
        -o -iname '*.wbfs' -o -iname '*.loc' \) | grep -q .; then
    fail "a file from the disc found in the package"
fi

(cd "$OUT/$NAME" && ditto -c -k --keepParent boomblox "$OUT/$NAME.zip")
echo "Wrote $OUT/$NAME.zip ($(du -h "$OUT/$NAME.zip" | cut -f1))"
