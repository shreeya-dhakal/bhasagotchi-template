#!/usr/bin/env python3
"""
Generate sprites/deva_words.h from tools/devanagari.txt.

Devanagari needs shaping - glyph reordering, conjuncts, matras that attach
above and below - which no font engine on the ESP32 can do. So each word is
shaped and rendered here with HarfBuzz, then shipped as a 1-bit bitmap in
the same format as the pet sprites and drawn with the same drawBitmap call.

Requires:  brew install harfbuzz   (for hb-view)
           python3 -m pip install pillow

Usage:     python3 tools/gen_devanagari.py
"""

import os
import re
import subprocess
import sys
import tempfile

from PIL import Image

HERE     = os.path.dirname(os.path.abspath(__file__))
ROOT     = os.path.dirname(HERE)
WORDLIST = os.path.join(HERE, "devanagari.txt")
OUT      = os.path.join(ROOT, "sprites", "deva_words.h")

FONT      = "/System/Library/Fonts/Supplemental/Devanagari Sangam MN.ttc"
MAX_W     = 212    # SCREEN_W - 2 * SAFE_INSET
MAX_H     = 72
START_PT  = 60     # shrink from here until the word fits
MIN_PT    = 18
THRESHOLD = 128    # hb-view draws black ink on white


def render(text, pt, tmpdir):
    """Shape and rasterise one word. Returns a cropped 1-bit PIL image."""
    png = os.path.join(tmpdir, "w.png")
    subprocess.run(
        ["hb-view", f"--font-file={FONT}", f"--font-size={pt}",
         f"--output-file={png}", "--margin=4", text],
        check=True, capture_output=True,
    )
    im = Image.open(png).convert("L")
    bw = im.point(lambda p: 0 if p < THRESHOLD else 255, "1")

    # Crop to the ink. getbbox() finds non-zero pixels, and here ink is 0,
    # so invert first.
    inv  = bw.point(lambda p: 255 if p == 0 else 0, "1")
    bbox = inv.getbbox()
    return bw.crop(bbox) if bbox else bw


def fit(text, max_w=MAX_W):
    """Largest point size whose rendering fits within max_w."""
    with tempfile.TemporaryDirectory() as tmpdir:
        for pt in range(START_PT, MIN_PT - 1, -2):
            im = render(text, pt, tmpdir)
            if im.width <= max_w and im.height <= MAX_H:
                return im, pt
        return render(text, MIN_PT, tmpdir), MIN_PT


def pack(im):
    """Horizontal packing, MSB first, rows padded to whole bytes."""
    w, h = im.size
    stride = (w + 7) // 8
    data = bytearray()
    for y in range(h):
        for bx in range(stride):
            byte = 0
            for bit in range(8):
                x = bx * 8 + bit
                if x < w and im.getpixel((x, y)) == 0:   # 0 = ink
                    byte |= 0x80 >> bit
            data.append(byte)
    return bytes(data), stride


def read_words_order():
    """The romanized words from words.h, in table order."""
    src = open(os.path.join(ROOT, "words.h"), encoding="utf-8").read()
    body = src[src.index("static const Word WORDS[]"):]
    body = body[:body.index("};")]
    return [m.group(1) for m in re.finditer(r'\{\s*"([^"]+)"\s*,', body)]


def c_name(roman):
    return "deva_" + re.sub(r"[^a-z0-9]+", "_", roman.lower()).strip("_")


