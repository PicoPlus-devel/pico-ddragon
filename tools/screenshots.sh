#!/usr/bin/env bash
# Makes the screenshots of the README (docs/screenshots/*.png) from your own
# ROM sets with the host harness:
#
#   hosttest/build.sh
#   tools/screenshots.sh <romroot>      # the folder with DDRAGON and DDRAGON2
#
# Each game runs its attract mode without input: the title, then the game
# playing itself.
#
# From pico-salamander's tools/screenshots.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
ROMROOT=${1:?usage: tools/screenshots.sh <romroot>}
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
mkdir -p docs/screenshots
run() { # <set> <frames> <dir> [options]
  local set=$1 frames=$2 dir=$3
  shift 3
  ./hosttest/dd_host "$ROMROOT" "$set" "$frames" 10 "$OUT/$dir" "$@" > /dev/null 2>&1
}
shot() { # <dir> <frame> <name>
  local f
  f=$(printf '%s/%s/frame_%05d' "$OUT" "$1" "$2")
  python3 hosttest/ppm2png.py "$f.ppm" > /dev/null
  mv "$f.png" "docs/screenshots/$3.png"
}
if run ddragon 1301 dd; then
  shot dd 400 ddragon-title
  shot dd 1000 ddragon-street
  shot dd 1200 ddragon-fight
  echo "docs/screenshots/ddragon-*.png written"
else
  echo "ddragon: no complete set under $ROMROOT, skipped"
fi
if run ddragon2 1301 dd2; then
  shot dd2 500 ddragon2-title
  shot dd2 1000 ddragon2-village
  shot dd2 1250 ddragon2-fight
  echo "docs/screenshots/ddragon2-*.png written"
else
  echo "ddragon2: no complete set under $ROMROOT, skipped"
fi
