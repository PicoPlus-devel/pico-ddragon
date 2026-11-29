#!/usr/bin/env bash
# Takes the pictures tools/mkartwork.py lays out from your own ROM sets (the
# sets are not part of this project, so neither are pictures of the games):
#
#   tools/capture_footage.sh <romroot> <outdir>
#
# <romroot> holds the folders DDRAGON and DDRAGON2 as on the SD card. The host
# harness runs both games' attract mode; each picture is a 320x240 PPM, the
# game at x 32-287. The frames were chosen with ddragon (World set 1) and
# ddragon2 (World); another version may show something else at the same
# frame. To change a part of the artwork, copy another frame over its name.
#
# From pico-salamander's tools/capture_footage.sh.
set -euo pipefail
cd "$(dirname "$0")/.."

[ $# -eq 2 ] || { sed -n 2,13p "$0"; exit 1; }
roms=$1
out=$2
work="$out/frames"
mkdir -p "$work"

[ -x hosttest/dd_host ] || hosttest/build.sh
run() { ./hosttest/dd_host "$roms" "$@" > /dev/null 2>&1; }
run ddragon 1301 10 "$work/dd"
run ddragon2 1301 10 "$work/dd2"

grab() { cp "$work/$1" "$out/$2.ppm"; echo "$1 -> $out/$2.ppm"; }
grab dd/frame_00400.ppm title       # theme 0 badge: the Double Dragon logo
grab dd2/frame_00500.ppm dd2-title  # theme 0 badge: the Double Dragon II logo
grab dd/frame_01000.ppm left        # theme 1: the street in front of the garage
grab dd2/frame_01000.ppm middle     # theme 1: the village
grab dd2/frame_01250.ppm right      # theme 1: the village, a fight
