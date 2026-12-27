#ifndef BHASAGOTCHI_WORDS_H
#define BHASAGOTCHI_WORDS_H

#include <Arduino.h>

// =====================================================================
//  words.h — vocabulary dictionary (TEMPLATE PLACEHOLDER)
//
//  TODO: Replace the 4 placeholder rows below with your own language!
//  Keep at least 4 entries so the multiple-choice quiz can pick
//  3 distinct distractors alongside the correct answer.
//
//  WORD_COUNT is computed automatically — nothing else needs editing.
//  If you use Devanagari bitmaps, keep tools/devanagari.txt in the
//  exact same order and count, then re-run:
//      python3 tools/gen_devanagari.py
// =====================================================================

#define WORD_CATEGORIES(X) \
  X(TAMA_FOOD,     "Food")        \
  X(TAMA_GAME,     "Games")       \
  X(TAMA_CARE,     "Care")        \
  X(TAMA_EVERYDAY, "Everyday")    \
  X(TAMA_FAMILY,   "Family")      \
  X(TAMA_NATURE,   "Nature")      \
  X(TAMA_ANIMAL,   "Animals")     \
  X(TAMA_COLOUR,   "Colours")     \
  X(TAMA_NUMBER,   "Numbers")     \
  X(TAMA_BODY,     "Body")        \
  X(TAMA_TIME,     "Time")        \
  X(TAMA_DESCRIBE, "Traits")

enum WordCat : uint8_t {
#define X(token, label) token,
  WORD_CATEGORIES(X)
#undef X
  TAMA_COUNT
};

static const char *const CATEGORY_LABELS[TAMA_COUNT] = {
#define X(token, label) label,
  WORD_CATEGORIES(X)
#undef X
};

struct Word {
  const char *word;     // target language word (romanized or ASCII)
  const char *meaning;  // English meaning / gloss
  const char *say;      // phonetic pronunciation hint
  WordCat     cat;      // category enum from WORD_CATEGORIES
};

static const Word WORDS[] = {
  // TODO: Replace these placeholders with your own dictionary entries.
  // Minimum 4 entries required for multiple-choice quiz distractors.
  {"word_1", "meaning 1", "pronunciation-1", TAMA_FOOD},
  {"word_2", "meaning 2", "pronunciation-2", TAMA_GAME},
  {"word_3", "meaning 3", "pronunciation-3", TAMA_CARE},
  {"word_4", "meaning 4", "pronunciation-4", TAMA_EVERYDAY},
};

static const uint8_t WORD_COUNT = sizeof(WORDS) / sizeof(WORDS[0]);

static uint8_t wordsInCategory(uint8_t cat, uint8_t *out, uint8_t max) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < WORD_COUNT && n < max; i++) {
    if (WORDS[i].cat == cat) out[n++] = i;
  }
  return n;
}

static int16_t wordIndexOf(const char *name) {
  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    if (strcmp(WORDS[i].word, name) == 0) return (int16_t)i;
  }
  return -1;
}

#endif  // BHASAGOTCHI_WORDS_H
