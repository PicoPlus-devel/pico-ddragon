#!/usr/bin/env bash
# Build the host harnesses:
#   hosttest/dd_host     - the Double Dragon core (CPUs, sound board, video, ROM loader)
#   hosttest/zex_host    - the Z80 core on the ZEXDOC/ZEXALL instruction tests
#
# The core in ddragon/ has no Pico dependencies; this compiles it for Linux
# with ASan. Drop -fsanitize=address (and use -O2) for timing measurements:
#   OPT="-O2" hosttest/build.sh
# With SDL2 installed (libsdl2-dev), dd_host also gets live mode (--live,
# hosttest/host_sdl.c): a window, sound and the keyboard.
set -euo pipefail
cd "$(dirname "$0")/.."

SDL=()
if pkg-config --exists sdl2 2>/dev/null; then
  SDL=(-DHOST_SDL=1 $(pkg-config --cflags sdl2))
  SDL_LIBS=$(pkg-config --libs sdl2)
  echo "SDL2 $(pkg-config --modversion sdl2) found: dd_host with live mode (--live)"
else
  SDL_LIBS=
  echo "SDL2 not found: dd_host without live mode (install libsdl2-dev for --live)"
fi

OPT=${OPT:--O1 -g -fsanitize=address -fno-omit-frame-pointer}
COMMON=(
  $OPT -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
  -D_DEFAULT_SOURCE ${DEFS:-}
  -I ddragon -I third_party/miniz -I pico_shared
  -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_DEFLATE_APIS
  -DMINIZ_NO_ZLIB_APIS -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES
)
CFLAGS=("${COMMON[@]}" -std=c11)
CXXFLAGS=("${COMMON[@]}" -std=c++17 -fno-exceptions -fno-rtti -Wno-unused-label -Wno-implicit-fallthrough)

C_SRC=(
  ddragon/z80.c
  ddragon/dd_sets.c
  ddragon/dd_load.c
  ddragon/dd_video.c
  ddragon/dd_input.c
  ddragon/ym2151.c
  ddragon/msm5205.c
  ddragon/oki6295.c
  ddragon/romload.c
  ddragon/dd_flash.c
  pico_shared/flashstore_core.c
  third_party/miniz/miniz.c
)
CXX_SRC=(
  ddragon/dd.cpp
  ddragon/dd_sound.cpp
  ddragon/cpu/m6809.cpp
  ddragon/cpu/hd63701.cpp
)

mkdir -p hosttest/obj
OBJS=()
for f in "${C_SRC[@]}"; do
  o="hosttest/obj/$(basename "$f" .c).o"
  gcc "${CFLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
for f in "${CXX_SRC[@]}"; do
  o="hosttest/obj/$(basename "$f" .cpp).o"
  g++ "${CXXFLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/dd_host.c -o hosttest/obj/dd_host.o
HOSTOBJ=(hosttest/obj/dd_host.o)
if [ ${#SDL[@]} -gt 0 ]; then
  gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/host_sdl.c -o hosttest/obj/host_sdl.o
  HOSTOBJ+=(hosttest/obj/host_sdl.o)
fi
g++ "${CXXFLAGS[@]}" "${HOSTOBJ[@]}" "${OBJS[@]}" $SDL_LIBS -lm -o hosttest/dd_host
gcc "${CFLAGS[@]}" -I hosttest hosttest/zex_host.c ddragon/z80.c -o hosttest/zex_host
echo "built hosttest/dd_host and zex_host"
