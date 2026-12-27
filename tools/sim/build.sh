#!/bin/sh
# Build and run the screen simulator, then convert the output to PNGs.
set -e
cd "$(dirname "$0")/../.."
mkdir -p tools/sim/out
c++ -std=c++17 -O1 -w \
    -I tools/sim/shim -I . -DBOARD_HAS_PSRAM \
    tools/sim/sim.cpp -o tools/sim/sim
./tools/sim/sim
python3 tools/sim/contact_sheet.py
