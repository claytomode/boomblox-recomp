#!/usr/bin/env bash
# lib.sh: helpers for driving a hidden, muted test copy of the game through
# ModernGekko's automation folder. Source it; do not run it.
#
# Coordinates passed to click/hover/aim are pixels of the game image as
# `shot` saves it (640x368). The pointer is the Wii Remote IR position:
# (0,0) is near the bottom centre and y grows upward.
#
# Needed in the environment (tools-smoke.sh sets them):
#   AUTO   automation folder (commands/, status.txt, failed/)
#   SHOTS  folder for screenshots and save states

# Game pixels -> IR. Calibrated on menus for the default 1280x720-ish window;
# items sit about 10 px above the point the hand cursor's fingertip shows.
ir_of() {
    python3 -c "gx,gy=$1,$2; wx=25+gx*850/640; wy=20+gy*490/368; print(round((wx-450)/587,3), round((430-wy)/464,3))"
}

# Write one command file and wait until the runner has consumed it.
put() {
    [ -n "$AUTO" ] || { echo "AUTO is not set" >&2; return 1; }
    local f="$AUTO/commands/$(date +%s%N)-$RANDOM.txt" t="$AUTO/tmp-$RANDOM"
    printf "%s\n" "$@" > "$t"
    mv "$t" "$f"
    local n=0
    while [ -e "$f" ]; do
        sleep 0.02
        n=$((n + 1))
        if [ $n -gt 1500 ]; then echo "automation timeout: $*" >&2; return 1; fi
    done
}

pad()   { put command=pad port=0 "$@"; }          # pad wii_a=1 wii_ir_x=.. (fields persist)
clear_pad() { put command=clear_pad port=0; }
shot()  { put command=screenshot "path=$SHOTS/$1.png"; sleep 0.5; sips -Z 640 "$SHOTS/$1.png" >/dev/null 2>&1; }
save()  { put command=save_state "path=$SHOTS/$1.sav"; }
load()  { put command=load_state "path=$SHOTS/$1.sav"; }

# press FIELD [SECONDS]: hold a button with the pointer left where it is.
press() {
    # shellcheck disable=SC2086
    pad $PTR "$1=1"; sleep "${2:-0.2}"
    # shellcheck disable=SC2086
    pad $PTR
}

# aim GX GY: move the pointer (kept in $PTR for later pads).
aim() {
    local x y
    read -r x y < <(ir_of "$1" "$2")
    PTR="wii_ir_x=$x wii_ir_y=$y"
    # shellcheck disable=SC2086
    pad $PTR
}

# click GX GY [WAIT]: point, press A briefly, wait.
click() {
    aim "$1" "$2"; sleep 0.5
    # shellcheck disable=SC2086
    pad $PTR wii_a=1; sleep 0.15
    # shellcheck disable=SC2086
    pad $PTR; sleep "${3:-2}"
}

# hold GX GY SECONDS [BUTTON]: point and hold a button.
hold() {
    aim "$1" "$2"; sleep 0.3
    # shellcheck disable=SC2086
    pad $PTR "${4:-wii_a}=1"; sleep "$3"
    # shellcheck disable=SC2086
    pad $PTR
}

# kb KEY...: press keys on the cheat code keyboard (letters, SPACE, SHIFT, OK).
# The keyboard capitalises the first letter and the one after a space itself.
kb_pos() {
    case $1 in
        Q) echo 156 134;; W) echo 196 134;; E) echo 236 134;; R) echo 276 134;; T) echo 315 134;;
        Y) echo 355 134;; U) echo 395 134;; I) echo 435 134;; O) echo 475 134;; P) echo 516 134;;
        A) echo 166 174;; S) echo 206 174;; D) echo 246 174;; F) echo 287 174;; G) echo 327 174;;
        H) echo 367 174;; J) echo 407 174;; K) echo 447 174;; L) echo 487 174;;
        Z) echo 187 213;; X) echo 227 213;; C) echo 267 213;; V) echo 307 213;; B) echo 347 213;;
        N) echo 387 213;; M) echo 427 213;;
        SHIFT) echo 124 210;; SPACE) echo 286 251;; OK) echo 425 289;; BACK) echo 514 59;;
        *) echo "unknown key $1" >&2; return 1;;
    esac
}
kb() {
    local k gx gy
    for k in "$@"; do
        read -r gx gy < <(kb_pos "$k")
        aim "$gx" "$gy"; sleep 0.35
        # shellcheck disable=SC2086
        pad $PTR wii_a=1; sleep 0.15
        # shellcheck disable=SC2086
        pad $PTR; sleep 0.3
    done
}

# kb_text "Tool Pool": type a phrase (spaces become SPACE).
kb_text() {
    local s="$1" i c
    for ((i = 0; i < ${#s}; i++)); do
        c="${s:i:1}"
        if [ "$c" = " " ]; then kb SPACE; else kb "$(printf %s "$c" | tr '[:lower:]' '[:upper:]')"; fi
    done
}

# diff_score A.png B.png: mean per-pixel difference (0..255) on a 160 px
# thumbnail. A few points is noise (particles, idle animation); a moved
# object or a new effect is usually 5 or more.
diff_score() {
    python3 "$(dirname "${BASH_SOURCE[0]}")/imgdiff.py" "$1" "$2"
}
