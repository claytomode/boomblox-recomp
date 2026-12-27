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
#   colorwheel Party -> Competitive -> Grab -> Dismantle -> "Apprentice", 2 players:
#              stop the color cube with A, then grab a block and pull it out
#
# Verdicts come from the game's memory (tools/gamestate): each tool test
# checks that a level is running, then counts the physics bodies at rest that
# moved after using the tool, against a control run from the same save state
# that only aims. A tool passes when it moves at least MIN_MOVED more bodies
# than the control. Screenshots of both runs are kept in build/shots/smoke
# for a person to look at; the exit status is 1 if any test failed.
#
# Needs numpy (tools/setup.sh's build/venv has it, or set PY).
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
PY="${PY:-$ROOT/build/venv/bin/python}"
GS="$ROOT/tools/gamestate"
MIN_MOVED="${MIN_MOVED:-5}"
FAILED=0
ATTACH=0
[ "${1:-}" = "--attach" ] && ATTACH=1

case "$USER_DIR" in
    "$ROOT/runtime/user"*) echo "refusing to use runtime/user as the test user folder" >&2; exit 1;;
esac

# shellcheck source=lib.sh
source "$HERE/lib.sh"
mkdir -p "$AUTO/commands" "$SHOTS" "$ROOT/build/logs"
START_MARK="$AUTO/.smoke-start"; touch "$START_MARK"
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

# playing: a level is loaded and no level card or pause menu covers it.
playing() {
    [ "$("$PY" "$GS/gamestate.py" "$AUTO" playing)" = True ]
}

# has_tool NAME: the level has a tool of that name loaded ("Laser", "Bomb", ...).
has_tool() {
    "$PY" "$GS/gamestate.py" "$AUTO" tools | grep -qxF "$1"
}

# start_level: press A on the level card until the level is playing.
start_level() {
    local try
    for try in 1 2 3 4 5 6 7 8; do
        sleep 1.5
        playing && return 0
        press wii_a 0.2
    done
    echo "the level never started" >&2
    return 1
}

# run_moved STATE CMD WAIT: load STATE, mark the bodies at rest, run CMD, wait,
# print how many of them moved.
run_moved() {
    load "$1"; sleep 0.3
    playing || { echo "no level playing after loading $1" >&2; echo -1; return; }
    "$PY" "$GS/bodies.py" mark "$AUTO" "$SHOTS/_mark.npz" >/dev/null
    eval "$2"; sleep "$3"
    "$PY" "$GS/bodies.py" moved "$AUTO" "$SHOTS/_mark.npz"
}

# compare NAME STATE TOOL_CMD WAIT [TOOL_NAME]: control run (only the aim
# before the first ';') and tool run from the same save state. With
# TOOL_NAME, the level must also have that tool loaded.
compare() {
    local name=$1 state=$2 cmd=$3 wait=$4 want=${5:-} ctrl tool verdict=PASS note=""
    ctrl=$(run_moved "$state" "${cmd%%;*}" "$wait"); shot "${name}_ctrl"
    if [ -n "$want" ]; then
        if has_tool "$want"; then note=", tool \"$want\" loaded"
        else verdict=FAIL; note=", tool \"$want\" NOT loaded"; fi
    fi
    tool=$(run_moved "$state" "$cmd" "$wait"); shot "${name}_tool"
    if [ "$ctrl" -lt 0 ] || [ "$tool" -lt $((ctrl + MIN_MOVED)) ]; then verdict=FAIL; fi
    [ "$verdict" = PASS ] || FAILED=1
    result "$name" "$verdict" "bodies moved: control $ctrl, tool $tool$note"
}

# grab_pull GX GY: hold A on a block and drag the pointer down-left, then let go.
grab_pull() {
    local i x y
    aim "$1" "$2"; sleep 0.6
    # shellcheck disable=SC2086
    pad $PTR wii_a=1; sleep 0.4
    for i in 0 1 2 3 4 5 6 7 8 9; do
        read -r x y < <(ir_of $(($1 - 12 * i)) $(($2 + 4 * i)))
        pad wii_ir_x="$x" wii_ir_y="$y" wii_a=1; sleep 0.1
    done
    sleep 0.5
    aim $(($1 - 120)) $(($2 + 40))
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
    start_level                            # level card: A Play
    aim 320 200; sleep 4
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
    local fire='aim 315 290; sleep 0.3; hold 315 290 2.5'
    load smoke_editor; sleep 1; pick_toy 1 265 200 laser
    compare laser smoke_laser "$fire" 2 Laser
    load smoke_editor; sleep 1; pick_toy 3 265 200 laserhose
    compare laserhose smoke_laserhose "$fire" 2 "Laser Hose"
    load smoke_editor; sleep 1; pick_toy 3 178 200 ghostgun
    compare ghostgun smoke_ghostgun "$fire" 2 "Ghost Gun"
}

phase_bombs() {
    log "bombs"
    local throw='aim 330 165; sleep 0.3; hold 330 165 0.4'
    load smoke_cheats; sleep 1
    click 195 130 4        # PLAY
    click 315 120 4        # Explore
    click 440 130 4        # Bomb Blox
    save smoke_bombblox
    click 230 228 6        # Bomb Push 2
    start_level; aim 320 200; sleep 4
    save smoke_bomb
    shot bomb_start
    compare bomb smoke_bomb "$throw" 3 Bomb
    # Heavy and Super Bomb: + (Edit) on the same level, then Choose Toy.
    local toy
    for toy in "2 445 110 heavybomb Heavy Bomb" "2 178 200 superbomb Super Bomb"; do
        local page gx gy name want
        read -r page gx gy name want <<< "$toy"
        load smoke_bombblox; sleep 1
        aim 230 228; sleep 0.5; press wii_plus 0.2; sleep 8
        press wii_a 0.2; sleep 3                  # editor intro text
        pick_toy "$page" "$gx" "$gy" "$name"
        compare "$name" "smoke_$name" "$throw" 3 "$want"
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
    # The cube stops on a random colour: pull a red block, then a blue one.
    compare colorwheel smoke_colorwheel 'aim 320 200; sleep 2; press wii_a 0.2; sleep 2; grab_pull 250 215; sleep 1; grab_pull 285 215' 1.5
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
echo "Results (bodies at rest that moved, control run vs tool run, read from memory):"
[ ${#RESULTS[@]} = 0 ] || printf '  %s\n' "${RESULTS[@]}"
echo "Screenshots and states: $SHOTS"
n=$(find "$AUTO/failed" -type f -newer "$START_MARK" 2>/dev/null | wc -l | tr -d ' ')
[ "$n" = 0 ] || echo "warning: $n automation commands failed (see $AUTO/failed)"
exit $FAILED
