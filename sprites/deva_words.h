#ifndef BHASAGOTCHI_DEVA_WORDS_H
#define BHASAGOTCHI_DEVA_WORDS_H

#include <Arduino.h>

// =====================================================================
//  sprites/deva_words.h — optional shaped script bitmaps (PLACEHOLDER)
//
//  Must stay the exact same length and order as WORDS[] in words.h.
//  Regenerate from tools/devanagari.txt with:
//      python3 tools/gen_devanagari.py
// =====================================================================

struct DevaWord {
  const unsigned char *bmp;
  int16_t              w;
  int16_t              h;
};

static const DevaWord DEVA_WORDS[] = {
  {nullptr, 0, 0},  // word_1
  {nullptr, 0, 0},  // word_2
  {nullptr, 0, 0},  // word_3
  {nullptr, 0, 0},  // word_4
};

static const uint8_t DEVA_COUNT = sizeof(DEVA_WORDS) / sizeof(DEVA_WORDS[0]);

#endif  // BHASAGOTCHI_DEVA_WORDS_H
