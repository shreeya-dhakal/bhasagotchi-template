#!/usr/bin/env python3
"""Convert the simulator's PPM output to PNGs and a labelled contact sheet."""
import glob, os
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
SCALE, COLS, PAD, LABEL = 2, 5, 14, 16

files = sorted(glob.glob(os.path.join(OUT, "*.ppm")))
shots = []
for f in files:
    im = Image.open(f).convert("RGB")
    im.save(f[:-4] + ".png")
    shots.append((os.path.basename(f)[:-4], im))

if not shots:
    raise SystemExit("no screens rendered")

w, h = shots[0][1].size
tw, th = w * SCALE, h * SCALE
rows = (len(shots) + COLS - 1) // COLS
sheet = Image.new("RGB", (COLS * (tw + PAD) + PAD,
                          rows * (th + PAD + LABEL) + PAD), (255, 255, 255))
d = ImageDraw.Draw(sheet)

for i, (name, im) in enumerate(shots):
    r, c = divmod(i, COLS)
    x = PAD + c * (tw + PAD)
    y = PAD + r * (th + PAD + LABEL)
    sheet.paste(im.resize((tw, th), Image.NEAREST), (x, y))
    d.rectangle([x - 1, y - 1, x + tw, y + th], outline=(190, 190, 190))
    d.text((x, y + th + 3), name, fill=(40, 40, 40))

sheet.save(os.path.join(OUT, "contact_sheet.png"))
print(f"{len(shots)} screens -> tools/sim/out/contact_sheet.png")