def main():
    if not os.path.exists(FONT):
        sys.exit(f"font not found: {FONT}")

    # The table must have one row per word in words.h, in the same order,
    # so read the authoritative order from there rather than assuming it.
    order = read_words_order()

    chosen, extras, section = {}, {}, "words"
    with open(WORDLIST, encoding="utf-8") as fh:
        for lineno, line in enumerate(fh, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if line.lower() in ("[words]", "[extra]"):
                section = line.lower().strip("[]")
                continue
            if "|" not in line:
                sys.exit(f"{WORDLIST}:{lineno}: expected 'key | देवनागरी'")

            parts = [p.strip() for p in line.split("|")]
            key, deva = parts[0], parts[1]
            max_w = int(parts[2]) if len(parts) > 2 and parts[2] else MAX_W
            if section == "words":
                if key not in order:
                    sys.exit(f"{WORDLIST}:{lineno}: '{key}' is not a word in "
                             f"words.h — put standalone terms under [extra]")
                chosen[key] = (deva, max_w)
            else:
                if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", key):
                    sys.exit(f"{WORDLIST}:{lineno}: extra key '{key}' must be a "
                             f"plain identifier, it becomes a C constant")
                extras[key] = (deva, max_w)

    if not chosen and not extras:
        print("no Devanagari listed — everything falls back to romanization")

    blobs, table, total = [], [], 0
    for roman in order:
        entry = chosen.get(roman)
        if entry is None:
            table.append(f'  {{nullptr, 0, 0}},  // {roman} — romanized only')
            continue

        deva, max_w = entry
        im, pt = fit(deva, max_w)
        data, stride = pack(im)
        name = c_name(roman)
        total += len(data)

        rows = [
            "  " + ", ".join(f"0x{b:02x}" for b in data[i:i + stride]) + ","
            for i in range(0, len(data), stride)
        ]
        blobs.append(
            f"// '{roman}' -> {deva}   {im.width}x{im.height}px @ {pt}pt\n"
            f"static const unsigned char {name}[] PROGMEM = {{\n"
            + "\n".join(rows) + "\n};\n"
        )
        table.append(f'  {{{name}, {im.width}, {im.height}}},  // {roman}')
        print(f"{roman:<12} {deva:<16} {im.width:>3}x{im.height:<3} @{pt}pt  {len(data):>5}B")

    entries = order

    # --- standalone terms, addressed by name rather than by index ---
    extra_blobs, extra_decls = [], []
    for key, (deva, max_w) in extras.items():
        im, pt = fit(deva, max_w)
        data, stride = pack(im)
        name = "deva_x_" + key.lower()
        total += len(data)

        rows = [
            "  " + ", ".join(f"0x{b:02x}" for b in data[i:i + stride]) + ","
            for i in range(0, len(data), stride)
        ]
        extra_blobs.append(
            f"// extra '{key}' -> {deva}   {im.width}x{im.height}px @ {pt}pt\n"
            f"static const unsigned char {name}[] PROGMEM = {{\n"
            + "\n".join(rows) + "\n};\n"
        )
        extra_decls.append(
            f"static const DevaWord DEVA_{key.upper()} = "
            f"{{{name}, {im.width}, {im.height}}};"
        )
        print(f"[extra] {key:<10} {deva:<16} {im.width:>3}x{im.height:<3} @{pt}pt  {len(data):>5}B")

    extra_section = ""
    if extra_decls:
        extra_section = ("\n// --- standalone terms ---\n"
                         + "".join(extra_blobs) + "\n"
                         + "\n".join(extra_decls) + "\n")

    header = f'''#ifndef BHASAGOTCHI_DEVA_WORDS_H
#define BHASAGOTCHI_DEVA_WORDS_H

#include <Arduino.h>

// =====================================================================
//  sprites/deva_words.h
//
//  GENERATED by tools/gen_devanagari.py - do not hand-edit.
//  To change a spelling, edit tools/devanagari.txt and re-run:
//
//      python3 tools/gen_devanagari.py
//
//  One 1-bit bitmap per word, shaped by HarfBuzz on the host because
//  Devanagari cannot be laid out correctly from a glyph table on device.
//  Same packing as the pet sprites: horizontal, MSB first, rows padded
//  to whole bytes. Drawn with drawBitmap(), so unset bits stay
//  transparent.
//
//  {len(entries)} word slots, {sum(1 for r in entries if r in chosen)} with Devanagari, {total} bytes total.
// =====================================================================

struct DevaWord {{
  const unsigned char *bmp;
  int16_t              w;
  int16_t              h;
}};

{"".join(blobs)}
static const DevaWord DEVA_WORDS[] = {{
{chr(10).join(table)}
}};

static const uint8_t DEVA_COUNT = sizeof(DEVA_WORDS) / sizeof(DEVA_WORDS[0]);
{extra_section}

#endif  // BHASAGOTCHI_DEVA_WORDS_H
'''
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8") as fh:
        fh.write(header)
    print(f"\nwrote {OUT}: {len(entries)} slots, "
          f"{len(chosen)} with Devanagari, {len(extras)} extra, {total} bytes")


if __name__ == "__main__":
    main()
