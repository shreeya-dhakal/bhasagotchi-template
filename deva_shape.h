#ifndef BHASAGOTCHI_DEVA_SHAPE_H
#define BHASAGOTCHI_DEVA_SHAPE_H

#include <stdint.h>
#include <string.h>

#include "sprites/glyph_atlas.h"

// =====================================================================
//  deva_shape.h — Devanagari shaping, on the device
//
//  Between a Unicode string and a row of bitmaps there is a step that
//  Latin does not need. The codepoints are not the glyphs, they are not
//  in the drawing order, and some pairs of them are one glyph:
//
//      कि      ि is typed after क and drawn BEFORE it
//      क्ष     three codepoints, one glyph
//      शब्द    ब् is a half form, a glyph with no codepoint at all
//      र्क     र् is drawn as a mark ABOVE the END of the cluster
//
//  This turns a string into a list of glyph ids and positions. It is
//  the only part that knows any of the above; the renderer downstream
//  just draws what it is handed, and the atlas upstream just stores
//  pixels. Neither ever sees a word.
//
//  THE RULES, and where each came from
//
//  Every rule here was read off HarfBuzz shaping this exact font, not
//  guessed. tools/test/test_shape.sh checks the output still matches.
//
//  1. Split the text into syllables: an optional run of
//     consonant+virama, a base consonant, then its vowel signs and
//     marks.
//  2. A leading र + virama is a reph: remove it, and emit it as a mark
//     after the cluster.                        र्क -> ka, reph
//  3. Resolve the cluster RIGHT TO LEFT. If the last two consonants
//     have a ligature, they become one glyph, which then stands as the
//     base for the pair before it. Otherwise the earlier consonant
//     becomes a half form.
//                     क्त   -> k_ta          one ligature
//                     क्त्र -> k, t_ra       त्र ligates, क half forms
//                     शब्द  -> sha, b, da    neither pair ligates
//  4. ि is emitted before the cluster. Every other vowel sign after.
//  5. Marks that ride above or below (anusvara, candrabindu, the u
//     signs) carry zero advance in the atlas and a negative bearing,
//     so they land on the letter before them without any help here.
//
//  WHAT IT DOES NOT DO, and what that looks like
//
//  - Contextual i-matra variants. The font has several, with top bars
//    cut to the width of the consonant they reach over; the atlas has
//    only the nominal one, so the bar can be a little short.
//  - र्कि, where the font fuses reph and i-matra into a single glyph.
//    Here they are drawn as two, which can collide.
//  Both are glyph-availability problems, not rule problems: they would
//  be fixed in gen_shaped_atlas.py, not here.
// =====================================================================

struct ShapedGlyph {
  uint16_t gid;
  int16_t  dx, dy;   // extra nudge beyond the glyph's own bearing
  int16_t  ax;       // advance
};

static const uint16_t DEVA_VIRAMA = 0x094D;
static const uint16_t DEVA_RA     = 0x0930;
static const uint16_t DEVA_IMATRA = 0x093F;

static inline bool devaIsConsonant(uint16_t cp) {
  return (cp >= 0x0915 && cp <= 0x0939) || (cp >= 0x0958 && cp <= 0x095F);
}

// Dependent vowel signs. Not the independent vowels, which are letters
// in their own right and start a syllable.
static inline bool devaIsMatra(uint16_t cp) {
  return (cp >= 0x093A && cp <= 0x094C && cp != DEVA_VIRAMA) ||
         (cp >= 0x094E && cp <= 0x094F) || (cp >= 0x0955 && cp <= 0x0957) ||
         (cp >= 0x0962 && cp <= 0x0963);
}

// Anusvara, candrabindu, visarga, nukta: ride on the syllable.
static inline bool devaIsMark(uint16_t cp) {
  return (cp >= 0x0900 && cp <= 0x0903) || cp == 0x093C;
}

// ---------------------------------------------------------------- tables
// All four tables are emitted sorted, so all four get a binary search.
static const Glyph *devaGlyph(uint16_t gid) {
  uint16_t lo = 0, hi = GLYPH_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    if (GLYPHS[mid].gid == gid) return &GLYPHS[mid];
    if (GLYPHS[mid].gid < gid) lo = mid + 1; else hi = mid;
  }
  return nullptr;
}

