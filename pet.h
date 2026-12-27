#ifndef BHASAGOTCHI_PET_H
#define BHASAGOTCHI_PET_H

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "settings.h"

// =====================================================================
//  pet.h — the three stats
//
//  Real decay and NVS persistence live here and nowhere else. Every
//  screen reads and writes through the accessors below, so this file
//  changed at stage 10 and no other did.
//
//  Decay is millis()-based, rates in config.h. Saves go to NVS via
//  Preferences every NVS_SAVE_INTERVAL_MS and on every action.
//
//  Two honest limits:
//    - millis() includes time spent in light sleep, so the pet does keep
//      getting hungry while the slide switch is off. That is deliberate:
//      it is a tamagotchi.
//    - a full power cycle loses the elapsed time, because there is no
//      RTC battery. Stats reload exactly as saved; the time in between
//      simply did not happen. Fixing that needs a clock chip.
// =====================================================================


// ---------------------------------------------------------------------
//  EDIT ME — values used on the very first boot, or after the NVS blob
//  is cleared or fails to validate. Afterwards the saved values win.
// ---------------------------------------------------------------------
static const uint8_t PET_START_HUNGER      = 95;
static const uint8_t PET_START_ENERGY      = 93;
static const uint8_t PET_START_CLEANLINESS = 92;


enum PetStat : uint8_t {
  STAT_HUNGER      = 0,   // raised by Feed
  STAT_ENERGY      = 1,   // raised by Play
  STAT_CLEANLINESS = 2,   // raised by Care
  STAT_COUNT       = 3,
};

static const char *kStatNames[STAT_COUNT] = {"Hunger", "Energy", "Clean"};

// One millisecond interval per stat, per 1% lost. Indexed by PetStat.
static const uint32_t kDecayMs[STAT_COUNT] = {
  DECAY_HUNGER_MS,
  DECAY_ENERGY_MS,
  DECAY_CLEANLINESS_MS,
};

// The config rate stretched by the owner's chosen pace. The only place
// decay speed is decided: petTick() asks for an interval and does not
// know that a setting exists, so the Settings screen cannot grow a
// second copy of the decay rules.
static inline uint32_t petDecayMs(uint8_t stat) {
  return (uint32_t)((uint64_t)kDecayMs[stat] * settingsPaceScale() / 100);
}

static uint8_t g_stat[STAT_COUNT];

// --- persistence ------------------------------------------------------
// Magic and version let a future layout change be detected instead of
// being read as garbage.
static const uint32_t PET_NVS_MAGIC   = 0x42484147UL;  // "BHAG"
static const uint8_t  PET_NVS_VERSION = 2;   // v2 added the sick flag

struct PetBlob {
  uint32_t magic;
  uint8_t  version;
  uint8_t  stat[STAT_COUNT];
  uint8_t  sick;
};

static Preferences g_prefs;
static uint32_t    g_lastDecay[STAT_COUNT];
static uint32_t    g_lastSave = 0;
static bool        g_dirty    = false;
static bool        g_sick     = false;


static void petDefaults() {
  g_stat[STAT_HUNGER]      = PET_START_HUNGER;
  g_stat[STAT_ENERGY]      = PET_START_ENERGY;
  g_stat[STAT_CLEANLINESS] = PET_START_CLEANLINESS;
  // Defaults means all of it. A fresh pet on full stats that is still
  // flagged unwell would be stuck: nothing is at zero to explain it.
  g_sick = false;
}

// Writes only when something actually changed, to spare the flash.
static void petSave() {
  if (!g_dirty) return;

  PetBlob b;
  b.magic   = PET_NVS_MAGIC;
  b.version = PET_NVS_VERSION;
  for (uint8_t i = 0; i < STAT_COUNT; i++) b.stat[i] = g_stat[i];
  b.sick = g_sick ? 1 : 0;

  const size_t n = g_prefs.putBytes("stats", &b, sizeof(b));
  g_lastSave = millis();
  g_dirty    = false;

  Serial.printf("pet: saved %u/%u/%u (%u bytes)\n",
                g_stat[0], g_stat[1], g_stat[2], (unsigned)n);
}

