#!/usr/bin/env python3
"""Build a SHAPED glyph atlas: sprites/glyph_atlas.h

The difference from rendering codepoints one at a time is the whole
point of this file, so it is worth stating plainly.

A Devanagari codepoint is not a glyph. HarfBuzz, asked to shape कि with
this font, answers:

    iMatra-deva.02 , ka-deva

- two glyphs, in the opposite order to the text, one of them a form
that exists nowhere in Unicode. Asked for क्ष it answers a single
ligature glyph. Asked for कम्प्युटर it answers half-forms for म and प.

So this script does not ask "what does U+0915 look like". It asks
HarfBuzz to shape every sequence the renderer might meet, collects the
distinct GLYPHS that come back, and ships those - keyed by the font's
own glyph id, which is the abstraction the device needs.

WHAT IT EMITS

    cp -> gid        nominal form of each codepoint
    (c1,c2) -> gid   conjunct ligatures, from C + virama + C
    c -> gid         half forms, likewise
    gid -> bitmap    the pixels, with advance and bearing

The device shaper (deva_shape.h) turns a Unicode string into a list of
gids and positions using those tables. Neither side ever handles a
whole word.

RASTERISING A GLYPH THAT HAS NO CODEPOINT

PIL can only draw text, not glyph ids, so each glyph needs a witness:
a short sequence that HarfBuzz turns into it.

    ligature   क्ष           shapes to exactly one glyph: render it
    matra      ि             shapes to itself: render it
    half form  म् + प        shapes to two: render both, cut at the
                             first advance. Safe because half forms do
                             not overhang - unlike the i-matra, which
                             is why its contextual variants are left
                             out of this pass. See KNOWN GAPS.

KNOWN GAPS

- Contextual i-matra variants (iMatra-deva.02 and friends) are not
  collected. They differ only in the length of the top bar, which the
  font matches to the following consonant, and their ink overhangs that
  consonant so they cannot be cut out of a witness. The nominal matra
  is used instead: correct position, bar sometimes a little short.
- Three-consonant stacks beyond what C+virama+C produces.

    python3 tools/gen_shaped_atlas.py [pt]
"""
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

ROOT  = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = os.environ.get("BHASA_FONTS", os.path.join(ROOT, "assets", "fonts"))
DEVA  = os.path.join(FONTS, "Sahitya-Bold.ttf")
LATIN = os.path.join(FONTS, "Grandstander[wght].ttf")
LATIN_VAR = "wght=700"          # Grandstander is variable; this is the brand weight
LATIN_CPS = list(range(0x20, 0x7F)) + [0x00A9]
OUT   = os.path.join(ROOT, "sprites", "glyph_atlas.h")

PT        = int(sys.argv[1]) if len(sys.argv) > 1 else 26
ASCENT    = 0          # filled in from the font, see ascender()
THRESHOLD = 128
MARGIN    = 8          # hb-view margin, trimmed off again after cropping

VIRAMA     = "्"
CONSONANTS = [chr(c) for c in range(0x0915, 0x093A)] + \
             [chr(c) for c in range(0x0958, 0x0960)]
# Everything in the block that is not a consonant: vowels, matras,
# marks, digits, danda.
OTHERS     = [chr(c) for c in range(0x0900, 0x0980) if chr(c) not in CONSONANTS]
MATRAS     = [chr(c) for c in range(0x093A, 0x094D)] + \
             [chr(c) for c in range(0x094E, 0x0958)]


# gid, optional @dx,dy, +advance, optional <xbearing,ybearing,w,h>
_ITEM = re.compile(r"^(\d+)(?:@(-?\d+),(-?\d+))?\+(-?\d+)"
                   r"(?:<(-?\d+),(-?\d+),(-?\d+),(-?\d+)>)?$")


