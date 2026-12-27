#ifndef BHASAGOTCHI_SPEECH_H
#define BHASAGOTCHI_SPEECH_H

#include <Arduino.h>
#include <esp_random.h>
#include "config.h"
#include "pet.h"
#include "words.h"
#include "progress.h"

// =====================================================================
//  speech.h — what Churpi says, and when
//
//  The word bubble used to be a shuffler: press B, get a random word.
//  Nothing on screen explained why that word and not another, so it read
//  as decoration rather than as the pet talking. Here the state picks the
//  word, so "mitho!" arrives because you just fed it something it likes
//  and "nidra..." because it is tired — the pet itself does the teaching.
//
//  Two tables and nothing else:
//    kStatCue      which cue a stat raises when it is the one running low
//    SPEECH_LINES  cue -> candidate words
//  Add a line by adding a row. Every `word` must appear in words.h; rows
//  naming anything else are skipped, because inventing Nepali here would
//  teach something wrong.
//
//  Among the candidates for a cue the least-seen word wins, so repeated
//  moods work through the vocabulary instead of saying "momo" forever.
//  Ties go to the row listed first, which makes the table order the
//  preference order: the canonical line for a cue is the one at the top.
//
//  Speaking counts as an exposure: progressMarkSeen() is called in one
//  place here, exactly as screen_action.h does for an item it shows.
// =====================================================================

// Tested in this order by speechCueNow(): first match wins, so the enum
// is the priority list.
enum SpeechCue : uint8_t {
  CUE_GREET,     // first sight after a boot or a wake
  CUE_ATE,       // just ate something it likes
  CUE_SICK,      // a stat bottomed out
  CUE_CONTENT,   // all three stats high
  CUE_HUNGRY,
  CUE_TIRED,
  CUE_DIRTY,
  CUE_IDLE,      // nothing in particular — the fallback
  CUE_COUNT,
};

// Which cue the lowest stat raises. Indexed by PetStat so a fourth stat
// cannot silently fall through to the idle fallback.
static const SpeechCue kStatCue[STAT_COUNT] = {
  CUE_HUNGRY,   // STAT_HUNGER
  CUE_TIRED,    // STAT_ENERGY
  CUE_DIRTY,    // STAT_CLEANLINESS
};

struct SpeechLine {
  SpeechCue   cue;
  const char *word;   // must match a WORDS[] entry exactly
};

// EDIT ME — the whole of Churpi's vocabulary-in-context, in one place.
static const SpeechLine SPEECH_LINES[] = {
  // TODO: Replace with words that match entries in words.h exactly.
  {CUE_GREET,   "word_4"},
  {CUE_ATE,     "word_1"},
  {CUE_SICK,    "word_4"},
  {CUE_CONTENT, "word_4"},
  {CUE_HUNGRY,  "word_1"},
  {CUE_TIRED,   "word_2"},
  {CUE_DIRTY,   "word_3"},
  {CUE_IDLE,    "word_4"},
};

static const uint8_t SPEECH_LINE_COUNT =
    sizeof(SPEECH_LINES) / sizeof(SPEECH_LINES[0]);


// --- scheduling state ------------------------------------------------
// 0 means "not scheduled yet": millis() is only 0 for one instant at
// boot, and speaking in that instant is exactly what we do not want.
static uint32_t  g_nextSpeak = 0;
static uint32_t  g_lastSpoke = 0;
static SpeechCue g_armed     = CUE_COUNT;   // an event waiting to be said
static uint32_t  g_armedAt   = 0;
static bool      g_greeted   = false;

// Random interval rather than a fixed one: a bubble on a metronome is
// still wallpaper, just slower wallpaper.
static inline void speechSchedule() {
  g_nextSpeak = millis() + SPEAK_GAP_MIN_MS +
                (uint32_t)(esp_random() % SPEAK_GAP_SPAN_MS);
  if (g_nextSpeak == 0) g_nextSpeak = 1;    // 0 is the "unscheduled" marker
}

// Something happened that is worth a word. It is not said here: the pet
// is usually mid-action when this is called, and a bubble over an action
// animation covers the thing the player just did.
static inline void speechArm(SpeechCue cue) {
  g_armed   = cue;
  g_armedAt = millis();
}

