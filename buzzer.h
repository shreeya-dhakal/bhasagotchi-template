#ifndef BHASAGOTCHI_BUZZER_H
#define BHASAGOTCHI_BUZZER_H

#include <Arduino.h>
#include "config.h"
#include "settings.h"

// =====================================================================
//  buzzer.h — all sound, behind one function
//
//  chirp() is the only thing the rest of the firmware calls. To silence
//  the device entirely, set BUZZER_ENABLED to 0 in config.h and this
//  compiles down to nothing.
//
//  Passive buzzer on a 2N3904, so the waveform comes from tone(), which
//  is non-blocking — it queues to its own task and returns immediately.
//
//  The slide switch used to live here as a mute. It is a power switch
//  now, and belongs to power.h. There IS a software mute again, but it
//  is an owner setting rather than a pin: both entry points below bail
//  out when settingsSoundOn() is false, so a silenced device stays
//  silent without any screen knowing about sound.
// =====================================================================

static void buzzerBegin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  Serial.println("buzzer: ready");
}

// ---------------------------------------------------------------------
//  Melodies
//  A square wave is all tone() produces, which is exactly the 8-bit
//  sound we want. Notes are stepped by millis() — nothing blocks.
//
//  Edit MELODY_STARTUP freely: {frequency in Hz, duration in ms}, and a
//  frequency of 0 is a rest.
// ---------------------------------------------------------------------
struct Note {
  uint16_t freq;
  uint16_t ms;
};

// Equal temperament, octaves 5 and 6 — small speakers lose everything
// much below this.
enum : uint16_t {
  N_REST = 0,
  N_C5 = 523, N_D5 = 587, N_E5 = 659, N_F5 = 698,
  N_G5 = 784, N_A5 = 880, N_B5 = 988,
  N_C6 = 1047, N_D6 = 1175, N_E6 = 1319, N_G6 = 1568,
};

// A major pentatonic rise. Pentatonic because it is both the standard
// chiptune power-up shape and the scale most Nepali folk melody sits in,
// so it suits the device twice over.
static const Note MELODY_STARTUP[] = {
  {N_C5, 90}, {N_E5, 90}, {N_G5, 90}, {N_C6, 180},
  {N_A5, 90}, {N_C6, 300},
};
static const uint8_t MELODY_STARTUP_LEN =
    sizeof(MELODY_STARTUP) / sizeof(MELODY_STARTUP[0]);

// One per action, so the three feel different without needing speech.
// Rising = something was gained; that is the whole grammar here.
static const Note MELODY_FEED[] = {
  {N_G5, 70}, {N_C6, 150},
};
static const Note MELODY_PLAY[] = {
  {N_C6, 55}, {N_E6, 55}, {N_C6, 55}, {N_G6, 130},
};
static const Note MELODY_CARE[] = {
  {N_E6, 60}, {N_G6, 60}, {N_C6, 140},
};

// A gentle "no" - two falling notes. Deliberately not harsh: a learner
// getting a word wrong is the normal case, not a failure.
static const Note MELODY_WRONG[] = {
  {N_E5, 90}, {N_C5, 150},
};

// A favourite item. The same pentatonic rise as everything else, but it
// goes one step further up than any action tune does, so "she loved that"
// is audible as a tune that overshoots rather than as a different scale.
static const Note MELODY_LOVE[] = {
  {N_G5, 60}, {N_C6, 60}, {N_E6, 60}, {N_G6, 180},
};

// A disliked item. Two pitches alternating and going nowhere: the
// grammar here is that rising means gained, so a tune that refuses to
// rise reads as reluctance without having to sound unpleasant.
static const Note MELODY_SULK[] = {
  {N_D5, 90}, {N_C5, 90}, {N_D5, 90}, {N_C5, 200},
};

// All three stats above the threshold at once: the only success state
// the game has, and until now it was silent.
static const Note MELODY_CELEBRATE[] = {
  {N_C5, 90}, {N_E5, 90}, {N_G5, 90}, {N_C6, 90},
  {N_E6, 90}, {N_G6, 260},
};

#define MELODY(x) (x), (uint8_t)(sizeof(x) / sizeof((x)[0]))

static const Note *g_melody    = nullptr;
static uint8_t     g_melodyLen = 0;
static uint8_t     g_melodyIdx = 0;
static uint32_t    g_melodyNext = 0;

static void melodyStart(const Note *notes, uint8_t len) {
#if BUZZER_ENABLED
  if (!settingsSoundOn()) return;
  g_melody     = notes;
  g_melodyLen  = len;
  g_melodyIdx  = 0;
  g_melodyNext = millis();
#endif
}

static inline bool melodyPlaying() { return g_melody != nullptr; }

// Call every loop. Starts each note when the previous one's slot ends.
static void melodyUpdate() {
#if BUZZER_ENABLED
  // Switched off part-way through a jingle: abandon the rest of it. The
  // note already sounding has its own duration and expires by itself,
  // which is quieter than reaching for noTone() from here.
  if (!settingsSoundOn()) { g_melody = nullptr; return; }

  if (!g_melody || (int32_t)(millis() - g_melodyNext) < 0) return;

  if (g_melodyIdx >= g_melodyLen) {
    g_melody = nullptr;
    return;
  }

  const Note &n = g_melody[g_melodyIdx++];
  if (n.freq != N_REST) {
    // Sound for slightly less than the slot, so the gap separates notes.
    tone(PIN_BUZZER, n.freq, (n.ms > NOTE_GAP_MS) ? n.ms - NOTE_GAP_MS : n.ms);
  }
  g_melodyNext = millis() + n.ms;
#endif
}


// The one function. Short — it is a chirp, not a beep.
static inline void chirp() {
#if BUZZER_ENABLED
  if (!settingsSoundOn()) return;
  // One tone generator, so a chirp would cut the jingle off mid-note.
  if (melodyPlaying()) return;
  tone(PIN_BUZZER, CHIRP_FREQ_HZ, CHIRP_MS);
#endif
}

#endif  // BHASAGOTCHI_BUZZER_H