def shape(text, font=DEVA, var=None):
    """Per-glyph metrics from HarfBuzz, in font units.

    --show-extents is the reason this works at all. hb-view normalises
    its image to the ink box, so the pen origin is not recoverable from
    the pixels; HarfBuzz will simply state the offset, the advance and
    the ink bearings instead.
    """
    out = subprocess.run(
        ["hb-shape", "--font-file=" + font, "--show-extents",
         "--no-glyph-names", "--no-clusters"] +
        (["--variations=" + var] if var else []) + [text],
        capture_output=True, text=True).stdout.strip()
    if not out or out == "[]":
        return []
    glyphs = []
    for item in out.strip("[]").split("|"):
        m = _ITEM.match(item)
        if not m:
            continue
        gid, dx, dy, adv, xb, yb, w, h = m.groups()
        glyphs.append({
            "gid": int(gid),
            "dx":  int(dx or 0), "dy": int(dy or 0),
            "adv": int(adv),
            "xb":  int(xb or 0), "yb": int(yb or 0),
            "w":   int(w or 0),  "h":  int(h or 0),   # h is negative: downward
        })
    return glyphs


def render(text, font=DEVA, var=None, pt=None):
    """hb-view the string at PT, as a 1-bit image, plus the left margin."""
    with tempfile.TemporaryDirectory() as tmp:
        png = os.path.join(tmp, "g.png")
        subprocess.run(["hb-view", "--font-file=" + font,
                        "--font-size=%d" % (pt or PT),
                        "--output-file=" + png, "--margin=%d" % MARGIN] +
                       (["--variations=" + var] if var else []) + [text],
                       check=True, capture_output=True)
        im = Image.open(png).convert("L")
        return im.point(lambda p: 0 if p < THRESHOLD else 255, "1")


def ink_box(img):
    inv = img.point(lambda p: 255 if p == 0 else 0, "1")
    return inv.getbbox()


