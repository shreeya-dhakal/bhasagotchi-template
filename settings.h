#ifndef BHASAGOTCHI_SETTINGS_H
#define BHASAGOTCHI_SETTINGS_H

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

// =====================================================================
//  settings.h — the owner's preferences
//
//  Everything that makes one device different from another identical
//  one: the pet's name, whether it makes a noise, and how hard the game
//  pushes. Persisted to NVS with a magic+version blob, same shape as
//  pet.h and progress.h, in its own namespace so clearing one does not
//  touch the others.
//
//  Read-only accessors are what the rest of the firmware calls:
//    settingsPetName()    the name, or config.h's PET_NAME if unnamed
//    settingsSoundOn()    gates every call in buzzer.h
//    settingsPaceScale()  the one number pet.h multiplies decay by
//
//  The pet is not renameable on device. config.h's PET_NAME is the
//  name, everywhere. The picker that used to offer ten candidates is
//  gone, and with it the stored name: one fewer thing in NVS, one fewer
//  screen, and the splash now goes straight to Home.
// =====================================================================

enum PetPace : uint8_t {
  PACE_GENTLE = 0,
  PACE_NORMAL = 1,
  PACE_BRISK  = 2,
  PACE_COUNT  = 3,
};

static const char *kPaceNames[PACE_COUNT] = {"Gentle", "Normal", "Brisk"};

static const uint32_t SETTINGS_MAGIC   = 0x53455431UL;  // "SET1"

// Bumped when the name fields came out. An old blob is a different size
// and a different version, so it is rejected and the device starts from
// defaults once. Sound and pace are all that is lost; words, progress
// and the pet live in their own namespaces and are untouched.
static const uint8_t  SETTINGS_VERSION = 2;

struct SettingsBlob {
  uint32_t magic;
  uint8_t  version;
  uint8_t  sound;
  uint8_t  pace;
};

static Preferences g_setPrefs;
static bool        g_setSound = true;
static uint8_t     g_setPace  = PACE_NORMAL;

static void settingsSave() {
  SettingsBlob b;
  memset(&b, 0, sizeof(b));
  b.magic   = SETTINGS_MAGIC;
  b.version = SETTINGS_VERSION;
  b.sound   = g_setSound ? 1 : 0;
  b.pace    = g_setPace;

  g_setPrefs.putBytes("s", &b, sizeof(b));
  Serial.printf("settings: saved sound=%u pace=%s\n",
                (unsigned)b.sound, kPaceNames[g_setPace]);
}

// No save here: a first boot leaves NVS alone until the owner actually
// changes something.
static void settingsBegin() {
  if (!g_setPrefs.begin("bhasaset", false)) {
    Serial.println("settings: NVS open FAILED — defaults, not persisted");
    return;
  }

  SettingsBlob b;
  const size_t n = g_setPrefs.getBytes("s", &b, sizeof(b));

  if (n == sizeof(b) && b.magic == SETTINGS_MAGIC &&
      b.version == SETTINGS_VERSION) {
    g_setSound = (b.sound != 0);
    g_setPace  = (b.pace < PACE_COUNT) ? b.pace : PACE_NORMAL;
    Serial.printf("settings: loaded sound=%u pace=%s\n",
                  (unsigned)b.sound, kPaceNames[g_setPace]);
  } else {
    Serial.println("settings: no valid save — first run");
  }
}

// Kept as a function rather than using PET_NAME directly at every call
// site, so the pet's name stays one name in one place.
static inline const char *settingsPetName() { return PET_NAME; }

static inline bool settingsSoundOn() { return g_setSound; }
static inline uint8_t settingsPace() { return g_setPace; }
static inline const char *settingsPaceName() { return kPaceNames[g_setPace]; }

// Percent multiplier on every DECAY_*_MS. One number, applied in one
// place (petDecayMs in pet.h), so changing the pace cannot drift the
// three stats out of proportion with each other.
static inline uint16_t settingsPaceScale() { return kPacePercent[g_setPace]; }

static inline void settingsSetSound(bool on) {
  g_setSound = on;
  settingsSave();
}

static inline void settingsSetPace(uint8_t pace) {
  g_setPace = (pace < PACE_COUNT) ? pace : PACE_NORMAL;
  settingsSave();
}

#endif  // BHASAGOTCHI_SETTINGS_H
