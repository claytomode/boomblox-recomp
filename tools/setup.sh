#!/usr/bin/env bash
# One-time setup: checks prerequisites, extracts your own disc dump, builds the
# recompilation toolchain and compiles the game. Safe to re-run; finished
# steps are skipped.
#
#   tools/setup.sh path/to/your-disc.{rvz,iso,wbfs}
#
# Needs: macOS with the Xcode command line tools and Homebrew.
# Everything fetched or generated lands in third_party/, orig/ and build/,
# all of which are git-ignored.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DISC="${1:-}"
TEMPLATE="$ROOT/third_party/ModernGekko-Template"
BIN="$ROOT/third_party/bin"
LOGS="$ROOT/build/logs"
GAME_ID="RBKE69" # Boom Blox, USA. The mods use this release's addresses.
NODTOOL_VERSION="v1.4.4"
STEPS=6

step() { printf '\n\033[1m[%s/%s] %s\033[0m\n' "$1" "$STEPS" "$2"; }
fail() { printf '\n\033[31merror:\033[0m %s\n' "$*" >&2; exit 1; }
elapsed() { printf '%dm%02ds' $((SECONDS / 60)) $((SECONDS % 60)); }

# Run a long command with its output saved to a log, and show the log's tail
# if it fails.
logged() {
    local log="$1"; shift
    if ! "$@" > "$log" 2>&1; then
        tail -n 30 "$log" >&2
        fail "step failed, full log: $log"
    fi
}

mkdir -p "$LOGS" "$BIN"

# --- 1. Prerequisites --------------------------------------------------------
step 1 "Checking prerequisites"
case "$(uname)" in
Darwin) ;;
*) fail "only macOS is supported so far. Windows and Linux support is planned." ;;
esac
xcode-select -p >/dev/null 2>&1 ||
    fail "the Xcode command line tools are missing. Install them with:
    xcode-select --install"
command -v brew >/dev/null ||
    fail "Homebrew is missing. Install it from https://brew.sh, then re-run this script."
command -v git >/dev/null || fail "git is missing (it comes with the Xcode command line tools)."

missing=()
for f in cmake ninja pkg-config molten-vk; do
    brew list --formula "$f" >/dev/null 2>&1 || missing+=("$f")
done
if [ ${#missing[@]} -gt 0 ]; then
    echo "Installing with Homebrew: ${missing[*]}"
    brew install "${missing[@]}"
fi

# nodtool reads Wii disc images. Use the pinned release binary so Rust is
# not needed.
NODTOOL="$BIN/nodtool"
if [ ! -x "$NODTOOL" ]; then
    case "$(uname -m)" in
    arm64) asset=nodtool-macos-arm64
           sum=141bc6dfeef6e88197fd75fcb85ee3c5ca64a8b9dcda895af44fbbda29726b78 ;;
    x86_64) asset=nodtool-macos-x86_64
            sum=d1869db4fd4d8c1aa6506bb3a2e2226413ec18889f7967bed7c94d4e4a637285 ;;
    *) fail "unsupported CPU: $(uname -m)" ;;
    esac
    echo "Downloading nodtool $NODTOOL_VERSION"
    curl -sSLf -o "$NODTOOL.tmp" \
        "https://github.com/encounter/nod/releases/download/$NODTOOL_VERSION/$asset"
    echo "$sum  $NODTOOL.tmp" | shasum -a 256 -c --status ||
        { rm -f "$NODTOOL.tmp"; fail "nodtool download failed its checksum"; }
    chmod +x "$NODTOOL.tmp"
    mv "$NODTOOL.tmp" "$NODTOOL"
fi
echo "OK"

# --- 2. Disc -----------------------------------------------------------------
step 2 "Extracting your disc"
if [ -f "$ROOT/orig/extracted/sys/main.dol" ]; then
    echo "Already extracted, skipping."
