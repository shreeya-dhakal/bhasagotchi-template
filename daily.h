#ifndef BHASAGOTCHI_DAILY_H
#define BHASAGOTCHI_DAILY_H

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "words.h"
#include "progress.h"

// =====================================================================
//  daily.h — today's goal, and the run of days that met it
//
//  "Learned" is progressKnown() and nothing else. Today's count is
//  derived rather than tallied: the set of words already known when the
//  day began is persisted as a bitmask, and today's words are the ones
//  known now that were not known then. Nothing can be counted twice,
//  re-answering a known word adds nothing, and a word that slips back
//  below RECALL_TO_KNOW quietly stops counting for the day.
//
//  THE HONEST LIMITATION
//  There is no RTC and no network, so the firmware cannot know what day
//  it is. A "day" here is DAY_LENGTH_MS of time the device actually
//  lived through: millis() keeps running across light sleep, so a device
//  whose switch is off overnight still ages a real day, the same
//  assumption pet.h's decay already makes. Time spent fully powered
//  down does not exist — the day clock is saved to NVS and resumes from
//  where it was saved, losing up to DAILY_SAVE_INTERVAL_MS per cut.
//
//  That pessimism is the point. A power cycle is deliberately NOT
//  treated as a new day, because a battery pulled overnight and a reset
//  ten seconds ago are the same event from in here, and guessing would
//  hand out streaks for rebooting. So the clock only ever runs slow:
//  this can fail to notice a day that passed, but it never claims a day
//  it did not watch go by.
// =====================================================================

static const uint32_t DAILY_MAGIC   = 0x44415931UL;  // "DAY1"
static const uint8_t  DAILY_VERSION = 1;

// One bit per word. 30 words is four bytes; it is sized from WORD_COUNT
// so adding words needs no edit here, only a version bump if the blob
// layout itself ever changes.
static const uint8_t DAILY_MASK_BYTES = (uint8_t)((WORD_COUNT + 7) / 8);

struct DailyBlob {
  uint32_t magic;
  uint8_t  version;
  uint8_t  count;        // WORD_COUNT when written; a changed list voids the mask
  uint8_t  celebrated;   // today's goal has already been acknowledged
  uint32_t dayMs;        // how far the clock has got into the current day
  uint16_t streak;
  uint16_t best;
  uint8_t  startKnown[DAILY_MASK_BYTES];
};

static Preferences g_dayPrefs;
static uint32_t    g_dayMs    = 0;
static uint32_t    g_dayMark  = 0;   // millis() at the last clock advance
static uint32_t    g_daySaved = 0;
static uint16_t    g_streak   = 0;
static uint16_t    g_best     = 0;
static bool        g_dayCelebrated  = false;
static bool        g_dayGoalJustMet = false;
static uint8_t     g_dayStartKnown[DAILY_MASK_BYTES];

static inline bool dailyKnownAtDayStart(uint8_t i) {
  return (g_dayStartKnown[i >> 3] >> (i & 7)) & 1;
}

static void dailySnapshotKnown() {
  memset(g_dayStartKnown, 0, DAILY_MASK_BYTES);
  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    if (progressKnown(i)) g_dayStartKnown[i >> 3] |= (uint8_t)(1u << (i & 7));
  }
}

static uint8_t dailyLearnedToday() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < WORD_COUNT; i++) {
    if (progressKnown(i) && !dailyKnownAtDayStart(i)) n++;
  }
  return n;
}

static inline bool     dailyGoalMet() { return dailyLearnedToday() >= DAILY_GOAL_WORDS; }
static inline uint16_t dailyStreak()  { return g_streak; }
static inline uint16_t dailyBest()    { return g_best; }

// Taken by the main loop, like powerTakeWake(), so the celebration and
// its melody stay in one place instead of being fired from here.
static inline bool dailyTakeGoalJustMet() {
  if (!g_dayGoalJustMet) return false;
  g_dayGoalJustMet = false;
  return true;
}

static void dailySave() {
  DailyBlob b;
  b.magic      = DAILY_MAGIC;
  b.version    = DAILY_VERSION;
  b.count      = WORD_COUNT;
  b.celebrated = g_dayCelebrated ? 1 : 0;
  b.dayMs      = g_dayMs;
  b.streak     = g_streak;
  b.best       = g_best;
  memcpy(b.startKnown, g_dayStartKnown, DAILY_MASK_BYTES);

  g_dayPrefs.putBytes("d", &b, sizeof(b));
  g_daySaved = millis();
}

// Call after progressBegin(): a fresh or invalid blob snapshots whatever
// is already known, so a vocabulary learned last week does not all land
// in today's column.
static void dailyBegin() {
  dailySnapshotKnown();
  g_dayMark  = millis();
  g_daySaved = g_dayMark;

  if (!g_dayPrefs.begin("bhasaday", false)) {
    Serial.println("daily: NVS open FAILED — streak will not persist");
    return;
  }

  DailyBlob b;
  const size_t n = g_dayPrefs.getBytes("d", &b, sizeof(b));

  if (n == sizeof(b) && b.magic == DAILY_MAGIC &&
      b.version == DAILY_VERSION && b.count == WORD_COUNT) {
    g_dayMs         = b.dayMs;
    g_streak        = b.streak;
    g_best          = b.best;
    g_dayCelebrated = (b.celebrated != 0);
    memcpy(g_dayStartKnown, b.startKnown, DAILY_MASK_BYTES);
    Serial.printf("daily: %u/%u today, streak %u (best %u)\n",
                  dailyLearnedToday(), DAILY_GOAL_WORDS, g_streak, g_best);
  } else {
    if (n) Serial.println("daily: saved data does not match words.h — reset");
    dailySave();
  }
}

static void dailyRollover() {
  const bool met = dailyGoalMet();

  if (met) {
    if (g_streak < 0xFFFF) g_streak++;
    if (g_streak > g_best) g_best = g_streak;
  } else {
    g_streak = 0;   // consecutive means consecutive
  }

  dailySnapshotKnown();
  g_dayCelebrated = false;
  Serial.printf("daily: day over, goal %s, streak %u (best %u)\n",
                met ? "met" : "missed", g_streak, g_best);
}

// Called every loop. Nothing blocks; the clock is pure millis() arithmetic.
static void dailyTick() {
  const uint32_t now = millis();
  g_dayMs  += now - g_dayMark;   // unsigned, so the millis() wrap is harmless
  g_dayMark = now;

  // Latched rather than recomputed, so one noise per day: the count can
  // go down again, and celebrating every time it crosses back would turn
  // a milestone into a rattle.
  if (!g_dayCelebrated && dailyGoalMet()) {
    g_dayCelebrated  = true;
    g_dayGoalJustMet = true;
    Serial.printf("daily: goal met with %u words\n", dailyLearnedToday());
    dailySave();
  }

  // A loop that comes back to a clock already several days along steps
  // through them one at a time. Each rollover resnapshots, so only the
  // first can count as met and the rest break the streak — which is the
  // right answer for days nobody was there for.
  while (g_dayMs >= DAY_LENGTH_MS) {
    g_dayMs -= DAY_LENGTH_MS;
    dailyRollover();
    dailySave();
  }

  if ((now - g_daySaved) >= DAILY_SAVE_INTERVAL_MS) dailySave();
}

#endif  // BHASAGOTCHI_DAILY_H
