#!/bin/bash
# build.sh [BOARD] [cmake options...]: one image into ./build/fw
#   BOARD: M1 M2 NA NB FZ FN Z0 OP AF OL PB C2 (default M2)
#   e.g. ./build.sh M2 -DFRANK_VIDEO_OUT=vga
#        ./build.sh Z0 -DFRANK_CONSOLE=usb
cd "$(dirname "$0")"
BOARD=${1:-M2}
[ $# -gt 0 ] && shift
rm -rf build/fw
cmake -S . -B build/fw -DFRANK_BOARD="$BOARD" -DCMAKE_BUILD_TYPE=Release "$@" && cmake --build build/fw -j8
