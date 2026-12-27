#ifndef BHASAGOTCHI_TUTORIAL_H
#define BHASAGOTCHI_TUTORIAL_H

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "ui.h"

// =====================================================================
//  tutorial.h — the first run, taught by doing
//
//  Four beats, each a single instruction overlaid on the REAL screen it
//  refers to. There are no tutorial screens: a parallel set would drift
//  from the real ones the first time a layout changed, and then the
//  tutorial would be teaching a device that no longer exists.
//
//  A beat advances when the player does the thing, not when they press
//  on through text. By the end they have fed Churpi and seen a word,
//  which is the whole loop.
//
//  Skipping is in Settings rather than on a button here: every button
//  already means something on the screen underneath, and stealing one
//  would teach the wrong mapping during the exact minute the player is
//  learning the mapping.
// =====================================================================

struct TutorialBeat {
  Screen      where;   // the screen this instruction belongs to
  const char *line;
};

static const TutorialBeat TUTORIAL[] = {
  {SCR_HOME, "Churpi needs you. Press A"},
  {SCR_MENU, "Choose Feed"},
  {SCR_FEED, "Pick something to eat"},
  // No banner on the last beat: the word and its meaning are already on
  // screen, and a label over them would cover the thing being explained.
  {SCR_FEED, nullptr},
};
static const uint8_t TUTORIAL_BEATS = sizeof(TUTORIAL) / sizeof(TUTORIAL[0]);

static const uint32_t TUTORIAL_MAGIC   = 0x54555431UL;  // "TUT1"
static const uint8_t  TUTORIAL_VERSION = 1;

static Preferences g_tutPrefs;
static uint8_t     g_tutBeat = 0;
static bool        g_tutDone = false;

static void tutorialSave() {
  const uint32_t blob[2] = {TUTORIAL_MAGIC,
                            (uint32_t)((TUTORIAL_VERSION << 8) | (g_tutDone ? 1 : 0))};
  g_tutPrefs.putBytes("t", blob, sizeof(blob));
}

static void tutorialBegin() {
  if (!g_tutPrefs.begin("bhasatut", false)) {
    g_tutDone = true;               // cannot remember, so do not nag
    return;
  }
  uint32_t blob[2] = {0, 0};
  const size_t n = g_tutPrefs.getBytes("t", blob, sizeof(blob));
  const bool valid = (n == sizeof(blob)) && (blob[0] == TUTORIAL_MAGIC) &&
                     ((blob[1] >> 8) == TUTORIAL_VERSION);
  g_tutDone = valid && (blob[1] & 1);
  g_tutBeat = 0;
  Serial.printf("tutorial: %s\n", g_tutDone ? "already done" : "first run");
}

static inline bool tutorialActive() { return !g_tutDone; }

static void tutorialFinish() {
  if (g_tutDone) return;
  g_tutDone = true;
  tutorialSave();
  Serial.println("tutorial: finished");
}

static void tutorialReplay() {
  g_tutDone = false;
  g_tutBeat = 0;
  tutorialSave();
}

// Called every loop with what the player is actually looking at and
// whether they have just chosen something to feed. The tutorial only
// ever moves forward, and only on the real event.
static void tutorialObserve(Screen now, bool feeding) {
  if (g_tutDone) return;

  switch (g_tutBeat) {
    case 0: if (now == SCR_MENU) g_tutBeat = 1; break;
    case 1: if (now == SCR_FEED) g_tutBeat = 2; break;
    case 2: if (feeding)         g_tutBeat = 3; break;
    case 3: if (now != SCR_FEED) tutorialFinish(); break;
    default: break;
  }
}

// Drawn over whatever screen is up, after it has drawn itself. Silent on
// any screen the current beat is not about, so wandering off does not
// leave an instruction stranded somewhere it makes no sense.
static void tutorialDraw(Screen now) {
  if (g_tutDone || g_tutBeat >= TUTORIAL_BEATS) return;
  const TutorialBeat &b = TUTORIAL[g_tutBeat];
  if (b.where != now || !b.line) return;

  // Sits on the hint row rather than above it: during the tutorial the
  // instruction IS the hint, and anywhere higher covered the last row of
  // a list or the card being explained.
  const int16_t h = 22;
  const int16_t y = uiHintTop() - 3;

  // Pulsing, because a static banner on a busy screen reads as furniture.
  const bool bright = ((millis() / 500) & 1);
  g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, h, 7,
                          bright ? COLOR_BRAND : COLOR_ACCENT);
  uiPrintCenteredFit(y + 7, b.line, 1, COLOR_PANEL,
                     SCREEN_W - 2 * SAFE_INSET - 12);
}

#endif  // BHASAGOTCHI_TUTORIAL_H