static void petBegin() {
  // Read-write namespace. Opening cannot fail in a way we can recover
  // from, so fall back to defaults and carry on unsaved rather than hang.
  if (!g_prefs.begin("bhasagotchi", false)) {
    Serial.println("pet: NVS open FAILED — running without persistence");
    petDefaults();
  } else {
    PetBlob b;
    const size_t n = g_prefs.getBytes("stats", &b, sizeof(b));

    if (n == sizeof(b) && b.magic == PET_NVS_MAGIC && b.version == PET_NVS_VERSION) {
      for (uint8_t i = 0; i < STAT_COUNT; i++) {
        g_stat[i] = (b.stat[i] > STAT_MAX) ? STAT_MAX : b.stat[i];
      }
      g_sick = (b.sick != 0);
      Serial.printf("pet: loaded %u/%u/%u from NVS%s\n",
                    g_stat[0], g_stat[1], g_stat[2], g_sick ? " (unwell)" : "");
    } else {
      petDefaults();
      Serial.printf("pet: no valid save (%u bytes) — using defaults %u/%u/%u\n",
                    (unsigned)n, g_stat[0], g_stat[1], g_stat[2]);
      g_dirty = true;
      petSave();
    }
  }

  const uint32_t now = millis();
  for (uint8_t i = 0; i < STAT_COUNT; i++) g_lastDecay[i] = now;
  g_lastSave = now;
}

static inline uint8_t petGet(PetStat s) { return g_stat[s]; }

static inline const char *petStatName(PetStat s) { return kStatNames[s]; }

static void petSet(PetStat s, int16_t v) {
  if (v < 0) v = 0;
  if (v > STAT_MAX) v = STAT_MAX;
  if (g_stat[s] == (uint8_t)v) return;
  g_stat[s] = (uint8_t)v;
  g_dirty   = true;
}

// Deliberate changes — feeding, playing, the test combo — save at once.
// Decay does not come through here; see petTick().
static inline bool petIsSick() { return g_sick; }

// Zero on any stat makes the pet unwell; every stat must come back above
// SICK_RECOVER to clear it. That asymmetry is the point - neglect costs
// more to undo than it did to cause.
static void petUpdateSick() {
  if (!g_sick) {
    for (uint8_t i = 0; i < STAT_COUNT; i++) {
      if (g_stat[i] == 0) {
        g_sick = true;
        g_dirty = true;
        Serial.println("pet: unwell");
        return;
      }
    }
    return;
  }

  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    if (g_stat[i] < SICK_RECOVER) return;
  }
  g_sick = false;
  g_dirty = true;
  Serial.println("pet: recovered");
}

static inline void petAdd(PetStat s, int16_t delta) {
  petSet(s, (int16_t)g_stat[s] + delta);
  petUpdateSick();
  petSave();
}

// Decay, plus the periodic save. Called every loop.
//
// Steps are computed by division rather than a loop: after a long spell
// in light sleep the elapsed time can be many intervals, and a while
// loop would spin through them one at a time.
static void petTick() {
  const uint32_t now = millis();

  // Decay pauses while unwell. Letting it continue could put recovery
  // permanently out of reach, which is punishment rather than stakes.
  if (g_sick) {
    for (uint8_t i = 0; i < STAT_COUNT; i++) g_lastDecay[i] = now;
    petUpdateSick();
    if (g_dirty && (now - g_lastSave) >= NVS_SAVE_INTERVAL_MS) petSave();
    return;
  }

  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    const uint32_t rate = petDecayMs(i);
    if (rate == 0) continue;

    const uint32_t steps = (now - g_lastDecay[i]) / rate;
    if (steps == 0) continue;

    g_lastDecay[i] += steps * rate;
    if (g_stat[i] == 0) continue;

    const uint8_t drop = (steps > STAT_MAX) ? STAT_MAX : (uint8_t)steps;
    g_stat[i] = (drop >= g_stat[i]) ? 0 : (uint8_t)(g_stat[i] - drop);
    g_dirty   = true;
  }

  // Decaying to zero has to make the pet unwell too, not just being
  // drained by an action. Without this the state could only ever be
  // reached through petAdd(), which is the path nobody takes by
  // neglect - and neglect is the whole point of it.
  petUpdateSick();

  if (g_dirty && (now - g_lastSave) >= NVS_SAVE_INTERVAL_MS) petSave();
}

static PetStat petLowest() {
  PetStat lowest = STAT_HUNGER;
  for (uint8_t i = 1; i < STAT_COUNT; i++) {
    if (g_stat[i] < g_stat[lowest]) lowest = (PetStat)i;
  }
  return lowest;
}

static bool petAllAbove(uint8_t threshold) {
  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    if (g_stat[i] <= threshold) return false;
  }
  return true;
}

static inline bool petIsContent() { return petAllAbove(STAT_HAPPY_ABOVE); }

// Test hook for the A+C combo: knock the weakest stat down so the state
// changes can be exercised on battery, away from a serial monitor.
//
// Targets the lowest *non-zero* stat. Once a stat bottoms out at 0 it
// would otherwise stay the lowest forever and further triggers would do
// nothing, so you could never drive the other two down. Change this back
// to petLowest() if you want the strictly literal behaviour.
#endif  // BHASAGOTCHI_PET_H
