#!/usr/bin/env python3
"""
Build the "playing" animation.

There is no playing artwork, and a new pose cannot be synthesised: a
pounce or a rear is anatomy that exists nowhere in the drawn frames.
A ball, though, is a circle - geometric rather than anatomical - so it
can be drawn here honestly and given to the cat to bat about.

So: your standing frames, the four-beat leg lift from legs.py, and a
ball arcing in front of her. The motion is the ball's; the cat supplies
the footwork she already has.

    python3 tools/make_play_frames.py

Writes churpi/generated/play/. Replace it the moment there is real
playing artwork - this is a stand-in that reads, not a drawing.
"""

import glob
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import legs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "churpi", "happy")
OUT = os.path.join(ROOT, "churpi", "generated", "play")

BALL_FILL = (255, 138, 101, 255)   # brand coral: reads against a grey cat
BALL_SHINE = (255, 205, 185, 255)
BALL_INK = (40, 30, 28, 255)
TRAIL = (255, 205, 185, 255)   # the ball's own highlight, used faintly
BALL_R = 5

# A bounce in front of her, where a batted ball would go. She faces
# right, so the arc sits to the right of her forepaws.
# Kept clear of the canvas edge: the ball is BALL_R+1 wide either side,
# so anything past x=57 loses a bite out of its right-hand side.
ARC = [(50, 52), (55, 43), (57, 51), (52, 46)]


def ball(im, cx, cy):
    """A circle with a one-pixel rim. A thicker rim at this size stops
    reading as a ball and starts reading as a cog."""
    for dy in range(-BALL_R, BALL_R + 1):
        for dx in range(-BALL_R, BALL_R + 1):
            d = dx * dx + dy * dy
            x, y = cx + dx, cy + dy
            if d > BALL_R * BALL_R or not (0 <= x < im.width and 0 <= y < im.height):
                continue
            if d > (BALL_R - 1) * (BALL_R - 1):
                im.putpixel((x, y), BALL_INK)
            elif dx + dy < -3:
                im.putpixel((x, y), BALL_SHINE)
            else:
                im.putpixel((x, y), BALL_FILL)


def diamond(im, cx, cy, r, colour):
    """A plain rhombus - the other shape that survives being four pixels
    across. Used as the trail, so the bounce has a direction."""
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if abs(dx) + abs(dy) > r:
                continue
            x, y = cx + dx, cy + dy
            if 0 <= x < im.width and 0 <= y < im.height:
                im.putpixel((x, y), colour)


def main():
    frames = [Image.open(p).convert("RGBA") for p in sorted(glob.glob(f"{SRC}/*.png"))]
    if not frames:
        sys.exit(f"no PNGs in {SRC}")

    posed = legs.walk_cycle(frames)       # feet move, so she is not sliding
    os.makedirs(OUT, exist_ok=True)

    for i, im in enumerate(posed):
        out = im.copy()

        # Where it came from, as two shrinking diamonds: the arc alone
        # is ambiguous between a bounce and a ball sitting still.
        prev = ARC[(i - 1) % len(ARC)]
        here = ARC[i % len(ARC)]
        for step, r in ((0.66, 2), (0.33, 1)):
            diamond(out,
                    int(here[0] + (prev[0] - here[0]) * step),
                    int(here[1] + (prev[1] - here[1]) * step),
                    r, TRAIL)

        ball(out, *here)
        out.save(os.path.join(OUT, f"play-{i:02d}.png"))

    print(f"wrote {len(posed)} frames to {OUT}")


if __name__ == "__main__":
    main()
