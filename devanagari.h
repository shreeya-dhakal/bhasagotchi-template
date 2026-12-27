#ifndef BHASAGOTCHI_DEVANAGARI_H
#define BHASAGOTCHI_DEVANAGARI_H

#include <Arduino_GFX_Library.h>
#include "config.h"
#include "words.h"
#include "sprites/deva_words.h"
#include "sprites/wordmark.h"
#include "sprites/label_greeting.h"
#include "sprites/label_kcha.h"
#include "sprites/label_credit.h"

// =====================================================================
//  devanagari.h — Devanagari word bitmaps
//
//  Devanagari cannot be laid out from a glyph table on device: it needs
//  shaping (glyph reordering, conjuncts, matras above and below, some
//  of which move before the consonant they follow). So each word is
//  shaped by HarfBuzz on the host and shipped as a 1-bit bitmap.
//
//  To change a spelling: edit tools/devanagari.txt, then
//      python3 tools/gen_devanagari.py
//
//  Index i here is index i in WORDS[], asserted at compile time.
//  Draw it wherever you like with uiDrawDeva* in ui.h.
// =====================================================================

static_assert(DEVA_COUNT == WORD_COUNT,
              "tools/devanagari.txt and words.h are out of sync — "
              "they must have the same number of entries, in the same order");

// Null for anything out of range or unrendered, so callers can fall back
// to the romanization rather than crash.
static inline const DevaWord *devaAt(uint8_t index) {
  if (index >= DEVA_COUNT) return nullptr;
  const DevaWord &d = DEVA_WORDS[index];
  return d.bmp ? &d : nullptr;
}

// The only place a Devanagari word becomes pixels — the counterpart of
// animBlit() in animations.h. Set bits take `color`, unset stay
// transparent.
static inline void devaBlit(Arduino_GFX *gfx, int16_t x, int16_t y,
                            const DevaWord *d, uint16_t color) {
  if (d) gfx->drawBitmap(x, y, d->bmp, d->w, d->h, color);
}

#endif  // BHASAGOTCHI_DEVANAGARI_H
