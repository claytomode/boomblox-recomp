#!/usr/bin/env bash
# tools-smoke.sh: boot a hidden, muted test copy, enter the unlock cheats and
# try the beam tools, the bomb balls and the Color Wheel with pad input only
# (pointer, A, B), each against a control run that only aims.
#
#   tools/test/tools-smoke.sh            # boot, run everything, stop the game
#   tools/test/tools-smoke.sh --attach   # use a test copy that is already running
#   PHASES="cheats editor beams" tools/test/tools-smoke.sh
#
# Phases (each saves a state that later phases load, so they can be rerun):
#   cheats     title -> "Pandoras Blox" + "Tool Pool" -> smoke_cheats.sav (main menu)
#   editor     main menu -> Create -> first scene, a block cluster -> smoke_editor.sav
#   beams      Laser, Laser Hose, Ghost Gun in editor Play mode
#   bombs      Explore -> Bomb Blox -> "Bomb Push 2": Bomb ball, then Heavy and
#              Super (nuke) Bomb via + Edit -> Choose Toy
#   colorwheel Party -> Competitive -> Grab -> Dismantle -> "Apprentice", 2 players
#
# Output: screenshots and save states in build/shots/smoke, and a table of
# "changed %" scores (tool run vs control run, inside a box around the
# target). Look at the *_ctrl.png / *_tool.png pairs: the score is a hint,
# not a verdict.
#
# Assumptions: macOS, the recompiled module built by tools/setup.sh, the
# game extracted in orig/extracted, MoltenVK from Homebrew, and a test user
# folder (build/testuser by default) whose save has a profile in the first
# slot and has seen the Create intro. The runner is started with --mute and
# hidden with System Events; it never takes focus from your work, but macOS
# may ask once to let the terminal control System Events.
# Never point USER_DIR at runtime/user.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/tools/test"
export AUTO="${AUTO:-$ROOT/build/auto-smoke}"
export SHOTS="${SHOTS:-$ROOT/build/shots/smoke}"
USER_DIR="${USER_DIR:-$ROOT/build/testuser}"
PHASES="${PHASES:-cheats editor beams bombs colorwheel}"
ATTACH=0
[ "${1:-}" = "--attach" ] && ATTACH=1

case "$USER_DIR" in
    "$ROOT/runtime/user"*) echo "refusing to use runtime/user as the test user folder" >&2; exit 1;;
esac

# shellcheck source=lib.sh
source "$HERE/lib.sh"
mkdir -p "$AUTO/commands" "$SHOTS" "$ROOT/build/logs"
PTR="wii_ir_x=0 wii_ir_y=0.5"
RESULTS=()

log() { printf '[smoke] %s\n' "$*"; }
result() { RESULTS+=("$(printf '%-12s %-26s %s' "$1" "$2" "$3")"); log "$1: $2 $3"; }

# --- boot / stop ------------------------------------------------------------

