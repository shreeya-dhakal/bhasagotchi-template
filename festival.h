#ifndef BHASAGOTCHI_FESTIVAL_H
#define BHASAGOTCHI_FESTIVAL_H

#include <Arduino.h>
#include "config.h"
#include "words.h"

// =====================================================================
//  festival.h — Dashain and Tihar, declared rather than detected
//
//  THERE IS NO CLOCK IN THIS DEVICE. No RTC, no network, and millis()
//  restarts from zero on every power cycle, so the firmware cannot know
//  the date, the month or even how long it has been switched off. A
//  calendar here would be a guess dressed up as a fact.
//
//  So the festival is declared by the person holding the device: Menu ->
//  Festival -> Dashain / Tihar. It stays on until they choose
//  "ordinary day", or until the device restarts, which is the second
//  honest limitation - festival mode lives in RAM only. It is
//  deliberately NOT saved to NVS: the saved blob holds the pet's stats,
//  and bumping its version to carry a festival flag would discard
//  everyone's stats to remember a decoration.
//
//  If a real Bikram Sambat calendar is ever wanted, it needs a clock
//  chip; see the note at the top of pet.h, which has the same problem.
//
//  Each row:
//    name   the festival, shown as a title. A proper noun, see the
//           vocabulary note below.
//    word   a greeting word, which MUST already exist in words.h.
//    gloss  its English meaning, so the greeting still teaches.
//    treat  the name of an item in actions.h that becomes a favourite
//           for the duration - the festival's own dish or game.
//    hi     the festival's colour, from the config.h palette, used for
//           the greeting line on Home.
//
//  VOCABULARY NOTE. The usual greetings for these festivals are phrases
//  this file is not allowed to make up, and the words they need are not
//  in words.h. Rather than inventing Nepali, each festival shows its
//  name beside a single sourced word, separated by a dash so it reads as
//  two labels and not as a sentence a native speaker never said. See the
//  report for the words that would let the real greeting be written.
// =====================================================================

struct Festival {
  const char *name;
  const char *word;
  const char *gloss;
  const char *treat;
  uint16_t    hi;
};

static const Festival FESTIVALS[] = {
  // TODO: Customize with your own cultural holidays and matching words.h / actions.h items.
  {"Festival", "word_4", "meaning 4", "food 1", COLOR_ACCENT},
};
static const uint8_t FESTIVAL_COUNT = sizeof(FESTIVALS) / sizeof(FESTIVALS[0]);

// -1 is an ordinary day. Not persisted, on purpose - see the note above.
static int8_t g_festival = -1;

static inline bool festivalActive() { return g_festival >= 0; }

static inline const Festival *festivalNow() {
  return festivalActive() ? &FESTIVALS[g_festival] : nullptr;
}

// Index, or anything out of range to go back to an ordinary day.
static void festivalSet(int8_t index) {
  g_festival = (index >= 0 && index < (int8_t)FESTIVAL_COUNT) ? index : -1;
  const Festival *f = festivalNow();
  Serial.printf("festival: %s\n", f ? f->name : "ordinary day");

  // The greeting word must be real vocabulary. A word that is not in
  // words.h was invented by whoever added the row, and that is worth
  // saying out loud rather than shipping quietly.
  if (f && wordIndexOf(f->word) < 0) {
    Serial.printf("festival: WARNING '%s' is not in words.h\n", f->word);
  }
}

// True for the festival's own dish or game. Looked up by name so the
// item tables need no festival column of their own.
static bool festivalTreat(const char *itemName) {
  const Festival *f = festivalNow();
  return f && strcmp(f->treat, itemName) == 0;
}

#endif  // BHASAGOTCHI_FESTIVAL_H
