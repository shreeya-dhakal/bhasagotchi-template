#ifndef BHASAGOTCHI_EVENTS_H
#define BHASAGOTCHI_EVENTS_H

#include <Arduino.h>
#include <esp_random.h>
#include "config.h"
#include "pet.h"
#include "words.h"
#include "progress.h"
#include "buzzer.h"

// =====================================================================
//  events.h — small things that happen on their own
//
//  Churpi finds a fish, dozes in the sun, rolls in the snow. Nothing
//  here is triggered by a button: the whole value of an event is that
//  the player did not ask for it.
//
//  Each row:
//    word   romanized Nepali, which MUST already exist in words.h -
//           an event is another chance to meet a word.
//    line   what happened, in English, phrased so it contains the
//           word's meaning. "hiun / rolled in the snow" teaches hiun
//           without needing a separate gloss line.
//    stat   which stat it moves, and
//    delta  by how much. Negative is allowed; so is 0, for an event
//           that is purely a moment.
//    tune   reusing the action melodies, so a new event needs no new
//           sound unless you want one.
//
//  Adding an event is one line. EVENT_COUNT is computed.
//
//  Rarity and the two bans - never mid-action, never while unwell - are
//  in eventPoll() below, not in the table.
// =====================================================================

struct PetEvent {
  const char *word;
  const char *line;
  PetStat     stat;
  int8_t      delta;
  const Note *tune;
  uint8_t     tuneLen;
};

static const PetEvent EVENTS[] = {
  {"machha", "found a fish",         STAT_HUNGER,       6, MELODY(MELODY_FEED)},
  {"ghaam",  "dozed in the sun",     STAT_ENERGY,      10, MELODY(MELODY_CARE)},
  {"charo",  "chased a bird",        STAT_ENERGY,       8, MELODY(MELODY_PLAY)},
  {"hiun",   "rolled in the snow",   STAT_CLEANLINESS, -8, MELODY(MELODY_WRONG)},
  {"khola",  "splashed in the stream", STAT_CLEANLINESS, 7, MELODY(MELODY_CARE)},
  {"phul",   "brought you a flower", STAT_HUNGER,       0, MELODY(MELODY_PLAY)},
};
static const uint8_t EVENT_COUNT = sizeof(EVENTS) / sizeof(EVENTS[0]);

static uint32_t g_eventNextRoll = 0;
static uint32_t g_eventQuietTil = 0;

static void eventsBegin() {
  const uint32_t now = millis();
  g_eventNextRoll = now + EVENT_CHECK_MS;
  // Quiet to begin with, so the first thing a boot shows is the pet and
  // not a bubble about a fish.
  g_eventQuietTil = now + EVENT_MIN_GAP_MS;
}

// Applies the event and makes the noise. Separate from the picking so
// the simulator can stage one without waiting for the dice.
static void eventFire(uint8_t i) {
  const PetEvent &e = EVENTS[i];
  if (e.delta) petAdd(e.stat, (int16_t)e.delta);
  melodyStart(e.tune, e.tuneLen);

  // An event puts a word in front of the player, so it counts as an
  // exposure like the Home bubble and the action card do.
  const int16_t w = wordIndexOf(e.word);
  if (w >= 0) progressMarkSeen((uint8_t)w);

  Serial.printf("event: %s (%s) %+d %s\n", e.word, e.line, (int)e.delta,
                petStatName(e.stat));
}

// Rolls at most once every EVENT_CHECK_MS and returns the event that
// fired, or -1. `allowed` is the caller's own gate: Home passes false
// unless the pet is simply standing there, which is what keeps an event
// out of an action, a list, a word bubble or a transition. Only Home
// calls this, so there is no screen an event can interrupt.
static int8_t eventPoll(bool allowed) {
  const uint32_t now = millis();
  if ((int32_t)(now - g_eventNextRoll) < 0) return -1;
  g_eventNextRoll = now + EVENT_CHECK_MS;

  // Unwell outranks everything: the player has one job, and a cheerful
  // bubble over an unwell pet - or a nudge to a stat they are trying to
  // read - gets in the way of it.
  if (!allowed || petIsSick()) return -1;
  if ((int32_t)(now - g_eventQuietTil) < 0) return -1;
  if ((esp_random() % 100) >= EVENT_CHANCE_PCT) return -1;

  // A few tries, skipping anything that would knock a stat near zero.
  // An event is a small nuisance at worst; making the pet unwell has to
  // stay the player's own doing.
  for (uint8_t tries = 0; tries < 4; tries++) {
    const uint8_t i = (uint8_t)(esp_random() % EVENT_COUNT);
    const PetEvent &e = EVENTS[i];
    if (e.delta < 0 &&
        petGet(e.stat) < (uint8_t)(-e.delta) + EVENT_FLOOR) continue;

    eventFire(i);
    g_eventQuietTil = now + EVENT_MIN_GAP_MS;
    return (int8_t)i;
  }
  return -1;
}

#endif  // BHASAGOTCHI_EVENTS_H