else
    [ -n "$DISC" ] || fail "no disc given. Usage:
    tools/setup.sh path/to/your-disc.{rvz,iso,wbfs}"
    [ -f "$DISC" ] || fail "disc file not found: $DISC"
    id="$("$NODTOOL" info "$DISC" 2>/dev/null | sed -n 's/^Game ID: //p' | head -1 || true)"
    [ -n "$id" ] || fail "could not read a Wii disc from: $DISC"
    if [ "$id" != "$GAME_ID" ]; then
        fail "this disc is $id, but only the USA release of Boom Blox ($GAME_ID) is supported so far."
    fi
    echo "Found Boom Blox ($id). Extracting, this takes about a minute."
    rm -rf "$ROOT/orig/extracted.tmp"
    "$NODTOOL" extract -q "$DISC" "$ROOT/orig/extracted.tmp"
    mv "$ROOT/orig/extracted.tmp" "$ROOT/orig/extracted"
fi
cp "$ROOT/orig/extracted/sys/main.dol" "$ROOT/orig/main.dol"
echo "OK"

# --- 3. Toolchain sources ----------------------------------------------------
step 3 "Fetching DolRecomp and ModernGekko"
if [ ! -d "$TEMPLATE" ]; then
    git clone -q --depth 1 https://github.com/ExpansionPak/ModernGekko-Template "$TEMPLATE"
fi
git -C "$TEMPLATE" submodule update -q --init --recursive --depth 1

# Local fixes to upstream code (see patches/README.md). Each is skipped if
# already applied.
apply_patches() {
    local dir="$1" p; shift
    for p in "$@"; do
        [ -f "$p" ] || continue
        if patch -p1 --forward --dry-run --silent -d "$dir" < "$p" >/dev/null 2>&1; then
            patch -p1 --forward --silent -d "$dir" < "$p"
        fi
    done
}
# DolRecomp: both copies, the template's own and the one ModernGekko vendors.
apply_patches "$TEMPLATE/lib/DolRecomp" "$ROOT"/patches/dolrecomp-*.patch
apply_patches "$TEMPLATE/lib/ModernGekko/vendor/dolphin/DolRecomp" "$ROOT"/patches/dolrecomp-*.patch
# ModernGekko's runtime (vendor/dolphin) and its own sources (mod loader, ABI).
apply_patches "$TEMPLATE/lib/ModernGekko/vendor/dolphin" "$ROOT"/patches/moderngekko-*.patch
apply_patches "$TEMPLATE/lib/ModernGekko" "$ROOT"/patches/runner-*.patch

# The template looks for games under extracted/<slug>/; point it at ours.
mkdir -p "$TEMPLATE/extracted"
ln -sfn "$ROOT/orig/extracted" "$TEMPLATE/extracted/BoomBlox"
echo "OK"

# --- 4. Toolchain build ------------------------------------------------------
step 4 "Building the toolchain (about 10-20 minutes the first time)"
echo "Log: $LOGS/setup-tools.log"
# Build Dolphin with its bundled libraries. Through pkg-config it would pick
# up Homebrew's lz4 and zstd (installed with llvm), link the runner against
# them, and fail to reconfigure ("The selection for lz4 changed") whenever
# they are installed or removed later. A build configured that way is reset.
MG_CACHE="$TEMPLATE/lib/ModernGekko/build/CMakeCache.txt"
if grep -Eqs '^(lz4|ZSTD)_TYPE:INTERNAL=System' "$MG_CACHE"; then
    rm "$MG_CACHE"
fi
logged "$LOGS/setup-tools.log" \
    env PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=/var/empty make -C "$TEMPLATE" tools
logged "$LOGS/setup-mods.log" "$ROOT/tools/build-mods.sh"
echo "OK ($(elapsed) so far)"

# --- 5. Game -----------------------------------------------------------------
step 5 "Recompiling the game (about 30 minutes the first time)"
echo "Log: $LOGS/setup-game.log"
# Cached by the DOL's hash: re-runs finish immediately.
(cd "$TEMPLATE" && logged "$LOGS/setup-game.log" \
    lib/ModernGekko/build/moderngekko-port build extracted/BoomBlox \
    --backend c --toolchain auto --output build/modules)
echo "OK ($(elapsed) so far)"

# --- 6. Done -----------------------------------------------------------------
step 6 "Done in $(elapsed)"
echo "Play with: tools/run.sh"
