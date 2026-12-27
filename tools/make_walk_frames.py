#!/usr/bin/env python3
"""
Turn the standing happy frames into a four-beat walk cycle.

    python3 tools/make_walk_frames.py

Writes churpi/generated/idle_happy/. The source poses are reused in
order, so the tail flick the artwork already has keeps happening
underneath the footsteps.
"""
import glob
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import legs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "churpi", "happy")
OUT = os.path.join(ROOT, "churpi", "generated", "idle_happy")


def main():
    frames = [Image.open(p).convert("RGBA") for p in sorted(glob.glob(f"{SRC}/*.png"))]
    if not frames:
        sys.exit(f"no PNGs in {SRC}")

    runs, _ = legs.leg_groups(frames[0])
    print(f"legs found at {runs}, split row {legs._leg_split(frames[0])}")

    os.makedirs(OUT, exist_ok=True)
    for i, im in enumerate(legs.walk_cycle(frames)):
        im.save(os.path.join(OUT, f"idle_happy-{i:02d}.png"))
    print(f"wrote 4 frames to {OUT}")


if __name__ == "__main__":
    main()
