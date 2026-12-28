#!/usr/bin/env bash
# Build the mods in mods/ and install them into runtime/user/Mods, where the
# runner loads them. Called by setup.sh and run.sh; a no-op when up to date.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MG="$ROOT/third_party/ModernGekko-Template/lib/ModernGekko"
mkdir -p "$ROOT/runtime/user/Mods"
for dir in "$ROOT"/mods/*/; do
    [ -f "$dir/CMakeLists.txt" ] || continue   # mods/sdk is headers only
    name="$(basename "$dir")"
    out="$ROOT/build/mods/$name"
    [ -f "$out/build.ninja" ] || cmake -S "$dir" -B "$out" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DMODERNGEKKO_SOURCE_DIR="$MG" >/dev/null
    cmake --build "$out" >/dev/null
    for mgm in "$out"/*.mgm; do
        rm -rf "$ROOT/runtime/user/Mods/$(basename "$mgm")"
        cp -R "$mgm" "$ROOT/runtime/user/Mods/"
    done
done
