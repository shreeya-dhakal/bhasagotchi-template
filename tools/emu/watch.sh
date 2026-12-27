#!/bin/sh
# Rebuild and relaunch the emulator whenever a source file changes, so
# editing words.h (or any screen) is a save-and-look loop rather than a
# stop, rebuild, restart, navigate loop.
#
#   ./tools/emu/watch.sh
#
# No fswatch needed: it polls mtimes once a second, which is plenty for
# a human typing.
cd "$(dirname "$0")/../.."
last=""
pid=""
while true; do
    now=$(ls -l *.h *.ino sprites/*.h tools/emu/emu.cpp 2>/dev/null | md5)
    if [ "$now" != "$last" ]; then
        last="$now"
        [ -n "$pid" ] && kill "$pid" 2>/dev/null
        printf '\n[watch] building...\n'
        if ./tools/emu/build.sh; then
            ./tools/emu/emu & pid=$!
        else
            printf '[watch] build failed — fix it and save again\n'
        fi
    fi
    sleep 1
done
