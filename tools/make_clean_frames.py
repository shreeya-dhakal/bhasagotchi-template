#!/usr/bin/env python3
"""
Build the "needs cleaning" idle from the hand-drawn flies artwork.

    python3 tools/make_clean_frames.py

Source: churpi/need-clean/, exported from Procreate as PNG FILES, which
writes one file per LAYER rather than one per frame. So the set is the
cat layer repeated and the fly layers on their own, all flattened onto
the old pale blue background with no alpha.

This separates them again: the background colour is keyed out, the cat
is composited with each fly layer in turn, and the four-beat leg lift
from legs.py is applied so the pet still walks. The flies alternate
between beats, which is what makes them buzz.

Writes churpi/generated/need_clean/.
"""

import glob
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import legs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "churpi", "need-clean")
OUT = os.path.join(ROOT, "churpi", "generated", "need_clean")

BG = (190, 230, 243)     # the pale blue baked into the export
TOL = 24                 # keying tolerance, for antialiased edges
SPARSE = 0.02            # a layer with less ink than this is flies, not cat


def dekey(im):
    """Background colour out, alpha in."""
    im = im.convert("RGBA")
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = im.getpixel((x, y))
            if a <= 8:
                continue
            if abs(r - BG[0]) <= TOL and abs(g - BG[1]) <= TOL and abs(b - BG[2]) <= TOL:
                continue
            out.putpixel((x, y), (r, g, b, 255))
    return out


def ink(im):
    return sum(1 for y in range(im.height) for x in range(im.width)
               if im.getpixel((x, y))[3] > 128)


def main():
    paths = sorted(glob.glob(os.path.join(SRC, "*.png")))
    if not paths:
        sys.exit(f"no PNGs in {SRC}")

    layers = [dekey(Image.open(p)) for p in paths]
    total = layers[0].width * layers[0].height

    body, flies = None, []
    for path, layer in zip(paths, layers):
        share = ink(layer) / total
        if share < SPARSE:
            flies.append(layer)
            print(f"  {os.path.basename(path):<22} flies  ({ink(layer)} px)")
        elif body is None:
            body = layer
            print(f"  {os.path.basename(path):<22} cat    ({ink(layer)} px)")
        else:
            print(f"  {os.path.basename(path):<22} duplicate cat, skipped")

    if body is None:
        sys.exit("no cat layer found")
    if not flies:
        sys.exit("no fly layers found")

    posed = []
    for f in flies:
        frame = body.copy()
        frame.alpha_composite(f)
        posed.append(frame)

    os.makedirs(OUT, exist_ok=True)
    for i, im in enumerate(legs.walk_cycle(posed)):
        im.save(os.path.join(OUT, f"need_clean-{i:02d}.png"))
    print(f"\nwrote 4 frames to {OUT} "
          f"({len(flies)} fly layer(s), alternating)")


if __name__ == "__main__":
    main()
