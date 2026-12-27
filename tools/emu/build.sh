#!/bin/sh
# Compile the emulator. run.sh builds and runs; watch.sh builds only.
set -e
cd "$(dirname "$0")/../.."
mkdir -p tools/emu/nvs
c++ -std=c++17 -O2 -w -DEMU_HOST=1 -DBOARD_HAS_PSRAM \
    $(sdl2-config --cflags) -I tools/sim/shim -I . \
    tools/emu/emu.cpp -o tools/emu/emu $(sdl2-config --libs)