static uint16_t devaNominal(uint16_t cp) {
  uint16_t lo = 0, hi = CP_GLYPH_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    if (CP_GLYPHS[mid].cp == cp) return CP_GLYPHS[mid].gid;
    if (CP_GLYPHS[mid].cp < cp) lo = mid + 1; else hi = mid;
  }
  return 0;
}

static uint16_t devaLigature(uint16_t c1, uint16_t c2) {
  const uint32_t key = ((uint32_t)c1 << 16) | c2;
  uint16_t lo = 0, hi = LIGATURE_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    const uint32_t k = ((uint32_t)LIGATURES[mid].c1 << 16) | LIGATURES[mid].c2;
    if (k == key) return LIGATURES[mid].gid;
    if (k < key) lo = mid + 1; else hi = mid;
  }
  return 0;
}

static uint16_t devaHalfForm(uint16_t cp) {
  uint16_t lo = 0, hi = HALF_FORM_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    if (HALF_FORMS[mid].cp == cp) return HALF_FORMS[mid].gid;
    if (HALF_FORMS[mid].cp < cp) lo = mid + 1; else hi = mid;
  }
  return 0;
}

// The font fuses some consonant+vowel-sign pairs into one glyph, which
// is why दुखी is three glyphs and not four.
static uint16_t devaMatraLig(uint16_t cp, uint16_t matra) {
  const uint32_t key = ((uint32_t)cp << 16) | matra;
  uint16_t lo = 0, hi = MATRA_LIG_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    const uint32_t k = ((uint32_t)MATRA_LIGS[mid].cp << 16) | MATRA_LIGS[mid].matra;
    if (k == key) return MATRA_LIGS[mid].gid;
    if (k < key) lo = mid + 1; else hi = mid;
  }
  return 0;
}

// Which width of i-matra belongs in front of this base. Keyed by the
// BASE GLYPH, because the bar has to reach over whatever the cluster
// resolved to - प्रि reaches over a ligature, not over a letter.
static uint16_t devaIMatraFor(uint16_t baseGid) {
  uint16_t lo = 0, hi = I_MATRA_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    if (I_MATRAS[mid].cp == baseGid) return I_MATRAS[mid].gid;
    if (I_MATRAS[mid].cp < baseGid) lo = mid + 1; else hi = mid;
  }
  return 0;
}

// ीं and ैं are each one glyph, not a vowel sign plus a mark.
static uint16_t devaMarkLig(uint16_t matra, uint16_t mark) {
  const uint32_t key = ((uint32_t)matra << 16) | mark;
  uint16_t lo = 0, hi = MARK_LIG_COUNT;
  while (lo < hi) {
    const uint16_t mid = (lo + hi) / 2;
    const uint32_t k = ((uint32_t)MARK_LIGS[mid].matra << 16) | MARK_LIGS[mid].mark;
    if (k == key) return MARK_LIGS[mid].gid;
    if (k < key) lo = mid + 1; else hi = mid;
  }
  return 0;
}

// ---------------------------------------------------------------- utf-8
static uint16_t devaNextCp(const char *&p) {
  const unsigned char c = (unsigned char)*p;
  const uint8_t n = (c < 0x80) ? 1 : (c < 0xE0) ? 2 : (c < 0xF0) ? 3 : 4;
  uint16_t cp = (n == 1) ? c : (uint16_t)(c & (0x7F >> n));
  for (uint8_t i = 1; i < n; i++) cp = (uint16_t)((cp << 6) | (p[i] & 0x3F));
  p += n;
  return cp;
}

// ---------------------------------------------------------------- shaping
static uint8_t devaEmit(ShapedGlyph *out, uint8_t n, uint8_t max, uint16_t gid) {
  if (!gid || n >= max) return n;
  const Glyph *g = devaGlyph(gid);
  out[n].gid = gid;
  out[n].dx  = 0;
  out[n].dy  = 0;
  out[n].ax  = g ? g->adv : 0;
  return (uint8_t)(n + 1);
}

