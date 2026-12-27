#ifndef BHASAGOTCHI_SCREEN_SETTINGS_H
#define BHASAGOTCHI_SCREEN_SETTINGS_H

#include "config.h"
#include "settings.h"
#include "progress.h"
#include "festival.h"
#include "tutorial.h"
#include "ui.h"

// =====================================================================
//  screen_settings.h — the things an owner is allowed to change
//
//  Reached from the Menu. A list, like every other screen here, but the
//  rows carry their current value in the label ("Sound: On") rather than
//  opening a sub-screen each: with three settings, a screen per setting
//  is more navigation than content. A on a value row changes it in
//  place; A on a destination row goes there.
//
//  State lives in settings.h and is written to NVS on every change —
//  these are three bytes and a name, changed a handful of times in the
//  device's life, so there is nothing to batch.
// =====================================================================

enum SettingsRow : uint8_t {
  SET_BACK  = 0,
  SET_SOUND = 1,
  SET_PACE  = 2,
  SET_FEST  = 3,
  SET_TUTOR = 4,
  SET_RESET = 5,
  SET_ROWS  = 6,
};

// Erasing the learning records is the one irreversible thing on the
// device, so it gets its own screen rather than happening under the
// cursor. It deliberately does not look like a list: a screen that looks
// like navigation gets treated like navigation.
enum SettingsPhase : uint8_t {
  SPHASE_LIST,
  SPHASE_CONFIRM,
  SPHASE_ERASED,
};

static ListView      g_settings;
static SettingsPhase g_setPhase = SPHASE_LIST;

// Labels carry a value, so they are built rather than stored. Rebuilt on
// entry and after every change; nothing else can alter them.
static char g_setLabel[SET_ROWS][20];

static void settingsBuildLabels() {
  snprintf(g_setLabel[SET_BACK],  sizeof(g_setLabel[0]), "<- Back");
  snprintf(g_setLabel[SET_SOUND], sizeof(g_setLabel[0]), "Sound: %s",
           settingsSoundOn() ? "On" : "Off");
  snprintf(g_setLabel[SET_PACE],  sizeof(g_setLabel[0]), "Pace: %s",
           settingsPaceName());
  // Declared by hand: there is no clock, so the device cannot know the
  // date. Honest beats a fake calendar.
  snprintf(g_setLabel[SET_FEST], sizeof(g_setLabel[0]), "Festival: %s",
           festivalActive() ? festivalNow()->name : "Off");
  snprintf(g_setLabel[SET_TUTOR], sizeof(g_setLabel[0]), "Tutorial: %s",
           tutorialActive() ? "On" : "Replay");
  snprintf(g_setLabel[SET_RESET], sizeof(g_setLabel[0]), "Reset words");
}

static void settingsEnter() {
  g_setPhase = SPHASE_LIST;
  settingsBuildLabels();
  uiListReset(g_settings, SET_ROWS, 1);
}

static const char *settingsItemAt(uint8_t i) { return g_setLabel[i]; }

static Screen settingsUpdate() {
  if (g_setPhase == SPHASE_CONFIRM) {
    // B and C both cancel, so only the button already labelled "erase"
    // can erase, and the default escape is two thirds of the keypad.
    if (uiTakePress(BTN_B) || uiTakePress(BTN_C)) {
      g_setPhase = SPHASE_LIST;
      return SCR_SETTINGS;
    }
    if (uiTakePress(BTN_A)) {
      progressReset();
      g_setPhase = SPHASE_ERASED;
    }
    return SCR_SETTINGS;
  }

  if (g_setPhase == SPHASE_ERASED) {
    if (uiTakeAnyPress()) g_setPhase = SPHASE_LIST;
    return SCR_SETTINGS;
  }

  if (uiTakePress(BTN_B)) uiListMove(g_settings, +1);
  if (uiTakePress(BTN_C)) uiListMove(g_settings, -1);

  if (uiTakePress(BTN_A)) {
    switch (g_settings.sel) {
      case SET_BACK:
        return SCR_MENU;

      case SET_SOUND:
        settingsSetSound(!settingsSoundOn());
        // Switching sound on says so out loud. This is the only place
        // that needs a bare chirp: everywhere else has a melody.
        chirp();
        break;

      case SET_PACE:
        settingsSetPace((uint8_t)((settingsPace() + 1) % PACE_COUNT));
        break;

      case SET_FEST:
        // Cycle through the festivals and back to an ordinary day.
        festivalSet((int8_t)(festivalActive()
                             ? (g_festival + 1 < (int8_t)FESTIVAL_COUNT
                                ? g_festival + 1 : -1)
                             : 0));
        settingsBuildLabels();
        break;

      case SET_TUTOR:
        // Doubles as the way out: switching it off mid-run is the skip.
        if (tutorialActive()) tutorialFinish();
        else                  tutorialReplay();
        settingsBuildLabels();
        break;

      case SET_RESET:
        g_setPhase = SPHASE_CONFIRM;
        break;
    }
    settingsBuildLabels();
  }

  return SCR_SETTINGS;
}

// Shared card for the two full-screen states. Centred in the space above
// the hint strip, measured rather than placed by hand.
static void settingsCard(const char *title, uint16_t titleColor,
                         const char *const *lines, uint8_t count) {
  const int16_t rowH = 11;
  const int16_t pad  = 16;

  const int16_t cardH = pad * 2 + count * rowH;
  const int16_t stack = 16 + 14 + cardH;
  const int16_t top   = (uiHintTop() - 18 - stack) / 2;

  uiPrintCenteredFit(top, title, 2, titleColor);

  const int16_t y = top + 16 + 14;
  g_canvas->fillRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10,
                          COLOR_PANEL);
  g_canvas->drawRoundRect(SAFE_INSET, y, SCREEN_W - 2 * SAFE_INSET, cardH, 10,
                          COLOR_GRID);

  int16_t ry = y + pad;
  for (uint8_t i = 0; i < count; i++, ry += rowH) {
    if (lines[i][0]) uiPrintCenteredFit(ry, lines[i], 1, COLOR_TEXT);
  }
}

static void settingsDrawConfirm() {
  // The count is the whole point: "12 of 100 learned" is a loss,
  // "progress" is an abstraction.
  static char learned[40];
  snprintf(learned, sizeof(learned), "%u of %u words learned",
           progressLearned(), WORD_COUNT);

  const char *lines[] = {
    "Erase every word record on",
    "this device. It cannot be",
    "undone.",
    "",
    learned,
  };
  settingsCard("Reset words?", COLOR_ACCENT, lines,
               (uint8_t)(sizeof(lines) / sizeof(lines[0])));

  uiDrawHints("erase", "keep", "keep");
}

static void settingsDrawErased() {
  const char *lines[] = {
    "Every word is new again.",
  };
  settingsCard("Reset done", COLOR_TEXT, lines, 1);
  uiDrawHints("back", "back", "back");
}

static void settingsDraw() {
  uiDrawBackground();

  switch (g_setPhase) {
    case SPHASE_CONFIRM: settingsDrawConfirm(); return;
    case SPHASE_ERASED:  settingsDrawErased();  return;
    default: break;
  }

  uiDrawList("Settings", g_settings, settingsItemAt);
  uiDrawHints("select", "down", "up");
}

#endif  // BHASAGOTCHI_SCREEN_SETTINGS_H
