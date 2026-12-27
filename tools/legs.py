#!/usr/bin/env python3
"""
Shared leg-lifting used to synthesise a walk cycle.

There is no walking artwork, but the standing pose has four legs that
separate cleanly near the bottom of the sprite. Lifting diagonal pairs by
a pixel on alternate frames gives a four-beat walk: contact, lift A,
contact, lift B - which is how a cat actually walks.

Legs are found per image rather than hardcoded, so a redrawn pose still
works as long as the paws are separated at the bottom row.
"""

from PIL import Image

LIFT_PX = 2          # how far a paw rises
LEG_TOP_MARGIN = 6   # rows above the paws that move with them


def leg_groups(im):
    """Contiguous runs of opaque pixels on the lowest row with content."""
    w, h = im.size
    bottom = None
    for y in range(h - 1, -1, -1):
        if any(im.getpixel((x, y))[3] > 128 for x in range(w)):
            bottom = y
            break
    if bottom is None:
        return [], 0

    runs, start = [], None
    for x in range(w):
        solid = im.getpixel((x, bottom))[3] > 128
        if solid and start is None:
            start = x
        elif not solid and start is not None:
            runs.append((start, x - 1))
            start = None
    if start is not None:
        runs.append((start, w - 1))
    return runs, bottom


def diagonal_pairs(runs):
    """Front and back legs move diagonally. Left to right, the runs are
    back-far, back-near, front-far, front-near, so the pairs are
    (0, 3) and (1, 2). With any other count, split them in half."""
    if len(runs) == 4:
        return [[runs[0], runs[3]], [runs[1], runs[2]]]
    half = len(runs) // 2 or 1
    return [runs[:half], runs[half:]]


def _darkest(im, xs, y):
    """The outline colour of a leg, sampled from its own paw."""
    best = None
    for x in xs:
        p = im.getpixel((x, y))
        if p[3] <= 128:
            continue
        lum = p[0] + p[1] + p[2]
        if best is None or lum < best[0]:
            best = (lum, p)
    return best[1] if best else (0, 0, 0, 255)


def lift(im, legs, px=LIFT_PX):
    """Raise a paw off the ground.

    Translating the leg does not work: above the paw the legs merge into
    one mass, so there is no separable leg to move - shifting what little
    is distinct just lands it on identical pixels and the paw silently
    disappears, leaving a cut end with no outline.

    So the leg is shortened instead, and the outline is redrawn along its
    new bottom edge. That is what a raised paw looks like, and it cannot
    leave anything stranded.
    """
    out = im.copy()
    _, bottom = leg_groups(im)

    for run in legs:
        # Follow the leg up for the rows being removed, so a leg that
        # widens as it rises is cleared completely.
        cur, rows = run, []
        for y in range(bottom, bottom - px, -1):
            if y < 0:
                break
            best = None
            for r in _runs_at(im, y):
                if r[1] >= cur[0] and r[0] <= cur[1]:
                    if best is None or (r[1] - r[0]) < (best[1] - best[0]):
                        best = r
            if best is None:
                break
            rows.append((y, best))
            cur = best

        outline = _darkest(im, range(run[0], run[1] + 1), bottom)

        for y, r in rows:
            for x in range(r[0], r[1] + 1):
                out.putpixel((x, y), (0, 0, 0, 0))

        # Cap the shortened leg so it still reads as a paw, not a cut.
        cap = bottom - px
        if cap >= 0:
            for x in range(run[0], run[1] + 1):
                if im.getpixel((x, cap))[3] > 128:
                    out.putpixel((x, cap), outline)

    return out


def _runs_at(im, y):
    """Contiguous opaque runs on one row."""
    w, _ = im.size
    runs, start = [], None
    for x in range(w):
        solid = im.getpixel((x, y))[3] > 128
        if solid and start is None:
            start = x
        elif not solid and start is not None:
            runs.append((start, x - 1))
            start = None
    if start is not None:
        runs.append((start, w - 1))
    return runs


def _leg_split(im):
    """First row below which the legs are separate from each other."""
    _, bottom = leg_groups(im)
    for y in range(bottom, 0, -1):
        if len(_runs_at(im, y)) <= 1:
            return y + 1
    return bottom


def walk_cycle(frames):
    """Four beats: contact, lift pair A, contact, lift pair B.

    `frames` are the source poses, reused in order, so whatever the
    artwork already does - a tail flick, a blink - keeps happening
    underneath the footsteps."""
    runs, _ = leg_groups(frames[0])
    pair_a, pair_b = diagonal_pairs(runs)

    out = []
    for i in range(4):
        base = frames[i % len(frames)]
        if i == 1:
            out.append(lift(base, pair_a))
        elif i == 3:
            out.append(lift(base, pair_b))
        else:
            out.append(base.copy())
    return out