// Returns how many glyphs were written.
static uint8_t devaShape(const char *text, ShapedGlyph *out, uint8_t max) {
  uint16_t cps[64];
  uint8_t  n = 0;
  for (const char *p = text; *p && n < 64; ) cps[n++] = devaNextCp(p);

  uint8_t count = 0;
  uint8_t i = 0;
  while (i < n) {
    // --- not Devanagari: pass it straight through -------------------
    if (cps[i] < 0x0900 || cps[i] > 0x097F) {
      count = devaEmit(out, count, max, devaNominal(cps[i]));
      i++;
      continue;
    }

    // --- rule 2: a leading र + virama is a reph ---------------------
    bool reph = false;
    if (cps[i] == DEVA_RA && i + 2 < n && cps[i + 1] == DEVA_VIRAMA &&
        devaIsConsonant(cps[i + 2])) {
      reph = true;
      i += 2;
    }

    // --- gather the consonant cluster -------------------------------
    uint16_t cluster[8];
    uint8_t  clen = 0;
    bool     halant = false;
    while (i < n && devaIsConsonant(cps[i]) && clen < 8) {
      cluster[clen++] = cps[i++];
      if (i < n && cps[i] == DEVA_VIRAMA) {
        if (i + 1 < n && devaIsConsonant(cps[i + 1])) {
          i++;          // a joiner: step over it and keep collecting
          continue;
        }
        halant = true;  // nothing to join to, so it is drawn
        i++;
      }
      break;
    }

    // --- the syllable's vowel signs and marks -----------------------
    bool     hasIMatra = false;
    uint16_t matras[4];
    uint8_t  mlen = 0;
    while (i < n && (devaIsMatra(cps[i]) || devaIsMark(cps[i]))) {
      if (cps[i] == DEVA_IMATRA) hasIMatra = true;
      else if (mlen < 4)         matras[mlen++] = cps[i];
      i++;
    }

    // Nothing consonantal: an independent vowel, a digit, a danda, or
    // a stray mark. Either the matra loop above already moved i, or
    // this one character has to, or the outer loop never ends.
    if (clen == 0) {
      if (!hasIMatra && mlen == 0) {
        count = devaEmit(out, count, max, devaNominal(cps[i]));
        i++;
      } else {
        if (hasIMatra) count = devaEmit(out, count, max, devaNominal(DEVA_IMATRA));
        for (uint8_t k = 0; k < mlen; k++)
          count = devaEmit(out, count, max, devaNominal(matras[k]));
      }
      continue;
    }

    // --- rule 3: resolve right to left ------------------------------
    // The last consonant is the base. Walking backwards, a pair that
    // has a ligature becomes one glyph and the new base; a pair that
    // does not leaves the earlier consonant as a half form.
    uint16_t pieces[8];       // gids, in visual order
    uint8_t  plen = 0;
    uint16_t baseGid = devaNominal(cluster[clen - 1]);
    uint16_t baseCp  = cluster[clen - 1];

    for (int8_t k = (int8_t)clen - 2; k >= 0; k--) {
      const uint16_t lig = devaLigature(cluster[k], baseCp);
      if (lig) {
        baseGid = lig;
        baseCp  = 0;          // a ligature cannot ligate again
        continue;
      }
      const uint16_t half = devaHalfForm(cluster[k]);
      pieces[plen++] = half ? half : devaNominal(cluster[k]);
    }

    // --- the base may absorb its vowel sign -------------------------
    // Only a plain consonant can: a ligature has already used up its
    // chance to be substituted.
    if (baseCp && mlen == 1) {
      const uint16_t fused = devaMatraLig(baseCp, matras[0]);
      if (fused) { baseGid = fused; mlen = 0; }
    }

    // --- rule 4: ि first, then the cluster, then the rest -----------
    if (hasIMatra) {
      const uint16_t variant = devaIMatraFor(baseGid);
      count = devaEmit(out, count, max,
                       variant ? variant : devaNominal(DEVA_IMATRA));
    }

    for (int8_t k = (int8_t)plen - 1; k >= 0; k--)   // collected backwards
      count = devaEmit(out, count, max, pieces[k]);
    count = devaEmit(out, count, max, baseGid);
    if (halant) count = devaEmit(out, count, max, devaNominal(DEVA_VIRAMA));

    // A vowel sign and the mark after it may be one glyph.
    if (mlen == 2) {
      const uint16_t fused = devaMarkLig(matras[0], matras[1]);
      if (fused) { matras[0] = 0; mlen = 1; count = devaEmit(out, count, max, fused); }
    }
    for (uint8_t k = 0; k < mlen; k++) {
      if (matras[k]) count = devaEmit(out, count, max, devaNominal(matras[k]));
    }

    // --- rule 2, second half: the reph goes last --------------------
    if (reph) count = devaEmit(out, count, max, REPH_GID);
  }
  return count;
}

#endif  // BHASAGOTCHI_DEVA_SHAPE_H
