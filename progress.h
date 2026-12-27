#ifndef BHASAGOTCHI_PROGRESS_H
#define BHASAGOTCHI_PROGRESS_H

#include <Arduino.h>
#include <Preferences.h>
#include <esp_random.h>
#include "config.h"
#include "words.h"

// =====================================================================
//  progress.h — what the learner has seen and what they can recall
//
//  Two counters per word, persisted to NVS:
//    seen     how many times the word has been put in front of them
//    correct  how many times they have recalled its meaning
//
//  A word counts as learned at RECALL_TO_KNOW correct answers. Words
//  with the fewest exposures are offered first, so the vocabulary is
//  worked through rather than resampled at random - which is what made
//  the old Learn screen a shuffler rather than a teacher.
//
//  This is the only file that decides which words come up.
// =====================================================================

static const uint32_t PROGRESS_MAGIC   = 0x50524731UL;  // "PRG1"
static const uint8_t  PROGRESS_VERSION = 2;   // v2: words regrouped, indices moved

struct ProgressBlob {
  uint32_t magic;
  uint8_t  version;
  uint8_t  count;
  uint8_t  seen[WORD_COUNT];
  uint8_t  correct[WORD_COUNT];
};

static Preferences g_progPrefs;
static uint8_t     g_seen[WORD_COUNT];
static uint8_t     g_correct[WORD_COUNT];
static bool        g_progDirty = false;
static uint32_t    g_progSaved = 0;

static void progressSave() {
  if (!g_progDirty) return;

  ProgressBlob b;
  b.magic = PROGRESS_MAGIC;
  b.version = PROGRESS_VERSION;
  b.count = WORD_COUNT;
  memcpy(b.seen, g_seen, WORD_COUNT);
  memcpy(b.correct, g_correct, WORD_COUNT);

  g_progPrefs.putBytes("p", &b, sizeof(b));
  g_progDirty = false;
  g_progSaved = millis();
}

static void progressBegin() {
  memset(g_seen, 0, sizeof(g_seen));
  memset(g_correct, 0, sizeof(g_correct));

  if (!g_progPrefs.begin("bhasaprog", false)) {
    Serial.println("progress: NVS open FAILED — not persisting");
    return;
  }

  ProgressBlob b;
  const size_t n = g_progPrefs.getBytes("p", &b, sizeof(b));

  // A changed word list invalidates the arrays: index i no longer means
  // the same word, so start over rather than report nonsense.
  if (n == sizeof(b) && b.magic == PROGRESS_MAGIC &&
      b.version == PROGRESS_VERSION && b.count == WORD_COUNT) {
    memcpy(g_seen, b.seen, WORD_COUNT);
    memcpy(g_correct, b.correct, WORD_COUNT);
  } else if (n) {
    Serial.println("progress: saved data does not match words.h — reset");
  }
  g_progSaved = millis();
}

// Called every loop; writes at most once per NVS_SAVE_INTERVAL_MS.
static inline void progressTick() {
  if (g_progDirty && (millis() - g_progSaved) >= NVS_SAVE_INTERVAL_MS) {
    progressSave();
  }
}

// Wipe every record. Behind a confirmation on the Settings screen,
// because there is no undo: this is the only thing on the device that
// took weeks to earn.
static void progressReset() {
  memset(g_seen, 0, sizeof(g_seen));
  memset(g_correct, 0, sizeof(g_correct));
  g_progDirty = true;
  progressSave();
  Serial.println("progress: reset");
}

static inline uint8_t progressSeen(uint8_t i)    { return i < WORD_COUNT ? g_seen[i] : 0; }
static inline uint8_t progressCorrect(uint8_t i) { return i < WORD_COUNT ? g_correct[i] : 0; }

static inline bool progressKnown(uint8_t i) {
  return progressCorrect(i) >= RECALL_TO_KNOW;
}

static uint8_t progressLearned() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < WORD_COUNT; i++) if (progressKnown(i)) n++;
  return n;
}

static void progressMarkSeen(uint8_t i) {
  if (i >= WORD_COUNT) return;
  if (g_seen[i] < 255) g_seen[i]++;
  g_progDirty = true;
}

static void progressMarkAnswer(uint8_t i, bool right) {
  if (i >= WORD_COUNT) return;
  if (right) {
    if (g_correct[i] < 255) g_correct[i]++;
  } else if (g_correct[i] > 0) {
    g_correct[i]--;            // forgetting is allowed; it costs one step
  }
  g_progDirty = true;
  progressSave();              // answers are rare and worth keeping
}

// A word is worth testing once it has been shown a few times and is not
// yet known. Below that it would be a guess, not recall.
static inline bool progressDueForRecall(uint8_t i) {
  return progressSeen(i) >= RECALL_AFTER_SEEN && !progressKnown(i);
}

// Pick `want` distinct words, preferring the least seen. Candidates are
// everything within one exposure of the minimum, shuffled, so the order
// still varies between visits.
static uint8_t progressPickLeastSeen(uint8_t *out, uint8_t want) {
  if (want > WORD_COUNT) want = WORD_COUNT;

  uint8_t pool[WORD_COUNT];
  uint8_t n = 0;

  for (uint8_t slack = 0; slack < 255 && n < want; slack++) {
    uint8_t lowest = 255;
    for (uint8_t i = 0; i < WORD_COUNT; i++) {
      if (g_seen[i] < lowest) lowest = g_seen[i];
    }
    n = 0;
    for (uint8_t i = 0; i < WORD_COUNT && n < WORD_COUNT; i++) {
      if (g_seen[i] <= lowest + slack) pool[n++] = i;
    }
    if (n >= want) break;
  }

  // Partial Fisher-Yates: no repeats, and it cannot spin.
  for (uint8_t i = 0; i < want && i < n; i++) {
    const uint8_t j = (uint8_t)(i + esp_random() % (n - i));
    const uint8_t t = pool[i]; pool[i] = pool[j]; pool[j] = t;
    out[i] = pool[i];
  }
  return (want < n) ? want : n;
}

// Worth reviewing: put in front of the learner at least once and still
// not learned. A word answered wrong always lands here too — a wrong
// answer costs a correct, so it cannot stay at RECALL_TO_KNOW.
static inline bool progressNeedsReview(uint8_t i) {
  return progressSeen(i) > 0 && !progressKnown(i);
}

static uint8_t progressReviewCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < WORD_COUNT; i++) if (progressNeedsReview(i)) n++;
  return n;
}

// Review order is most-seen first: a word shown five times and still not
// recalled is the one actually costing the learner, not the one seen
// once. Deliberately not shuffled — the order IS the priority.
static uint8_t progressPickReview(uint8_t *out, uint8_t want) {
  uint8_t n = 0;
  for (uint16_t seen = 255; seen > 0 && n < want; seen--) {
    for (uint8_t i = 0; i < WORD_COUNT && n < want; i++) {
      if (progressNeedsReview(i) && g_seen[i] == seen) out[n++] = i;
    }
  }
  return n;
}

// A wrong answer for a quiz: any other word, avoiding duplicates.
static uint8_t progressDistractor(uint8_t correctIdx, const uint8_t *used, uint8_t usedN) {
  for (uint8_t tries = 0; tries < 40; tries++) {
    const uint8_t c = (uint8_t)(esp_random() % WORD_COUNT);
    if (c == correctIdx) continue;
    bool clash = false;
    for (uint8_t i = 0; i < usedN; i++) if (used[i] == c) clash = true;
    if (!clash) return c;
  }
  return (uint8_t)((correctIdx + 1) % WORD_COUNT);
}

#endif  // BHASAGOTCHI_PROGRESS_H