PID=""
boot() {
    local runner module mvk
    runner="$ROOT/third_party/ModernGekko-Template/lib/ModernGekko/build/moderngekko-run"
    module="$(ls -d "$ROOT"/third_party/ModernGekko-Template/build/modules/RBKE69/*/gRBKE69_recomp.dylib | head -1)"
    mvk="$(brew --prefix 2>/dev/null)/lib/libMoltenVK.dylib"
    rm -f "$AUTO"/commands/* "$AUTO/status.txt"
    # A fixed throw strength makes ball throws repeatable (0.75 = Perfect).
    BOOMBLOX_PULL_FIXED="${BOOMBLOX_PULL_FIXED:-0.75}" BOOMBLOX_PULL_LOG=1 \
    BOOMBLOX_GAME_DIR="$ROOT/orig/extracted" LIBVULKAN_PATH="$mvk" \
        nohup "$runner" --game "$ROOT/orig/extracted" --module "$module" \
        --user-dir "$USER_DIR" --automation-dir "$AUTO" --graphics Vulkan --mute \
        > "$ROOT/build/logs/smoke.log" 2>&1 &
    PID=$!
    echo "$PID" > "$AUTO/pid"
    log "booting test copy (pid $PID)"
    local i v
    for i in $(seq 1 60); do
        osascript -e "tell application \"System Events\" to set visible of (first process whose unix id is $PID) to false" >/dev/null 2>&1 &&
            v=$(osascript -e "tell application \"System Events\" to get visible of (first process whose unix id is $PID)" 2>/dev/null) &&
            [ "$v" = false ] && break
        sleep 0.25
    done
    for i in $(seq 1 120); do
        grep -q '^booted=1' "$AUTO/status.txt" 2>/dev/null && break
        sleep 0.5
    done
}

stop() {
    [ -n "$PID" ] || return 0
    log "stopping test copy"
    kill "$PID" 2>/dev/null || true
    while kill -0 "$PID" 2>/dev/null; do sleep 0.5; done
}
trap stop EXIT

frames() {
    local f
    f=$(sed -n 's/^frame_count=//p' "$AUTO/status.txt" 2>/dev/null)
    echo "${f:-0}"
}

# --- helpers ----------------------------------------------------------------

# keyboard_up: the cheat keyboard's grey frame fills the left edge.
keyboard_up() {
    shot _kb
    local r g b spread
    read -r r g b spread < <(python3 "$HERE/imgstat.py" "$SHOTS/_kb.png" 80 40 110 330)
    [ "$spread" -lt 10 ] && [ "$r" -gt 160 ]
}

cheat() {
    local code=$1 try
    for try in 1 2 3 4 5 6 7 8; do
        local d
        for d in up right down left; do press "wii_dpad_$d" 0.15; sleep 0.25; done
        sleep 1.5
        if keyboard_up; then
            kb_text "$code"; sleep 0.3; kb OK; sleep 2
            shot "cheat_${code// /_}"
            click 320 190 1.5   # the message box's Ok
            return 0
        fi
        # Not on the title screen yet (boot, or the attract demo): A leaves
        # the demo; wait and try again.
        press wii_a 0.2; sleep 3
    done
    echo "cheat keyboard never opened" >&2
    return 1
}

# compare NAME STATE TOOL_CMD WAIT BOX...: control run (aim only) and tool run
# from the same save state, both shot WAIT seconds after the start.
compare() {
    local name=$1 state=$2 cmd=$3 wait=$4; shift 4
    load "$state"; sleep 0.3; eval "${cmd%%;*}"; sleep "$wait"; shot "${name}_ctrl"
    load "$state"; sleep 0.3; eval "$cmd"; sleep "$wait"; shot "${name}_tool"
    local score
    score=$(python3 "$HERE/imgdiff.py" "$SHOTS/${name}_ctrl.png" "$SHOTS/${name}_tool.png" "$@")
    result "$name" "changed ${score}%" "(${name}_ctrl.png vs ${name}_tool.png)"
}

# pick_toy PAGE GX GY NAME: from an editor state with the toy box open, open
# Choose Toy, turn to PAGE, pick the toy at GX GY, press Play, start.
pick_toy() {
    local page=$1 gx=$2 gy=$3 name=$4 i
    click 75 170 2.5                       # Choose Toy (the sphere icon)
    for ((i = 1; i < page; i++)); do click 450 300 1.2; done
    click "$gx" "$gy" 1.5
    shot "${name}_editor"
    click 349 62 6                         # Play
    press wii_a 0.2                        # level card: A Play
    aim 320 200; sleep 5
    save "smoke_${name}"
    shot "${name}_start"
}

# --- phases -----------------------------------------------------------------

phase_cheats() {
    log "cheats"
    # The title screen shows after the health screen, intro movie and logos.
    while [ "$(frames)" -lt 2000 ]; do sleep 1; done
    cheat "pandoras blox"
    cheat "tool pool"
    pad wii_a=1 wii_b=1; sleep 0.3; clear_pad; sleep 3   # A+B: profile select
    click 175 125 4                                      # first profile
    shot main_menu
    save smoke_cheats
}

phase_editor() {
    log "editor"
    load smoke_cheats; sleep 1
    click 443 120 4        # Create
    click 320 185 4        # Create a level
    click 200 120 6        # first scene
    press wii_a 0.2; sleep 3
    click 75 114 2.5       # Choose Blox
    click 228 225 2        # plain block
    # Blocks 40 px apart so a click never lands on (and stacks onto) the last one.
    local x
    for x in 275 315 355; do click "$x" 305 1.2; done
    for x in 295 335; do click "$x" 285 1.2; done
    shot editor
    save smoke_editor
}

phase_beams() {
    log "beams"
    local box="200 230 440 368" fire='aim 315 290; sleep 0.3; hold 315 290 2.5'
    load smoke_editor; sleep 1; pick_toy 1 265 200 laser
    compare laser smoke_laser "$fire" 2 $box
    load smoke_editor; sleep 1; pick_toy 3 265 200 laserhose
    compare laserhose smoke_laserhose "$fire" 2 $box
    load smoke_editor; sleep 1; pick_toy 3 178 200 ghostgun
    compare ghostgun smoke_ghostgun "$fire" 2 $box
}

phase_bombs() {
    log "bombs"
    local box="230 100 420 290"
    local throw='aim 330 165; sleep 0.3; hold 330 165 0.4'
    load smoke_cheats; sleep 1
    click 195 130 4        # PLAY
    click 315 120 4        # Explore
    click 440 130 4        # Bomb Blox
    save smoke_bombblox
    click 230 228 6        # Bomb Push 2
    press wii_a 0.2; aim 320 200; sleep 5
    save smoke_bomb
    shot bomb_start
    compare bomb smoke_bomb "$throw" 3 $box
    # Heavy and Super Bomb: + (Edit) on the same level, then Choose Toy.
    local toy
    for toy in "2 445 110 heavybomb" "2 178 200 superbomb"; do
        load smoke_bombblox; sleep 1
        aim 230 228; sleep 0.5; press wii_plus 0.2; sleep 8
        press wii_a 0.2; sleep 3                  # editor intro text
        # shellcheck disable=SC2086
        pick_toy $toy
        compare "${toy##* }" "smoke_${toy##* }" "$throw" 3 $box
    done
}

phase_colorwheel() {
    log "colorwheel"
    load smoke_cheats; sleep 1
    click 318 120 4        # Party
    click 200 195 4        # Competitive
    click 245 262 4        # Grab
    click 440 195 4        # Dismantle
    click 170 165 6        # Apprentice
    press wii_a 0.2; sleep 3
    click 227 165 4        # 2 players
    click 270 155 2        # join Player 2
    click 175 155 2        # join player 1
    click 320 295 6        # Play
    save smoke_colorwheel
    shot colorwheel_start
    compare colorwheel smoke_colorwheel 'aim 320 200; sleep 2; press wii_a 0.2' 4 240 200 400 368
}

# --- main -------------------------------------------------------------------

if [ $ATTACH = 0 ]; then
    if [ -e "$AUTO/pid" ] && kill -0 "$(cat "$AUTO/pid")" 2>/dev/null; then
        echo "a test copy is already running (pid $(cat "$AUTO/pid")); use --attach or stop it" >&2
        exit 1
    fi
    boot
fi
for p in $PHASES; do "phase_$p"; done

echo
echo "Results (changed % = pixels that differ between control and tool runs, inside the target box):"
printf '  %s\n' "${RESULTS[@]}"
echo "Screenshots and states: $SHOTS"
n=$(find "$AUTO/failed" -type f 2>/dev/null | wc -l | tr -d ' ')
[ "$n" = 0 ] || echo "warning: $n automation commands failed (see $AUTO/failed)"