def pack(img):
    """1-bit rows, MSB first - what Arduino_GFX's drawBitmap expects."""
    w, h = img.size
    data = bytearray()
    for y in range(h):
        for bx in range((w + 7) // 8):
            byte = 0
            for bit in range(8):
                x = bx * 8 + bit
                if x < w and img.getpixel((x, y)) == 0:
                    byte |= 0x80 >> bit
            data.append(byte)
    return bytes(data)


def font_table(tag):
    """Offset of a table in the font file, or None."""
    import struct
    with open(DEVA, "rb") as f:
        data = f.read()
    for i in range(struct.unpack(">H", data[4:6])[0]):
        rec = 12 + i * 16
        if data[rec:rec + 4] == tag:
            return data, struct.unpack(">I", data[rec + 8:rec + 12])[0]
    return None, None


def ascender():
    """hhea's ascender: hb-view lays the image out from the line top,
    not from the ink, so this is what turns a bearing above the
    baseline into a row in the image."""
    import struct
    data, off = font_table(b"hhea")
    return struct.unpack(">h", data[off + 4:off + 6])[0]


def units_per_em():
    """Straight out of the font's head table.

    Measuring it from rendered pixels was accurate to about 5%, which
    is enough to shrink every crop and lose ink off the edges. The file
    states it exactly, and reading it is fifteen lines of struct.
    """
    import struct
    with open(DEVA, "rb") as f:
        data = f.read()
    num_tables = struct.unpack(">H", data[4:6])[0]
    for i in range(num_tables):
        rec = 12 + i * 16
        if data[rec:rec + 4] == b"head":
            off = struct.unpack(">I", data[rec + 8:rec + 12])[0]
            return struct.unpack(">H", data[off + 18:off + 20])[0]
    raise SystemExit("no head table in %s" % DEVA)


def main():
    if not os.path.exists(DEVA):
        sys.exit("font not found: %s" % DEVA)

    global ASCENT
    upem   = units_per_em()
    scale  = PT / upem
    ASCENT = ascender()
    print("units per em: %d, ascender %d, %dpt" % (upem, ASCENT, PT))

    # --- collect the glyphs the renderer can ever need ---------------
    nominal  = {}   # codepoint -> gid
    ligature = {}   # (c1, c2)  -> gid
    halfform = {}   # c         -> gid
    witness  = {}   # gid       -> (text, index, count)

    for ch in OTHERS + CONSONANTS:
        g = shape(ch)
        if len(g) == 1:
            nominal[ord(ch)] = g[0]["gid"]
            witness.setdefault(g[0]["gid"], (ch, 0, 1))

    for c1 in CONSONANTS:
        for c2 in CONSONANTS:
            seq = c1 + VIRAMA + c2
            g = shape(seq)
            if len(g) == 1:
                ligature[(ord(c1), ord(c2))] = g[0]["gid"]
                witness.setdefault(g[0]["gid"], (seq, 0, 1))
            elif len(g) == 2 and g[0]["gid"] != nominal.get(ord(c1)):
                halfform[ord(c1)] = g[0]["gid"]
                witness.setdefault(g[0]["gid"], (seq, 0, 2))

    # Consonant + vowel sign that the font fuses into one glyph, which
    # is why दुखी is three glyphs and not four.
    matralig = {}   # (consonant, matra) -> gid
    for c in CONSONANTS:
        for m in MATRAS:
            g = shape(c + m)
            if len(g) == 1:
                matralig[(ord(c), ord(m))] = g[0]["gid"]
                witness.setdefault(g[0]["gid"], (c + m, 0, 1))

    # The i-matra is reordered before its consonant AND comes in widths
    # cut to fit it. Which variant is a property of the pair, so it
    # needs a table of its own.
    # Keyed by the BASE GLYPH, not the codepoint: प्रि reaches over a
    # ligature, and the font cuts a different bar for it.
    imatra = {}     # base gid -> variant gid
    bases = [(nominal[ord(c)], c) for c in CONSONANTS if ord(c) in nominal]
    bases += [(g, chr(a) + VIRAMA + chr(b)) for (a, b), g in ligature.items()]
    for base_gid, text in bases:
        g = shape(text + "\u093F")
        if len(g) == 2 and g[1]["gid"] == base_gid:
            imatra[base_gid] = g[0]["gid"]
            witness.setdefault(g[0]["gid"], ("DIFF", text + "\u093F", text, 0))

    # ीं and ैं are each one glyph, not a vowel sign plus a mark.
    marklig = {}    # (matra, mark) -> gid
    for m in MATRAS:
        for k in ["\u0901", "\u0902", "\u0903"]:
            g = shape("\u0915" + m + k)
            if len(g) == 2:
                marklig[(ord(m), ord(k))] = g[1]["gid"]
                witness.setdefault(g[1]["gid"],
                                   ("DIFF", "\u0915" + m + k, "\u0915", 0))

    # Reph: र + virama before a consonant is drawn as a mark above the
    # end of the cluster, and it is a glyph with no codepoint, so the
    # shaper can only find it if we name it here.
    reph_seq = "\u0930" + VIRAMA + "\u0915"
    rg = shape(reph_seq)
    reph_gid = rg[-1]["gid"] if len(rg) == 2 else 0
    if reph_gid:
        witness.setdefault(reph_gid, (reph_seq, 1, 2))

    print("nominal %d, ligatures %d, half forms %d, matra ligs %d, "
          "i-matra variants %d, reph %d, distinct glyphs %d"
          % (len(nominal), len(ligature), len(halfform), len(matralig),
             len(set(imatra.values())), reph_gid, len(witness)))

    # --- rasterise each one ------------------------------------------
    #
    # Pixels come from hb-view, but POSITION never does: hb-view
    # normalises its image to the ink box, so the pen origin is not in
    # there. Every offset below comes from HarfBuzz's extents instead,
    # and is stored relative to the BASELINE, which is the only origin
    # both sides can agree on.
    glyphs = {}
    for gid, w in sorted(witness.items()):
        text, index, count = w[0], w[1], w[2]

        if text == "DIFF":
            full_text, base_text = index, count
            shaped = shape(full_text)
            e = next((x for x in shaped if x["gid"] == gid), None)
            if not e:
                continue
            # The i-matra reaches back over the consonant it precedes,
            # so it cannot be cropped out of the pair. Render the pair,
            # render the rest of it alone at the same pen, subtract.
            pair  = render(full_text)
            alone = render(base_text)

            # Align the two renders before subtracting. hb-view pushes
            # each image's ink to the left margin, so the base sits at a
            # different x in each one; the difference comes from the
            # extents, not from guessing at advances.
            pen, rects = 0, []
            for x in shaped:
                rects.append((pen + x["dx"] + x["xb"], x["w"], x["h"]))
                pen += x["adv"]
            inked    = [r for r in rects if r[1] and r[2]]
            run_left = min(r[0] for r in inked)
            base_gid = shape(base_text)[0]["gid"]
            bi = next((i for i, x in enumerate(shaped) if x["gid"] == base_gid), 0)
            off = int(round((rects[bi][0] - run_left) * scale))

            shifted = Image.new("1", pair.size, 1)
            shifted.paste(alone, (off, 0))
            # Keep what the pair has and the base does not. Done on
            # masks where 255 means ink, because max() on the images
            # themselves favours white and throws away the answer.
            pm   = pair.convert("L").point(lambda v: 255 if v == 0 else 0)
            sm   = shifted.convert("L").point(lambda v: 255 if v == 0 else 0)
            only = ImageChops.subtract(pm, sm).point(
                       lambda v: 0 if v > 127 else 255, "1")
            b = ink_box(only)
            if b is None:
                continue
            cut = only.crop(b)
        else:
            shaped = shape(text)
            if index >= len(shaped):
                continue
            e = shaped[index]
            if e["w"] == 0 or e["h"] == 0:
                glyphs[gid] = {"bmp": b"", "w": 0, "h": 0, "xoff": 0,
                               "yoff": 0, "adv": round(e["adv"] * scale)}
                continue

            # Where this glyph's ink sits inside the run, in font units,
            # then mapped into the image hb-view actually produced.
            pen, rects = 0, []
            for x in shaped:
                rects.append((pen + x["dx"] + x["xb"], x["dy"] + x["yb"],
                              x["w"], x["h"]))
                pen += x["adv"]
            inked    = [r for r in rects if r[2] and r[3]]
            run_left = min(r[0] for r in inked)
            run_top  = max(r[1] for r in inked)

            l, t, gw, gh = rects[index]
            x0 = MARGIN + (l - run_left) * scale
            y0 = MARGIN + (ASCENT - t) * scale
            img = render(text)
            cut = img.crop((int(round(x0)), int(round(y0)),
                            int(round(x0 + gw * scale)),
                            int(round(y0 - gh * scale))))
            b = ink_box(cut)
            if b is None:
                continue
            cut = cut.crop(b)

        glyphs[gid] = {
            "bmp":  pack(cut),
            "w":    cut.size[0],
            "h":    cut.size[1],
            "xoff": round((e["dx"] + e["xb"]) * scale),
            "yoff": -round((e["dy"] + e["yb"]) * scale),   # above baseline
            "adv":  round(e["adv"] * scale),
        }

    emit(glyphs, nominal, ligature, halfform, reph_gid, matralig, imatra, marklig)


def font_metrics(path):
    """unitsPerEm and ascender, straight out of the file."""
    import struct
    with open(path, "rb") as f:
        data = f.read()
    def table(tag):
        for i in range(struct.unpack(">H", data[4:6])[0]):
            rec = 12 + i * 16
            if data[rec:rec + 4] == tag:
                return struct.unpack(">I", data[rec + 8:rec + 12])[0]
        raise SystemExit("no %s table in %s" % (tag, path))
    head, hhea = table(b"head"), table(b"hhea")
    return (struct.unpack(">H", data[head + 18:head + 20])[0],
            struct.unpack(">h", data[hhea + 4:hhea + 6])[0])


def build_latin(name, pt):
    """Latin needs no shaping, but it needs the same honest metrics, so
    it goes through HarfBuzz too rather than through a second code
    path that could drift."""
    upem, asc = font_metrics(LATIN)
    sc = pt / upem
    glyphs, cpmap = {}, {}
    for cp in LATIN_CPS:
        g = shape(chr(cp), LATIN, LATIN_VAR)
        if len(g) != 1:
            continue
        e = g[0]
        cpmap[cp] = e["gid"]
        if e["gid"] in glyphs:
            continue
        if e["w"] == 0 or e["h"] == 0:          # space: moves the pen only
            glyphs[e["gid"]] = {"bmp": b"", "w": 0, "h": 0, "xoff": 0,
                                "yoff": 0, "adv": round(e["adv"] * sc)}
            continue
        img = render(chr(cp), LATIN, LATIN_VAR, pt)
        b = ink_box(img)
        if b is None:
            continue
        cut = img.crop(b)
        glyphs[e["gid"]] = {
            "bmp":  pack(cut), "w": cut.size[0], "h": cut.size[1],
            "xoff": round((e["dx"] + e["xb"]) * sc),
            "yoff": -round((e["dy"] + e["yb"]) * sc),
            "adv":  round(e["adv"] * sc),
        }
    return glyphs, cpmap, round(asc * sc)


def face_source(name, glyphs, cpmap, ascent):
    blob, rows = bytearray(), []
    for gid in sorted(glyphs):
        g = glyphs[gid]
        rows.append((gid, len(blob), g["w"], g["h"], g["xoff"], g["yoff"], g["adv"]))
        blob += g["bmp"]
    hexrows = "\n".join("  " + ", ".join("0x%02x" % v for v in blob[i:i + 16]) + ","
                        for i in range(0, len(blob), 16))
    return """// %s - %d glyphs, %d bytes
static const unsigned char %s_BITS[] PROGMEM = {
%s
};
static const Glyph %s_GLYPHS[] = {
%s
};
static const uint16_t %s_COUNT = sizeof(%s_GLYPHS) / sizeof(%s_GLYPHS[0]);
static const CpGlyph %s_CP[] = {
%s
};
static const uint16_t %s_CP_COUNT = sizeof(%s_CP) / sizeof(%s_CP[0]);
static const int16_t %s_ASCENT = %d;
""" % (name, len(rows), len(blob), name, hexrows, name,
       "\n".join("  {%4d, %5d, %2d, %2d, %3d, %3d, %2d}," % r for r in rows),
       name, name, name, name,
       "\n".join("  {0x%04X, %4d}," % (cp, g) for cp, g in sorted(cpmap.items())),
       name, name, name, name, ascent)


def emit(glyphs, nominal, ligature, halfform, reph_gid, matralig, imatra, marklig):
    blob, rows = bytearray(), []
    for gid in sorted(glyphs):
        g = glyphs[gid]
        rows.append((gid, len(blob), g["w"], g["h"], g["xoff"], g["yoff"], g["adv"]))
        blob += g["bmp"]

    def hexrows(b):
        return "\n".join("  " + ", ".join("0x%02x" % v for v in b[i:i + 16]) + ","
                         for i in range(0, len(b), 16))

    with open(OUT, "w") as f:
        f.write("""#ifndef BHASAGOTCHI_GLYPH_ATLAS_H
#define BHASAGOTCHI_GLYPH_ATLAS_H

// =====================================================================
//  glyph_atlas.h - GENERATED by tools/gen_shaped_atlas.py, do not edit
//
//  Glyphs are keyed by the FONT's glyph id, not by Unicode codepoint,
//  because the two are not the same thing. क्ष is one glyph and three
//  codepoints; the half form of म is a glyph with no codepoint at all.
//
//  Sahitya Bold at %dpt. %d glyphs, %d bytes of bitmap.
//
//  Draw one with its pen at (penX, lineTop):
//      drawBitmap(penX + xoff, lineTop + yoff, GLYPH_BITS + off, w, h, c)
//      penX += adv
//
//  The three lookup tables are what the shaper walks: a codepoint's
//  nominal glyph, the ligature for a consonant pair, and a consonant's
//  half form. See deva_shape.h.
// =====================================================================

struct Glyph {
  uint16_t gid;
  uint16_t off;
  int8_t   w, h;
  int8_t   xoff, yoff;
  int8_t   adv;
};

static const unsigned char GLYPH_BITS[] PROGMEM = {
%s
};

static const Glyph GLYPHS[] = {
%s
};
static const uint16_t GLYPH_COUNT = sizeof(GLYPHS) / sizeof(GLYPHS[0]);

// codepoint -> its nominal glyph
struct CpGlyph { uint16_t cp, gid; };
static const CpGlyph CP_GLYPHS[] = {
%s
};
static const uint16_t CP_GLYPH_COUNT = sizeof(CP_GLYPHS) / sizeof(CP_GLYPHS[0]);

// consonant + virama + consonant -> one ligature glyph
struct Ligature { uint16_t c1, c2, gid; };
static const Ligature LIGATURES[] = {
%s
};
static const uint16_t LIGATURE_COUNT = sizeof(LIGATURES) / sizeof(LIGATURES[0]);

// consonant -> its half form, used when no ligature exists
struct HalfForm { uint16_t cp, gid; };
static const HalfForm HALF_FORMS[] = {
%s
};
static const uint16_t HALF_FORM_COUNT = sizeof(HALF_FORMS) / sizeof(HALF_FORMS[0]);

// consonant + vowel sign that the font fuses into one glyph
struct MatraLig { uint16_t cp, matra, gid; };
static const MatraLig MATRA_LIGS[] = {
%s
};
static const uint16_t MATRA_LIG_COUNT = sizeof(MATRA_LIGS) / sizeof(MATRA_LIGS[0]);

// vowel sign + mark that the font fuses into one glyph
struct MarkLig { uint16_t matra, mark, gid; };
static const MarkLig MARK_LIGS[] = {
%s
};
static const uint16_t MARK_LIG_COUNT = sizeof(MARK_LIGS) / sizeof(MARK_LIGS[0]);

// which width of i-matra the font wants in front of each BASE GLYPH
struct IMatra { uint16_t cp, gid; };
static const IMatra I_MATRAS[] = {
%s
};
static const uint16_t I_MATRA_COUNT = sizeof(I_MATRAS) / sizeof(I_MATRAS[0]);

// Reph: the mark र becomes above the end of a cluster. No codepoint,
// so it has to be named.
static const uint16_t REPH_GID = %d;

// yoff is measured from the BASELINE, negative upwards, because that
// is the only origin the font and the renderer can both name. To put a
// line of text with its top at y, draw it at a baseline of
// y + GLYPH_ASCENT.
static const int16_t GLYPH_ASCENT = %d;
static const int16_t GLYPH_LINE_H = %d;

""" % (PT, len(rows), len(blob), hexrows(blob),
       "\n".join("  {%4d, %5d, %2d, %2d, %3d, %3d, %2d}," % r for r in rows),
       "\n".join("  {0x%04X, %4d},  // %s" % (cp, g, chr(cp))
                 for cp, g in sorted(nominal.items())),
       "\n".join("  {0x%04X, 0x%04X, %4d},  // %s%s%s" % (a, b, g, chr(a), VIRAMA, chr(b))
                 for (a, b), g in sorted(ligature.items())),
       "\n".join("  {0x%04X, %4d},  // %s" % (cp, g, chr(cp))
                 for cp, g in sorted(halfform.items())),
       "\n".join("  {0x%04X, 0x%04X, %4d},  // %s%s" % (c, m, g, chr(c), chr(m))
                 for (c, m), g in sorted(matralig.items())),
       "\n".join("  {0x%04X, 0x%04X, %4d},  // %s%s" % (m, k, g, chr(m), chr(k))
                 for (m, k), g in sorted(marklig.items())),
       "\n".join("  {%5d, %4d}," % (b, g) for b, g in sorted(imatra.items())),
       reph_gid, round(ASCENT * PT / units_per_em()),
       round(ASCENT * PT / units_per_em()) + max(r[5] + r[3] for r in rows)))

    # The Latin faces, two sizes, because a bitmap cannot be scaled.
    with open(OUT, "a") as f:
        for name, pt in (("LATIN_BIG", PT), ("LATIN_SMALL", 17)):
            g, cp, asc = build_latin(name, pt)
            f.write("\n" + face_source(name, g, cp, asc))
            print("  %-12s %3dpt  %3d glyphs" % (name, pt, len(g)))
        f.write("\n#endif  // BHASAGOTCHI_GLYPH_ATLAS_H\n")

    print("wrote %s: %d Devanagari glyphs, %d bytes"
          % (os.path.relpath(OUT, ROOT), len(rows), len(blob)))


if __name__ == "__main__":
    main()