// Waking from the power switch looks like a fresh boot, so Churpi gets
// to say hello again.
static inline void speechGreetAgain() { g_greeted = false; }

// Arms the greeting the first time Home is reached in this session.
static inline void speechFirstSight() {
  if (g_greeted) return;
  g_greeted = true;
  speechArm(CUE_GREET);
}


// What the pet's state calls for right now.
static SpeechCue speechCueNow() {
  if (petIsSick())    return CUE_SICK;
  if (petIsContent()) return CUE_CONTENT;

  // Whichever stat is lowest, and only once it is actually low. Home
  // picks its animation the same way, so the word and the picture agree
  // instead of describing two different moods.
  const PetStat worst = petLowest();
  if (petGet(worst) <= STAT_BAR_LOW) return kStatCue[worst];

  return CUE_IDLE;
}

// Least-seen candidate for one cue, or -1 if the cue has no usable rows.
// Strictly less-than, so the first row listed wins a tie and the table
// reads as "say this, unless they have already had it".
static int16_t speechPickFor(SpeechCue cue) {
  int16_t best     = -1;
  uint8_t bestSeen = 255;

  for (uint8_t i = 0; i < SPEECH_LINE_COUNT; i++) {
    if (SPEECH_LINES[i].cue != cue) continue;

    const int16_t w = wordIndexOf(SPEECH_LINES[i].word);
    if (w < 0) {
      // A row naming a word words.h does not have is a typo, not a new
      // word. Say so once and carry on with the rest of the cue.
      Serial.printf("speech: no such word '%s'\n", SPEECH_LINES[i].word);
      continue;
    }

    const uint8_t seen = progressSeen((uint8_t)w);
    if (seen < bestSeen) {
      bestSeen = seen;
      best     = w;
    }
  }
  return best;
}

// A word for a cue, with fallbacks: the cue's own rows, then the idle
// rows, then whatever the learning record is most behind on. The pet
// always has something to say.
static int16_t speechPick(SpeechCue cue) {
  int16_t w = speechPickFor(cue);
  if (w < 0 && cue != CUE_IDLE) w = speechPickFor(CUE_IDLE);
  if (w < 0) {
    uint8_t fallback = 0;
    progressPickLeastSeen(&fallback, 1);
    w = (int16_t)fallback;
  }
  return w;
}

// The single place speech turns into an exposure and resets the clock.
static int16_t speechTake(int16_t idx) {
  if (idx < 0) return -1;
  progressMarkSeen((uint8_t)idx);
  g_lastSpoke = millis();
  speechSchedule();
  Serial.printf("speech: %s = %s\n", WORDS[idx].word, WORDS[idx].meaning);
  return idx;
}

// Called every Home frame while nothing else is on screen. Returns a
// word index to say now, or -1, which is almost always.
static int16_t speechPoll() {
  const uint32_t now = millis();

  if (g_nextSpeak == 0) { speechSchedule(); }

  // An armed event goes stale: "mitho!" three minutes after the meal is
  // a non-sequitur, not a reaction.
  if (g_armed != CUE_COUNT && (now - g_armedAt) > SPEAK_ARM_MS) {
    g_armed = CUE_COUNT;
  }

  // Events jump the queue, but never in the same breath as the last
  // bubble and never in the frame the screen arrived in.
  if (g_armed != CUE_COUNT &&
      (now - g_armedAt) >= SPEAK_SETTLE_MS &&
      (now - g_lastSpoke) >= SPEAK_MIN_GAP_MS) {
    const SpeechCue cue = g_armed;
    g_armed = CUE_COUNT;
    return speechTake(speechPick(cue));
  }

  if ((int32_t)(now - g_nextSpeak) < 0) return -1;
  return speechTake(speechPick(speechCueNow()));
}

// B on Home: say something now. Takes the armed event if one is waiting,
// so a deliberate press gets the most relevant word rather than talking
// over it, and reschedules the next spontaneous line so the two do not
// arrive back to back.
static int16_t speechOnDemand() {
  SpeechCue cue = speechCueNow();
  if (g_armed != CUE_COUNT && (millis() - g_armedAt) <= SPEAK_ARM_MS) {
    cue = g_armed;
  }
  g_armed = CUE_COUNT;
  return speechTake(speechPick(cue));
}

#endif  // BHASAGOTCHI_SPEECH_H
