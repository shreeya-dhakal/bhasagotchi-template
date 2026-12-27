#!/bin/sh
# Build and run the device emulator. See tools/emu/emu.cpp for the keys.
set -e
cd "$(dirname "$0")/../.."
./tools/emu/build.sh
exec ./tools/emu/emu "$@"
