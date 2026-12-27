#!/bin/sh
# Host tests. Builds against the simulator's shims, since the logic
# under test does not touch the display.
set -e
cd "$(dirname "$0")/../.."
c++ -std=c++17 -O1 -w -I tools/sim/shim -I . -DBOARD_HAS_PSRAM \
    tools/test/test.cpp -o tools/test/test
./tools/test/test
