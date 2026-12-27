#!/usr/bin/env python3
"""
Build the four "needs something" idle animations from existing artwork.

The home-sad frames are the pet in a fed-up pose with a small battery icon
above its head; the battery is the only thing that moves. A battery reads
as "low energy" and nothing else, so using that one set for hunger and
cleanliness told the player the wrong thing.

This lifts the icons that already exist in the other sets - the food bowl
from food/, a sparkle from clean/ - strips the battery off the sad body,
and recombines them. Nothing is drawn here: every pixel is from Churpi.

    python3 tools/make_need_frames.py

Writes churpi/generated/need_<state>/*.png, which are ordinary PNGs you
can open, edit or replace. Then run gen_sprites.py over them.
"""

import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import legs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, "churpi")
OUT = os.path.join(ART, "generated")

SAD   = os.path.join(ART, "home-sad", "HomeSad-1.png")
HAPPY = os.path.join(ART, "happy", "Home_Happy-1.png")
FOOD  = os.path.join(ART, "food", "Food-1.png")
CLEAN = os.path.join(ART, "clean", "Clean-Frame1-2.png")

# Found by diffing each set against the happy frames.
BATTERY = (42, 8, 9, 4)     # x, y, w, h  - in home-sad
BOWL    = (51, 48, 9, 8)    # in food  - see rebuild_bowl()
SPARKLE = (43, 4, 5, 7)     # in clean

# The bowl's left side is hidden behind the cat's hind leg, so the pixels
# that survive a diff are only its right portion with a flat cut edge.
# Lifted out on its own that reads as half a bowl, so the missing side is
# rebuilt by mirroring. BOWL_AXIS is the column the shape is symmetric
# about: the centre of the food mound on the top row.
BOWL_AXIS = 54

ICON_BASE = 9               # icons rest on this line, just above the ears
BOB = (0, -1, 0, 1)         # per-frame vertical offset

# States that do not get a walk cycle.
STAYS_PUT = {"need_energy"}


def crop(path, box):
    x, y, w, h = box
    return Image.open(path).convert("RGBA").crop((x, y, x + w, y + h))


def rebuild_bowl():
    """Right half of the bowl, plus its mirror image, giving a whole one."""
    x, y, w, h = BOWL
    src = Image.open(FOOD).convert("RGBA")
    half_w = (x + w) - BOWL_AXIS
    right = src.crop((BOWL_AXIS, y, x + w, y + h))

    out = Image.new("RGBA", (half_w * 2, h), (0, 0, 0, 0))
    out.alpha_composite(right.transpose(Image.FLIP_LEFT_RIGHT), (0, 0))
    out.alpha_composite(right, (half_w, 0))
    return out


def sad_body():
    """The fed-up pose with the battery removed."""
    im = Image.open(SAD).convert("RGBA")
    x, y, w, h = BATTERY
    for yy in range(y - 1, y + h + 1):
        for xx in range(x - 1, x + w + 1):
            if 0 <= xx < im.width and 0 <= yy < im.height:
                im.putpixel((xx, yy), (0, 0, 0, 0))
    return im


def compose(body, icons, dy):
    """Place icons in a row above the head, bottom-aligned so icons of
    different heights share a baseline instead of floating at random."""
    out = body.copy()
    gap = 3
    total = sum(i.width for i in icons) + gap * (len(icons) - 1)
    x = 46 - total // 2
    for ic in icons:
        out.alpha_composite(ic, (x, ICON_BASE - ic.height + dy))
        x += ic.width + gap
    return out


def main():
    body = sad_body()
    battery = crop(SAD, BATTERY)
    bowl = rebuild_bowl()
    sparkle = crop(CLEAN, SPARKLE)

    # need_clean is NOT here: it is drawn by hand with flies, in
    # churpi/need-clean/, and assembled by tools/make_clean_frames.py.
    # Generating it here would overwrite that artwork.
    sets = {
        "need_hunger": [bowl],
        "need_energy": [battery],
        "need_many":   [bowl, battery, sparkle],
    }

    for name, icons in sets.items():
        d = os.path.join(OUT, name)
        os.makedirs(d, exist_ok=True)

        # Icon bob first, then the same four-beat leg lift the happy idle
        # uses, so a pet that needs something still walks about.
        #
        # Except when it is out of energy: a tired pet that paces about
        # contradicts the thing it is telling you. Those frames keep all
        # four feet down and only the icon moves.
        posed = [compose(body, icons, dy) for dy in BOB]
        frames = posed if name in STAYS_PUT else legs.walk_cycle(posed)
        for i, im in enumerate(frames):
            im.save(os.path.join(d, f"{name}-{i:02d}.png"))
        print(f"{name:<12} {len(BOB)} frames, icons: "
              f"{', '.join(f'{i.width}x{i.height}' for i in icons)}")

    print(f"\nwrote {OUT}")


if __name__ == "__main__":
    main()
